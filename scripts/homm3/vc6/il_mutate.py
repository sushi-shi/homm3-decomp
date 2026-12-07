"""homm3.vc6.il_mutate - edit one function's captured IL and replay C2.

`homm3 vc6 il-mutate SELECTOR` captures the function's unit once with the
front end (`/d1il`, as `states` does), then feeds C2 (`/d2il`) the same
streams with the function's tuple list edited: tuples duplicated, deleted
or moved by index. Every variant is scored against retail with the build's
objdiff, once per distinct assembly. It answers "which IL would give
retail's bytes" before any source is written (state-oracle.md).

The edited body is appended after the unit's last body and the function's
gl record is repointed at it (its EX field, C2 0x1ce0b); the original body
stays in place unreferenced. With no edit the replay is byte-identical to
the plain one (checked on every run). The gl cost field is left alone: it
only matters to callers that would inline this function.

    homm3 vc6 il-mutate SEL --list [--lines A:B]
    homm3 vc6 il-mutate SEL --edit dup:I:J[@K] --edit del:I:J --edit move:I:J@K
    homm3 vc6 il-mutate SEL --family dup|del|swap|unscope --lines A:B
    homm3 vc6 il-mutate SEL --local p:pointer@pBonusOptions --label L1 \
        --edit 'ins:422:26{p}' --edit 'ins:457:32434b26{p}3043'

Indices are the function body's tuple indices as `--list` prints them,
end-exclusive; `@K` inserts before tuple K (default: right after J-1).
`ins:K:HEX` inserts raw tuple bytes before tuple K; `{NAME}` is a new
symbol's encoded handle. `--local NAME:int|unsigned|pointer@LOCAL` adds a
local in LOCAL's scope and `--label NAME[:SCOPE]` a label; both take handles
above the unit's high-water, and the function's sy block is relocated like
its body (label reference counts are recomputed from the edited body).
Families enumerate single edits over the expression statements (tuple runs
ending in a discard) or lexical scope pairs on source lines A..B.

A patched IL is a diagnostic: its object is never scored into the ledger.
Translate an improving edit into a source construct and check that.
"""
from __future__ import annotations

import hashlib
import json
import shutil
import struct
import sys
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

from homm3.vc6 import _common

ROOT = _common.EVIDENCE / "il-mutate"
CONTROL = (0x29, 0x38, 0x39, 0x3A, 0x53, 0x54)      # label, jfalse, jtrue, jump, open, close


# --------------------------------------------------------------------------
# pure pieces (tested in test_il_mutate.py)
# --------------------------------------------------------------------------

@dataclass(frozen=True)
class Edit:
    kind: str                     # dup | del | move | ins
    start: int
    end: int
    at: int | None = None
    data: bytes = b""             # ins: raw tuple bytes, placed before tuple `start`

    @classmethod
    def parse(cls, text: str, symbols: dict[str, int] | None = None) -> "Edit":
        kind, _, rest = text.partition(":")
        if kind == "ins":
            at, _, hexdata = rest.partition(":")
            if not at or not hexdata:
                raise ValueError(f"edit {text!r}: want ins:K:HEX")
            return cls("ins", int(at), int(at), None, tuple_bytes(hexdata, symbols or {}))
        span, _, at = rest.partition("@")
        start, _, end = span.partition(":")
        if kind not in ("dup", "del", "move") or not start or not end:
            raise ValueError(f"edit {text!r}: want dup:I:J[@K], del:I:J or move:I:J@K")
        edit = cls(kind, int(start), int(end), int(at) if at else None)
        if edit.end <= edit.start or (kind == "move" and edit.at is None):
            raise ValueError(f"edit {text!r}: empty span or move without @K")
        return edit


def apply_edits(count: int, edits: list[Edit]) -> list:
    """The tuple order after the edits: ints index the ORIGINAL body's
    tuples, bytes are inserted tuples."""
    order: list = list(range(count))
    for edit in edits:
        if edit.kind == "ins":
            position = order.index(edit.start) if edit.start in order else len(order)
            order = order[:position] + [edit.data] + order[position:]
            continue
        span = list(range(edit.start, edit.end))
        if edit.kind == "del":
            order = [k for k in order if k not in span]
            continue
        at = edit.end if edit.at is None else edit.at
        if edit.kind == "move":
            order = [k for k in order if k not in span]
        position = order.index(at) if at in order else len(order)
        order = order[:position] + span + order[position:]
    return order


def encode_handle(handle: int) -> bytes:
    """The ex/sy handle operand (C1XX 0x7fa2): u16, or a dword marked by bit 15."""
    if handle < 0x8000:
        return struct.pack("<H", handle)
    return struct.pack("<HH", (handle & 0x7FFF) | 0x8000, handle >> 15)


