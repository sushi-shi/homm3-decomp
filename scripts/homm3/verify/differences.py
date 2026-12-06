"""Every classified behaviour difference of the non-exact functions:
`homm3 verify equivalence --differences`.

The prover stops at the first difference it cannot explain; the survey
(`homm3.equiv.findings`) runs on through the whole body and classifies each
difference (docs/tooling/equivalence.md, "Every difference"). This command
runs it over the selected functions, ranks the functions by how likely their
findings are a real logic difference, and with `--write` records every
finding in config/matching/equivalence-differences.tsv: retail and candidate
instruction context and, for a game function with a Dreamcast counterpart,
the Dreamcast source lines around it.
"""
from __future__ import annotations

import sys
from collections import Counter
from pathlib import Path

from homm3.verify import equivalence as eqv

TSV = Path('config/matching/equivalence-differences.tsv')
HEADER = ('rank', 'image', 'unit', 'function', 'rva', 'max', 'cur', 'verdict', 'score',
          'class', 'confidence', 'weight', 'ours_off', 'retail_va', 'detail',
          'ours_context', 'retail_context', 'dreamcast')
IMAGE_BASE = 0x400000
#: Findings written per function (the strongest first).
PER_FUNCTION = 40


def survey_one(image: str, unit: str, fn: str, *, objdiff_dir: Path | None = None,
               ledger: dict | None = None):
    """(prover verdict, survey) for one function, or (None, None) without
    comparison bodies. A proven function has no findings. The prover's
    verdict comes from a current ledger row when there is one."""
    from homm3.equiv import findings, loader, prove
    odir = objdiff_dir or eqv._objdiff_dir(image)
    units = loader.units(odir)
    u = units.get(unit)
    if u is None or not u.base.is_file() or not u.target.is_file():
        return None, None
    bb, tb = loader.body(u.base, fn), loader.body(u.target, fn)
    if bb is None or tb is None:
        return None, None
    row = (ledger or {}).get((image, unit, fn))
    if row and row['base_hash'] == eqv.body_hash(bb) and row['target_hash'] == eqv.body_hash(tb) \
            and row['prover'] == eqv.PROVER:
        v = prove.Verdict(row['verdict'], where=row['where'], detail=row['detail'])
    else:
        v = prove.prove(bb, tb, fn, loader.ret_index(odir), loader.icf_aliases(odir),
                        loader.address_map(odir.parent / 'gen'), loader.known_bodies(odir))
    if v.verdict == 'equivalent':
        return v, findings.Survey('equivalent')
    s = findings.survey(bb, tb, fn, loader.ret_index(odir), loader.icf_aliases(odir),
                        loader.address_map(odir.parent / 'gen'), loader.known_bodies(odir))
    s.bodies = (bb, tb)
    return v, s


# ------------------------------------------------------------------------------
# Dreamcast anchors

