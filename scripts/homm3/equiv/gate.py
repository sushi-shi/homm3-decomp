"""Negative fixtures: real function pairs with an injected behaviour change.

`homm3 verify equivalence --gate` takes each control listed in
config/matching/equivalence-gate.tsv (a real non-exact function whose pair
the prover calls `equivalent`), injects each mutation into OUR body and
requires the prover to reject every mutant. A future rewrite that becomes
unsound shows up as an accepted mutant.

Every mutation is chosen so the change is observable by construction: it
alters a call argument, a call, a store address, a branch, a load feeding a
store, or a register read after a call clobbered it. The site is the first
instruction of the body that fits, so fixtures survive source edits.
"""
from __future__ import annotations

import struct
import sys
from dataclasses import replace
from pathlib import Path

from homm3.equiv import loader, prove, x86
from homm3.equiv.loader import Body
from homm3.equiv.x86 import Imm, Mem, Reg

MUTATIONS = ('constant', 'condition', 'drop-call', 'memory-operand',
             'store-load-reorder', 'rename-across-clobber')


def _insns(body: Body):
    fn = x86.decode(body)
    return [fn.insns[o] for o in sorted(fn.insns)], fn


def _patch(body: Body, off: int, new: bytes, relocs=None) -> Body:
    data = bytearray(body.data)
    data[off:off + len(new)] = new
    return replace(body, data=bytes(data), relocs=dict(relocs if relocs is not None else body.relocs))


def m_constant(body):
    """`push imm8` feeding a call: the argument value changes."""
    seq, _ = _insns(body)
    for i, ins in enumerate(seq):
        if ins.raw[:1] == b'\x6a' and any(n.mnem == 'call' for n in seq[i + 1:i + 6]):
            return _patch(body, ins.off + 1, bytes([ins.raw[1] ^ 0x01])), ins
    return None, None


def m_condition(body):
    """The first conditional branch tests the opposite condition."""
    seq, _ = _insns(body)
    for ins in seq:
        if ins.mnem in x86.JCC:
            if 0x70 <= ins.raw[0] <= 0x7F:
                return _patch(body, ins.off, bytes([ins.raw[0] ^ 1])), ins
            if ins.raw[0] == 0x0F:
                return _patch(body, ins.off + 1, bytes([ins.raw[1] ^ 1])), ins
    return None, None


def m_drop_call(body):
    """A direct call whose callee takes no stack arguments becomes NOPs."""
    from homm3.equiv import sig
    seq, _ = _insns(body)
    for ins in seq:
        if ins.raw[:1] == b'\xe8' and isinstance(ins.ops[0], Imm) and ins.ops[0].sym:
            s = sig.of(ins.ops[0].sym)
            if s.arg_bytes == 0 and s.callee_pops == 0 and not ins.noreturn:
                rel = {k: v for k, v in body.relocs.items() if k != ins.off + 1}
                return _patch(body, ins.off, b'\x90' * 5, rel), ins
    return None, None


def _modrm_disp8(ins):
    """(modrm index, disp index) of a `mod=01` operand without SIB, or None."""
    raw = ins.raw
    if raw[0] in (0x89, 0x8B) and len(raw) == 3:
        modrm = raw[1]
        if modrm >> 6 == 1 and modrm & 7 not in (4, 5):
            return 1, 2
    return None


def m_memory_operand(body):
    """A store `mov [r+d8], r2` writes the neighbouring field instead."""
    seq, _ = _insns(body)
    for ins in seq:
        if ins.raw[0] == 0x89 and _modrm_disp8(ins):
            _m, d = _modrm_disp8(ins)
            return _patch(body, ins.off + d, bytes([(ins.raw[d] + 4) & 0xFF])), ins
    return None, None


def m_store_load_reorder(body):
    """A store and the next load through another base register (which may
    alias it) trade places."""
    seq, _ = _insns(body)
    for a, b in zip(seq, seq[1:]):
        if a.raw[0] == 0x89 and b.raw[0] == 0x8B and _modrm_disp8(a) and _modrm_disp8(b) \
                and not body.relocs.keys() & set(range(a.off, b.off + b.size)):
            st_base = a.ops[0].base
            ld_dst, ld_base = b.ops[0], b.ops[1].base
            st_src = a.ops[1]
            if st_base != ld_base and ld_dst.fam not in (st_base.fam, st_src.fam) \
                    and ld_base.fam not in ('esp', 'ebp') and st_base.fam not in ('esp', 'ebp'):
                return _patch(body, a.off, b.raw + a.raw), a
    return None, None