def tuple_bytes(text: str, symbols: dict[str, int]) -> bytes:
    """Hex tuple bytes; `{NAME}` stands for a new symbol's encoded handle."""
    out, rest = b"", text.replace(" ", "")
    while rest:
        if rest.startswith("{"):
            name, _, rest = rest[1:].partition("}")
            if name not in symbols:
                raise ValueError(f"unknown symbol {{{name}}}: declare it with --local or --label")
            out += encode_handle(symbols[name])
            continue
        cut = rest.find("{")
        chunk, rest = (rest, "") if cut < 0 else (rest[:cut], rest[cut:])
        out += bytes.fromhex(chunk)
    return out


LOCAL_TYPES = {"int": b"\x01\x00", "unsigned": b"\x02\x00", "pointer": b"\x03\x00"}


def add_symbols(block: bytes, labels: list[tuple[int, int]],
                locals_: list[tuple[int, str, str, str]]) -> bytes:
    """A function's sy block with label records `03 <scope> <handle> 1e 00
    <refs> 01` in front and local records `01 <scope> <handle> 00 <name> 00
    <type> 01 04 04 00 01 00` behind the named existing local (same scope)."""
    for handle, name, kind, after in locals_:
        at = block.find(b"\x00" + after.encode("latin1") + b"\x00")
        if at >= 6 and block[at - 6] == 0x01 and block[at - 4] & 0x80:
            scope = block[at - 5]                     # dword handle
        elif at >= 4 and block[at - 4] == 0x01:
            scope = block[at - 3]                     # u16 handle
        else:
            raise ValueError(f"no local record named {after!r} in the function's sy block")
        end = at + 1 + len(after) + 1 + 8
        record = (bytes([1, scope]) + encode_handle(handle) + b"\x00" + name.encode("latin1")
                  + b"\x00" + LOCAL_TYPES[kind] + bytes.fromhex("010404000100"))
        block = block[:end] + record + block[end:]
    front = b"".join(bytes([3, scope]) + encode_handle(handle) + b"\x1e\x00" + bytes([refs, 1])
                     for handle, scope, refs in labels)
    return front + block


def statements(lines: list[int | None], ops: list[int], lo: int, hi: int) -> list[tuple]:
    """(start, end, line) of the expression statements on lines lo..hi: runs
    of non-info, non-control tuples that end in a discard (0x4b)."""
    out, start = [], None
    for k, (line, op) in enumerate(zip(lines, ops)):
        if op == 0x4F:
            continue
        if line is None or not lo <= line <= hi or op in CONTROL:
            start = None
            continue
        if start is None:
            start = k
        if op == 0x4B:
            out.append((start, k + 1, line))
            start = None
    return out


def scope_pairs(ops: list[int]) -> list[tuple[int, int]]:
    """(open, close) tuple indices of the lexical scopes, matched by nesting."""
    stack, out = [], []
    for k, op in enumerate(ops):
        if op == 0x53:
            stack.append(k)
        elif op == 0x54 and stack:
            out.append((stack.pop(), k))
    return out


def relocate(streams: dict, body_offset: int, record_offset: int, body: bytes,
             sy_block: bytes | None = None, sy_offset: int | None = None,
             highwater: int | None = None) -> dict:
    """Streams with `body` appended before the unit's end tuple and the gl
    record's EX field pointing at it; with `sy_block`, that block appended to
    sy and the record's SY field (behind EX) pointing at it; with
    `highwater`, the gl handle high-water raised to it."""
    ex, gl = streams["ex"], streams["gl"]
    end = len(ex) - 1
    if ex[end] != 0x4D:
        raise ValueError("ex stream does not end in the end-of-unit tuple")
    if struct.unpack_from("<i", gl, record_offset + 1)[0] != body_offset:
        raise ValueError("gl record does not hold the body's EX offset")
    out = dict(streams)
    out["ex"] = ex[:end] + body + ex[end:]
    record = bytearray(gl)
    struct.pack_into("<i", record, record_offset + 1, end)
    if sy_block is not None:
        if record[record_offset + 5] != 0x80 or \
                struct.unpack_from("<i", record, record_offset + 6)[0] != sy_offset:
            raise ValueError("gl record does not hold the function's SY offset behind EX")
        struct.pack_into("<i", record, record_offset + 6, len(streams["sy"]))
        out["sy"] = streams["sy"] + sy_block
    if highwater is not None:
        struct.pack_into("<I", record, 7, max(highwater, struct.unpack_from("<I", record, 7)[0]))
    out["gl"] = bytes(record)
    return out


# --------------------------------------------------------------------------
# the replay
# --------------------------------------------------------------------------