class Dreamcast:
    """Dreamcast source lines around a retail instruction: the function's
    observed line span, and the lines of the Dreamcast calls to the callees
    retail calls just before and just after the instruction (the k-th call
    to a callee pairs with the k-th). Analysis aid only."""

    def __init__(self):
        self.ok = False
        try:
            from homm3.analysis import dc_asm, dc_lines, dreamcast
            from homm3.core import inputs
            self.corpus = dreamcast.Corpus()
            self.dump = dc_lines.load_symbols()
            self.data = inputs.read_dreamcast_exe()
            self.names = dc_lines.symbol_map(self.dump)
            self.dc_asm = dc_asm
            self.ok = True
        except Exception as e:          # no Dreamcast inputs in this tree
            self.why = str(e)
        self.cache = {}

    def function(self, va: int):
        if not self.ok:
            return None
        if va in self.cache:
            return self.cache[va]
        info = None
        try:
            rows = self.corpus.resolve_all(f"0x{va:08x}")
            if rows:
                row = rows[0]
                view = self.dc_asm.build_view(row, self.dump, self.data)
                events = self.dc_asm.control_events(view, self.data)
                bps = sorted((bp['address'], bp['line']) for bp in view['breakpoints'])
                src = Path(str(view['breakpoints'][0]['source']).replace('\\', '/')).name \
                    if view['breakpoints'] else row['module']
                calls = []
                for addr in sorted(events):
                    tgt = events[addr].get('call_target_va')
                    if tgt is None:
                        continue
                    line = max((ln for a, ln in bps if a <= addr), default=None)
                    calls.append((addr, line, self.names.get(tgt, '')))
                lines = [ln for _a, ln in bps]
                info = {'source': src, 'span': (min(lines), max(lines)) if lines else None,
                        'calls': calls}
        except Exception:
            info = None
        self.cache[va] = info
        return info

    def anchor(self, va: int, retail_calls: list, toff: int | None) -> str:
        info = self.function(va)
        if not info or not info['span']:
            return ''
        lo, hi = info['span']
        out = f"{info['source']}:{lo}..{hi}"
        if toff is None:
            return out
        from homm3.equiv.findings import _entity_key
        before = [(o, n) for o, n in retail_calls if o <= toff]
        after = [(o, n) for o, n in retail_calls if o > toff]

        def dc_line(name, k):
            key = _entity_key(name)
            if not key:
                return None
            hits = [ln for _a, ln, nm in info['calls'] if _entity_key(nm) == key]
            return hits[k] if k < len(hits) else (hits[-1] if hits else None)
        parts = []
        if before:
            o, n = before[-1]
            k = sum(1 for _o, m in before[:-1] if _entity_key(m) == _entity_key(n))
            ln = dc_line(n, k)
            if ln is not None:
                parts.append(f"after the call at line {ln} ({_short(n)})")
        if after:
            o, n = after[0]
            k = sum(1 for _o, m in before if _entity_key(m) == _entity_key(n))
            ln = dc_line(n, k)
            if ln is not None:
                parts.append(f"before the call at line {ln} ({_short(n)})")
        return out + ('; ' + ', '.join(parts) if parts else '')


def _short(name: str) -> str:
    import re
    m = re.match(r'\?([A-Za-z_]\w*)@([A-Za-z_]\w*)@@', name)
    if m:
        return f"{m.group(2)}::{m.group(1)}"
    m = re.match(r'\?([A-Za-z_]\w*)@@', name)
    return m.group(1) if m else name[:40]


def _retail_calls(body) -> list:
    """(offset, callee) of every direct call in a body, in order."""
    from homm3.equiv import x86
    from homm3.equiv.x86 import Imm
    try:
        fn = x86.decode(body)
    except Exception:
        return []
    return [(o, i.ops[0].sym) for o, i in sorted(fn.insns.items())
            if i.mnem == 'call' and i.ops and isinstance(i.ops[0], Imm) and i.ops[0].sym]


# ------------------------------------------------------------------------------