def m_rename_across_clobber(body):
    """After a call, a store addressed through a callee-saved register uses
    ECX (which the call clobbered) instead."""
    seq, _ = _insns(body)
    seen_call = False
    for ins in seq:
        if ins.mnem == 'call':
            seen_call = True
            continue
        if seen_call and ins.raw[0] == 0x89 and _modrm_disp8(ins):
            modrm = ins.raw[1]
            if modrm & 7 in (3, 6, 7) and (modrm >> 3) & 7 != 1:
                return _patch(body, ins.off + 1, bytes([(modrm & ~7) | 1])), ins
        if ins.mnem in x86.JCC or ins.mnem in ('jmp', 'ret'):
            seen_call = False
    return None, None


FUNCS = {'constant': m_constant, 'condition': m_condition, 'drop-call': m_drop_call,
         'memory-operand': m_memory_operand, 'store-load-reorder': m_store_load_reorder,
         'rename-across-clobber': m_rename_across_clobber}


def controls(root: Path):
    path = root / 'config/matching/equivalence-gate.tsv'
    out = []
    for line in path.read_text().splitlines():
        if not line.strip() or line.startswith('#') or line.startswith('image\t'):
            continue
        f = line.split('\t')
        out.append((f[0], f[1], f[2]))
    return out


def run(root: Path, objdiff_dir: Path | None = None, verbose=True,
        bodies=None, rows=None) -> list[str]:
    """Failures (empty when the gate holds). `bodies` maps (image, unit, fn)
    to a (base, target) pair for tests; else the normalized objects."""
    from homm3.core.images import path as image_path
    failures, live, skipped = [], 0, 0
    found = {m: 0 for m in MUTATIONS}
    rejected = {m: 0 for m in MUTATIONS}
    for image, unit, fn in (rows if rows is not None else controls(root)):
        if bodies is not None:
            pair = bodies.get((image, unit, fn))
            bb, tb = pair if pair else (None, None)
            ri, al, am = {}, {}, None
        else:
            odir = objdiff_dir if objdiff_dir and image == 'game' else \
                root / image_path('build/objdiff', image)
            units = loader.units(odir) if (odir / 'objdiff.json').is_file() else {}
            u = units.get(unit)
            bb = loader.body(u.base, fn) if u and u.base.is_file() else None
            tb = loader.body(u.target, fn) if u and u.target.is_file() else None
            ri = loader.ret_index(odir) if u else {}
            al = loader.icf_aliases(odir) if u else {}
            am = loader.address_map(odir.parent / 'gen')
        if bb is None or tb is None:
            skipped += 1
            if verbose:
                print(f"skip     {image} {unit} {fn}: no comparison objects", file=sys.stderr)
            continue
        v = prove.prove(bb, tb, fn, ri, al, am)
        if v.verdict != 'equivalent':
            if verbose:
                print(f"control  {image} {unit} {fn}: {v.verdict} (not a live control)",
                      file=sys.stderr)
            continue
        live += 1
        for m in MUTATIONS:
            try:
                mutant, site = FUNCS[m](bb)
            except x86.DecodeError:
                mutant = None
            if mutant is None:
                continue
            found[m] += 1
            mv = prove.prove(mutant, tb, fn, ri, al, am)
            ok = mv.verdict != 'equivalent'
            rejected[m] += ok
            line = (f"{'rejected' if ok else 'ACCEPTED'} {m:22s} {image} {fn[:60]} at "
                    f"{site.off:#x} ({site.text}): {mv.verdict} {mv.detail[:100]}")
            if verbose:
                print(line)
            if not ok:
                failures.append(line)
    if rows is None and bodies is None and live < 3:
        failures.append(f"only {live} live control(s) (need 3): refresh "
                        "config/matching/equivalence-gate.tsv")
    for m in MUTATIONS:
        if live and not found[m]:
            failures.append(f"mutation {m} found no site on any live control")
    if verbose:
        print(f"[gate] {live} live control(s), {skipped} skipped; "
              + ', '.join(f"{m} {rejected[m]}/{found[m]}" for m in MUTATIONS), file=sys.stderr)
        for f in failures:
            print(f"[gate] FAIL {f}", file=sys.stderr)
    return failures