class Session:
    def __init__(self, selector: str, jobs: int):
        from homm3.vc6 import _selection, _unit, il_cost, inline_force
        selected = _selection.retail(selector)
        self.unit, self.symbol = selected.unit, selected.name
        self.source = Path(_unit.source_for_unit(self.unit)).resolve()
        self.flags = list(_unit.flags_for_unit(self.unit))
        self.jobs = jobs
        self.workdir = (ROOT / self.unit /
                        hashlib.sha256(self.symbol.encode()).hexdigest()[:12]).resolve()
        shutil.rmtree(self.workdir, ignore_errors=True)
        self.workdir.mkdir(parents=True)
        self.streams = inline_force.capture_unit(self.unit)
        found = il_cost.functions(self.streams)
        index = next((i for i, b in enumerate(found) if b.name == self.symbol), None)
        if index is None or found[index].record is None:
            _common.die(f"{self.symbol}: no recorded IL body in the {self.unit} capture")
        body = found[index]
        end = found[index + 1].start if index + 1 < len(found) else len(self.streams["ex"]) - 1
        self.body, self.record = body, body.record
        starts = sorted(b.record["sy"] for b in found if b.record)
        later = [x for x in starts if x > body.record["sy"]]
        self.sy_span = (body.record["sy"], later[0] if later else len(self.streams["sy"]))
        self.highwater = struct.unpack_from("<I", self.streams["gl"], 7)[0]
        self.symbols: dict[str, int] = {}
        self.labels: list[tuple[int, int]] = []
        self.locals: list[tuple[int, str, str, str]] = []
        tuples = body.tuples
        self.spans = [self.streams["ex"][t.offset:(tuples[k + 1].offset if k + 1 < len(tuples)
                                                    else end)] for k, t in enumerate(tuples)]
        self.lines, line = [], None
        for t in tuples:
            if t.op == 0x4F and t.operands[0] == 1:
                line = t.operands[1]
            self.lines.append(line)
        self.ops = [t.op for t in tuples]
        self.cache: dict[str, float | None] = {}
        self.serial = 0

    def declare(self, kind: str, spec: str) -> None:
        """`--local NAME:TYPE@AFTER` or `--label NAME[:SCOPE]`: a new symbol
        above the unit's handle high-water."""
        handle = self.highwater + len(self.symbols) + 1
        if kind == "local":
            name, _, rest = spec.partition(":")
            type_, _, after = rest.partition("@")
            if type_ not in LOCAL_TYPES or not after:
                _common.die(f"--local {spec!r}: want NAME:int|unsigned|pointer@EXISTING_LOCAL")
            self.locals.append((handle, name, type_, after))
        else:
            name, _, scope = spec.partition(":")
            self.labels.append((handle, int(scope or 1)))
        self.symbols[name] = handle

    def assemble(self, order: list) -> dict:
        body = b"".join(self.spans[k] if isinstance(k, int) else k for k in order)
        if not self.symbols:
            return relocate(self.streams, self.body.start, self.record["offset"], body)
        from homm3.vc6 import il_cost
        jumps = [t.operands[0][1] for t in il_cost.parse(body, il_cost.pinned_formats(), 0)
                 if t.op in (0x38, 0x39, 0x3A)]
        labels = [(handle, scope, jumps.count(handle)) for handle, scope in self.labels]
        block = add_symbols(self.streams["sy"][slice(*self.sy_span)], labels, self.locals)
        return relocate(self.streams, self.body.start, self.record["offset"], body,
                        block, self.sy_span[0], self.highwater + len(self.symbols))

    def replay(self, order: list | None, tag: str) -> tuple[str, str, float | None]:
        from homm3.vc6 import unstable_state
        from homm3.vc6.shim import build
        streams = self.streams if order is None else self.assemble(order)
        self.serial += 1
        out = self.workdir / f"slot{self.serial}" / "compiled.obj"
        out.parent.mkdir(parents=True)
        process = build._traceReplay(out, self.source, self.flags, streams, None)
        if process.returncode or not out.is_file():
            return tag, "C2 failed", None
        code = unstable_state.object_functions(out).get(self.symbol)
        if code is None:
            return tag, "not emitted", None
        sha = hashlib.sha1(code).hexdigest()[:12]
        if sha not in self.cache:
            self.cache[sha] = unstable_state.score_object(self.unit, out).get(self.symbol)
        shutil.rmtree(out.parent, ignore_errors=True)
        return tag, sha, self.cache[sha]

    def colors(self, order: list | None, tag: str, count: int) -> list[str]:
        """The first `count` global coloring decisions of a traced replay
        (priority, handle/tie key, register), as color-trace prints them."""
        from homm3.core import cc_wrap
        from homm3.vc6 import inline_force
        from homm3.vc6.shim import build
        self.serial += 1
        out = self.workdir / f"trace{self.serial}" / "compiled.obj"
        out.parent.mkdir(parents=True)
        log = out.parent / "shim.log"
        log.write_text("")
        env = {"MSVC_DIR": str(build.OVERLAY_MSVC), "HOMM3_VC6_INLINE_TRACE": self.symbol,
               "HOMM3_VC6_SHIM_LOG": cc_wrap.winepath_w(log), "HOMM3_VC6_PRIO_TRACE": "1"}
        streams = self.streams if order is None else self.assemble(order)
        build._traceReplay(out, self.source, self.flags, streams, env)
        rows = inline_force.parse_colors(log.read_text(encoding="latin1"), self.symbol)
        shutil.rmtree(out.parent, ignore_errors=True)
        names = {1: "eax", 2: "ecx", 3: "edx", 4: "ebx", 6: "ebp", 7: "esi", 8: "edi"}
        return [f"{r['priority']} h{r.get('handle', 0):x}/t{r.get('tie', 0):x}->"
                f"{names.get(r['chosen'], r['chosen'])}" for r in rows[:count]]

    def run(self, jobs: list[tuple[list[int], str]]) -> list[tuple]:
        with ThreadPoolExecutor(max_workers=max(1, self.jobs)) as pool:
            return list(pool.map(lambda job: self.replay(*job), jobs))