def cmd_differences(args) -> int:
    results = []
    dc = None
    ledger = eqv.read_ledger()
    for image in eqv._images_of(args):
        odir = Path(args.objdiff_dir) if args.objdiff_dir else None
        for unit, fn, rva, mx, cur in eqv._targets(args, image):
            v, s = survey_one(image, unit, fn, objdiff_dir=odir, ledger=ledger)
            if v is None:
                print(f"missing    {image:8s} {unit:20s} {fn}  (no comparison body; build the "
                      f"unit: homm3 build --fast {unit})", file=sys.stderr)
                continue
            results.append((image, unit, fn, rva, mx, cur, v, s))
            if not args.json:
                cls = Counter(f.cls for f in s.findings)
                print(f"{s.score:7.2f} {image:8s} {unit:20s} {fn[:70]:70s} {v.verdict:10s} "
                      + ', '.join(f"{k} {n}" for k, n in cls.most_common()), flush=True)
    results.sort(key=lambda r: (-r[7].score, r[0], r[1], r[2]))
    rows = []
    for rank, (image, unit, fn, rva, mx, cur, v, s) in enumerate(results, 1):
        if not s.findings:
            continue
        calls = []
        va = None
        try:
            va = IMAGE_BASE + int(str(rva), 16)
        except ValueError:
            pass
        if image == 'game' and va is not None:
            if dc is None:
                dc = Dreamcast()
            calls = _retail_calls(s.bodies[1]) if hasattr(s, 'bodies') else []
        for f in s.findings[:PER_FUNCTION]:
            anchor = dc.anchor(va, calls, f.toff) if (dc and image == 'game' and va) else ''
            rows.append({
                'rank': rank, 'image': image, 'unit': unit, 'function': fn, 'rva': rva,
                'max': f"{mx:.2f}", 'cur': f"{cur:.2f}" if cur is not None else '-',
                'verdict': v.verdict, 'score': f"{s.score:.2f}", 'class': f.cls,
                'confidence': f.conf, 'weight': f"{f.weight:.2f}",
                'ours_off': f"{f.boff:#x}" if f.boff is not None else '-',
                'retail_va': f"{va + f.toff:#x}" if (va is not None and f.toff is not None)
                else '-',
                'detail': f.detail, 'ours_context': f.bctx or '-',
                'retail_context': f.tctx or '-', 'dreamcast': anchor or '-'})
    counts: dict[str, Counter] = {}
    for image, *_r, s in results:
        counts.setdefault(image, Counter()).update(f.cls for f in s.findings)
    for image, c in counts.items():
        n = sum(1 for r in results if r[0] == image and r[7].findings)
        print(f"[differences] {image}: {n} function(s) with findings; "
              + ', '.join(f"{k} {x}" for k, x in sorted(c.items())), file=sys.stderr)
    if args.write:
        write(rows, results, counts)
        print(f"[differences] wrote {TSV}", file=sys.stderr)
    return 0


def write(rows, results, counts, path: Path | None = None) -> None:
    from homm3.equiv.findings import DESCRIPTION, SEMANTIC
    path = path or eqv._root() / TSV
    lines = [
        '# GENERATED by `homm3 verify equivalence --differences --write`. DO NOT HAND-EDIT.',
        '# Every classified behaviour difference of the surveyed non-exact functions',
        '# (docs/tooling/equivalence.md, "Every difference"). A row is a lead for a',
        '# source review, not a verdict. Functions are ranked by `score` (how likely',
        '# their findings are a real logic difference); rows of a function by weight.',
        '# confidence: aligned (the proof\'s own block pairing), resync (after a',
        '# skipped block or a content-chosen pairing), unpaired (paired by similarity).',
        '# ours_off is function-relative; retail_va is absolute. dreamcast: the DC',
        '# function\'s observed line span and the DC calls around the instruction.',
        '# classes (weight): ' + '; '.join(f"{k} ({w}) {DESCRIPTION[k]}"
                                           for k, w in SEMANTIC.items()),
    ]
    for image, c in sorted(counts.items()):
        n = sum(1 for r in results if r[0] == image and r[7].findings)
        lines.append(f"# {image}: {n} function(s) with findings; "
                     + ', '.join(f"{k} {x}" for k, x in sorted(c.items())))
    lines.append('\t'.join(HEADER))
    for r in rows:
        lines.append('\t'.join(str(r[h]).replace('\t', ' ').replace('\n', ' ') for h in HEADER))
    path.write_text('\n'.join(lines) + '\n')


def read(path: Path | None = None) -> list[dict]:
    path = path or eqv._root() / TSV
    if not path.is_file():
        return []
    out = []
    for line in path.read_text().splitlines():
        if not line or line.startswith('#') or line.startswith('rank\t'):
            continue
        f = line.split('\t')
        out.append(dict(zip(HEADER, f + [''] * (len(HEADER) - len(f)))))
    return out