def family(session: Session, name: str, lo: int, hi: int) -> list[tuple[list[int], str]]:
    count = len(session.ops)
    stmts = statements(session.lines, session.ops, lo, hi)
    if name == "dup":
        return [(apply_edits(count, [Edit("dup", a, b)]), f"dup:{a}:{b} (line {line})")
                for a, b, line in stmts]
    if name == "del":
        return [(apply_edits(count, [Edit("del", a, b)]), f"del:{a}:{b} (line {line})")
                for a, b, line in stmts]
    if name == "swap":
        out = []
        for (a, b, l1), (c, d, l2) in zip(stmts, stmts[1:]):
            if all(session.ops[k] == 0x4F for k in range(b, c)):
                out.append((apply_edits(count, [Edit("move", c, d, a)]),
                            f"move:{c}:{d}@{a} (line {l2} before {l1})"))
        return out
    if name == "unscope":
        return [(apply_edits(count, [Edit("del", o, o + 1), Edit("del", c, c + 1)]),
                 f"del:{o}:{o + 1} del:{c}:{c + 1} (scope of line {session.lines[o]})")
                for o, c in scope_pairs(session.ops)
                if session.lines[o] is not None and lo <= session.lines[o] <= hi]
    _common.die(f"unknown family {name!r}: dup, del, swap or unscope")


def _range(text: str | None) -> tuple[int, int]:
    if not text:
        return 0, 1 << 30
    lo, _, hi = text.partition(":")
    return int(lo), int(hi or lo)


def run(args) -> int:
    session = Session(args.target, args.jobs)
    for spec in args.local or ():
        session.declare("local", spec)
    for spec in args.label or ():
        session.declare("label", spec)
    lo, hi = _range(args.lines)
    if args.list:
        for k, t in enumerate(session.body.tuples):
            if session.lines[k] is not None and lo <= session.lines[k] <= hi:
                print(f"{k:5d}  line {session.lines[k]:<5d} {t.op:02x} {t.role():9} {t.operands}")
        return 0
    jobs: list[tuple[list[int], str]] = [(list(range(len(session.ops))), "relocated, no edit")]
    if args.edit:
        edits = [Edit.parse(text, session.symbols) for text in args.edit]
        jobs.append((apply_edits(len(session.ops), edits), " ".join(args.edit)))
    if args.family:
        jobs += family(session, args.family, lo, hi)
    plain = session.replay(None, "plain replay")
    results = [plain] + session.run(jobs)
    if results[1][1] != plain[1]:
        _common.die("relocating the unedited body changed the function: the feed is not inert")
    rows = [dict(variant=tag, sha=sha, score=score) for tag, sha, score in results]
    if args.priority:
        from homm3.vc6 import inline_force
        with inline_force.forcing_shim():
            for row, (order, _) in zip(rows[1:], jobs):
                row["colors"] = session.colors(order, row["variant"], args.priority)
    if args.json:
        print(json.dumps(dict(function=session.symbol, unit=session.unit, variants=rows), indent=2))
        return 0
    print(f"[il-mutate] {session.symbol} ({session.unit}): {len(session.ops)} tuples, "
          f"cb {session.body.cb}")
    for row in rows:
        score = "-" if row["score"] is None else f"{row['score']:.2f}"
        mark = "  <== retail" if row["score"] == 100.0 else ""
        print(f"  {score:>7}  {row['sha']:12}  {row['variant']}{mark}")
        if row.get("colors"):
            print("           " + ", ".join(row["colors"]))
    print("  patched IL is diagnostic only: translate an improving edit into source")
    return 0
