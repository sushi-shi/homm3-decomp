"""homm3.vc6.states - the compiler state oracle (docs/vc6/state-oracle.md).

`homm3 vc6 states UNIT --fn SELECTOR` (or `states SELECTOR`) compiles one
function's unit under instrumented C1XX/C2 across the compiler states its
source reaches only indirectly, scores the function against retail in each
state with the build's objdiff, and reports which states reproduce retail
and what each would ask of the source.

The unit's front end runs once (`/d1il`). Every C2 knob replays that frozen
IL through the trace shim with one input set; the heap knob recompiles the
unit through a C1XX-slot shim. Nothing produced here is a matching
artifact: a patched compiler's object is never scored into the ledger or
committed.

Knobs (`--knob`, comma separated, in order of value):

* ``handles``  IL handle shift k (mod 64), uniform (a top-of-unit insert)
               and positional: k more handles before the creation point of
               each cluster of the function's relevant data handles (the
               data symbols and literals it addresses; handle-period.md).
* ``phase``    the leftover phase flag 0/1 (phase-flag.md).
* ``inline``   the /Ob2 budget: the traced replay's root-cost windows and
               one/two-edit site fits (inline_replay, inline_solve), each
               window checked with a real C2 run at that root cost.
* ``rotate``   the EAX/ECX/EDX scratch cursor (regalloc.md 3a): one more or
               one fewer rotating request just before request n.
* ``color``    C2's global coloring order (color-trace): each decision
               forced to its next eligible register, then the improving
               ones together.
* ``priority`` a coloring group's priority raised or lowered by the amount
               the improving color alternatives need (C2 reorders and
               colors itself; regalloc.md 3b, `color-trace --priority`).
* ``linkage``  each addressed data symbol with the other storage class
               (file static <-> external definition), edited in the frozen
               gl record, every function of the unit scored for collateral
               (C2 substitutes a local copy by a static's storage but keeps
               it for an external: state-oracle.md, "Linkage").
* ``heap``     N bytes at the start of C1XX heap 0 (emission-order.md):
               per-class batch order of the object against retail's.

`--with` fixes a state for every probe (`cb=1400`, `handles=12`,
`handles=2864:12`, `rotate=79:1`, `reg=6:8`, `prio=17:3`,
`linkage=g_priceRatio:extern`, `rename=old:new`), so knobs
compose.
"""
from __future__ import annotations

import collections
import contextlib
import hashlib
import io
import json
import os
import re
import shutil
import struct
import sys
import threading
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

from homm3.vc6 import _common

STATES_ROOT = _common.EVIDENCE / "states"
PERIOD = 64
HEAP_PERIOD = 0x4000          # (address >> 2) & 0xFFF repeats every 16 KB
KNOBS = ("handles", "phase", "inline", "rotate", "color", "priority", "bins", "addr",
         "linkage", "heap")
DEFAULT_KNOBS = ("handles", "phase", "inline", "rotate", "color", "priority")
REGISTERS = {1: "eax", 2: "ecx", 3: "edx", 4: "ebx", 6: "ebp", 7: "esi", 8: "edi"}


# --------------------------------------------------------------------------
# pure pieces (tested in test_states.py)
# --------------------------------------------------------------------------

def windows(hits: dict[int, bool], period: int | None = None) -> list[tuple[int, int]]:
    """Maximal runs of consecutive keys whose value is true, as (lo, hi)
    inclusive. With a period, a run touching both ends wraps (lo > hi)."""
    keys = sorted(k for k, v in hits.items() if v)
    runs: list[list[int]] = []
    for k in keys:
        if runs and k == runs[-1][1] + 1:
            runs[-1][1] = k
        else:
            runs.append([k, k])
    if (period and len(runs) > 1 and runs[0][0] == 0 and runs[-1][1] == period - 1
            and all(k in hits for k in range(period))):
        last = runs.pop()
        runs[0][0] = last[0]
    return [tuple(r) for r in runs]


def sampled_windows(hits: dict[int, bool]) -> list[tuple[int, int]]:
    """Runs of true values over sorted sample points (not necessarily
    consecutive integers): neighbours in the sample merge."""
    runs: list[list[int]] = []
    previous = False
    for key in sorted(hits):
        if hits[key]:
            if previous:
                runs[-1][1] = key
            else:
                runs.append([key, key])
        previous = hits[key]
    return [tuple(r) for r in runs]


def format_window(lo: int, hi: int, period: int = PERIOD) -> str:
    """'+13..+26 (= -51..-38)' for a handle window modulo the period."""
    def span(a, b):
        return f"{a:+d}" if a == b else f"{a:+d}..{b:+d}"
    if lo > hi:
        return f"{span(lo - period, hi)} (mod {period})"
    return f"{span(lo, hi)} (= {span(lo - period, hi - period)})"


def cluster_handles(handles: dict[str, int], gap: int = 16) -> list[list[tuple[str, int]]]:
    """Relevant handles grouped into creation clusters: sorted by value, a
    new cluster wherever two neighbours are more than `gap` apart."""
    rows = sorted(handles.items(), key=lambda kv: kv[1])
    out: list[list[tuple[str, int]]] = []
    for name, value in rows:
        if out and value - out[-1][-1][1] <= gap:
            out[-1].append((name, value))
        else:
            out.append([(name, value)])
    return out


def parse_rotations(text: str, roots: set[str] | None = None) -> list[dict]:
    """`rotate root= n= cursor= [shift=] key= busy=` rows of the shim log."""
    rows = []
    for line in text.splitlines():
        if not line.startswith("rotate "):
            continue
        # name=, rec= and tuple= (when present) are single words too.
        fields = dict(word.split("=", 1) for word in line.split()[1:] if "=" in word)
        if roots is not None and fields["root"] not in roots:
            continue
        rows.append(dict(n=int(fields["n"]), cursor=int(fields["cursor"]),
                         shift=int(fields.get("shift", 0)), key=int(fields["key"], 16),
                         busy=int(fields["busy"], 16), name=fields.get("name"),
                         rec=fields.get("rec"), tuple=fields.get("tuple")))
    return rows


def rotation_label(d: int) -> str:
    """A cursor advance of d (mod 3) as a request-count change."""
    return {1: "one more rotating request", 2: "one fewer rotating request"}[d % 3]


def order_pairs(candidate: list[str], retail: list[str]) -> tuple[int, int, list[tuple[str, str]]]:
    """(pairs in retail's order, pairs compared, the out-of-order pairs) over
    the names both orders contain."""
    rank = {name: i for i, name in enumerate(retail)}
    common = [n for n in candidate if n in rank]
    good, bad = 0, []
    for i, a in enumerate(common):
        for b in common[i + 1:]:
            if rank[a] < rank[b]:
                good += 1
            else:
                bad.append((a, b))
    return good, good + len(bad), bad


def movable_pairs(orders: list[list[str]]) -> set[tuple[str, str]]:
    """Unordered name pairs whose relative order differs between orders."""
    seen: dict[tuple[str, str], set[bool]] = collections.defaultdict(set)
    for order in orders:
        rank = {n: i for i, n in enumerate(order)}
        names = sorted(rank)
        for i, a in enumerate(names):
            for b in names[i + 1:]:
                seen[a, b].add(rank[a] < rank[b])
    return {pair for pair, values in seen.items() if len(values) > 1}


def first_difference(a: bytes, b: bytes) -> int | None:
    """Offset of the first differing byte of two function bodies."""
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            return i
    return None if len(a) == len(b) else min(len(a), len(b))


def parse_with(items: list[str]) -> tuple[dict[str, str], int]:
    """--with NAME=VALUE pairs -> (shim environment, gl high-water shift)."""
    env: dict[str, str] = {}
    shift = 0
    for item in items or ():
        name, _, value = item.partition("=")
        if not value:
            raise ValueError(f"--with expects NAME=VALUE, not {item!r}")
        if name == "cb":
            env["HOMM3_VC6_CB_SET"] = f"*root*={int(value)}"
        elif name == "handles":
            h0, _, k = value.rpartition(":")
            env["HOMM3_VC6_HANDLE_SHIFT"] = f"{h0 or '1'}:{int(k)}"
            shift = int(k)
        elif name == "phase":
            env["HOMM3_VC6_PHASE"] = str(int(value))
        elif name == "rotate":
            env["HOMM3_VC6_ROTATE"] = value
        elif name == "reg":
            env["HOMM3_VC6_REG_FORCE"] = value
        elif name == "prio":
            env["HOMM3_VC6_PRIO_ADD"] = value
        elif name == "binfirst":
            env["HOMM3_VC6_BIN_FIRST"] = value
        elif name == "binswap":
            env["HOMM3_VC6_BIN_SWAP"] = value
        elif name == "addrswap":
            env["HOMM3_VC6_ADDR_SWAP"] = value
        elif name in GL_WITH:
            continue                    # gl stream edits: parse_gl_with
        elif name.startswith("HOMM3_VC6_"):
            env[name] = value
        else:
            raise ValueError(f"unknown --with knob {name!r}")
    return env, shift


def merge_env(base: dict[str, str], extra: dict[str, str]) -> dict[str, str]:
    """Probe environment over the --with base; list-valued knobs combine."""
    out = dict(base)
    for key, value in extra.items():
        if key in out and key in ("HOMM3_VC6_ROTATE", "HOMM3_VC6_REG_FORCE",
                                  "HOMM3_VC6_PRIO_ADD", "HOMM3_VC6_BIN_FIRST",
                                  "HOMM3_VC6_BIN_SWAP", "HOMM3_VC6_ADDR_SWAP"):
            out[key] = out[key] + "," + value
        else:
            out[key] = value
    return out


# --------------------------------------------------------------------------
# global symbol records (the linkage knob)
# --------------------------------------------------------------------------
#
# A data symbol's gl record (il-format.md 4.2) is its handle, its name and a
# tail of varints: type, 0, qualifiers, STORAGE, size (bit 15: initialized),
# flags (0x20: address taken somewhere in the unit). Storage is 1 for a
# definition with external linkage, 2 for an external reference (defined in
# another unit) and 4 for a file static. A static's name is `$name` (its
# object symbol `_name`), an external's the decorated `?name@@3...`. Editing
# the storage varint is the C2-only form of changing `static`: the front
# end's IL (ex, in, sy) is the same either way (il-diff of the two sources).

GL_WITH = ("linkage", "rename")
STORAGE = {"extern": 1, "ref": 2, "static": 4}
STORAGE_NAME = {v: k for k, v in STORAGE.items()}


def _varint(data: bytes, at: int) -> tuple[int, int]:
    """C2's IL varint (0x1071ca09): a signed byte, or 0x80 and a signed u16."""
    if data[at] == 0x80:
        return struct.unpack_from("<h", data, at + 1)[0], at + 3
    return struct.unpack_from("<b", data, at)[0], at + 1


def il_data_names(name: str) -> list[bytes]:
    """The gl spellings a data symbol can have: an object symbol `_x` (a C++
    file static) is `$x` in the IL; a decorated name is itself; a bare name
    is either a static's `$x` or an external's `?x@@3...` prefix."""
    if name.startswith("_") and not name.startswith("__"):
        return [b"$" + name[1:].encode("latin1")]
    if name.startswith(("?", "$")):
        return [name.encode("latin1")]
    return [b"$" + name.encode("latin1"), b"?" + name.encode("latin1") + b"@@3"]


def gl_data_record(gl: bytes, name: str) -> dict | None:
    """The gl data record of *name*: name span and the storage varint's
    offset, or None. Only a record whose tail parses as a data symbol's
    (storage 1, 2 or 4) is accepted."""
    for needle in il_data_names(name):
        exact = not needle.endswith(b"@@3")
        at = gl.find(needle)
        while at >= 0:
            end = gl.find(b"\0", at)
            text = gl[at:end]
            if end > 0 and (text == needle if exact else text.startswith(needle)) \
                    and gl[at - 1] in (0, 0x02) and end + 8 <= len(gl):
                _, i = _varint(gl, end + 1)            # type
                _, i = _varint(gl, i)                  # 0
                _, i = _varint(gl, i)                  # qualifiers
                storage, after = _varint(gl, i)
                if storage in STORAGE_NAME:
                    return {"name": text.decode("latin1"), "start": at, "end": end,
                            "storage_at": i, "storage": storage}
            at = gl.find(needle, at + 1)
    return None


def apply_gl_edits(gl: bytes, edits: list[tuple[str, str, str]]) -> bytes:
    """Apply ("linkage", name, extern|ref|static) and ("rename", old, new)
    edits to a gl stream. A rename keeps the record's form: `$old` becomes
    `$new`, `?old@@3...` becomes `?new@@3...`."""
    for kind, name, value in edits:
        record = gl_data_record(gl, name)
        if record is None:
            raise ValueError(f"no gl data record for {name!r}")
        if kind == "linkage":
            if value not in STORAGE:
                raise ValueError(f"linkage {value!r}: choose extern, ref or static")
            buf = bytearray(gl)
            buf[record["storage_at"]] = STORAGE[value]
            gl = bytes(buf)
        elif kind == "rename":
            old = record["name"]
            bare = name.lstrip("_$?").split("@@")[0]
            new = old.replace(bare, value.lstrip("_$?"), 1)
            gl = gl[:record["start"]] + new.encode("latin1") + gl[record["end"]:]
        else:
            raise ValueError(f"unknown gl edit {kind!r}")
    return gl


def parse_gl_with(items: list[str]) -> list[tuple[str, str, str]]:
    """--with linkage=NAME:extern|ref|static and rename=OLD:NEW -> gl edits."""
    out = []
    for item in items or ():
        name, _, value = item.partition("=")
        if name in GL_WITH:
            symbol, sep, arg = value.rpartition(":")
            if not sep or not symbol or not arg:
                raise ValueError(f"--with {name} expects SYMBOL:VALUE, not {value!r}")
            out.append((name, symbol, arg))
    return out


# --------------------------------------------------------------------------
# the replay oracle
# --------------------------------------------------------------------------

@dataclass
class Probe:
    knob: str
    label: str
    env: dict = field(default_factory=dict)
    shift: int = 0                      # gl high-water raise (handle shifts)
    params: dict = field(default_factory=dict)
    gl: list = field(default_factory=list)  # gl record edits (linkage, rename)


@dataclass
class Result:
    probe: Probe
    sha: str
    score: float | None
    log: str = ""
    unit: dict | None = None            # every function's score (run(unit_scores=True))


_ANONYMOUS_SCOPE = re.compile(r"\?A0x[0-9A-Fa-f]+@|\?%[^@]+@")


def compiler_name(functions: dict[str, bytes], symbol: str) -> str:
    """`symbol` as the compiled object spells it: itself when present, else
    the one function equal to it outside its anonymous-namespace scopes."""
    if symbol in functions or not _ANONYMOUS_SCOPE.search(symbol):
        return symbol
    key = _ANONYMOUS_SCOPE.sub("?%@", symbol)
    matches = [name for name in functions if _ANONYMOUS_SCOPE.sub("?%@", name) == key]
    return matches[0] if len(matches) == 1 else symbol


class Oracle:
    """One function: its unit's frozen capture, parallel replays through the
    inline-trace shim, and objdiff scores cached per distinct assembly."""

    def __init__(self, selector: str, unit: str | None, jobs: int, base: list[str]):
        from homm3.vc6 import _selection, _unit, inline_force
        self.selector = selector if unit is None else f"{unit}:{selector}"
        selected = _selection.retail(self.selector)
        self.unit, self.symbol, self.rva = selected.unit, selected.name, selected.rva
        # The compiler's own spelling of the function: the ledger names an
        # anonymous namespace by its normalized `?A0x..` form, the object
        # by VC6's `?%<path><number>` (baseline resolves it).
        self.name = self.symbol
        self.source = Path(_unit.source_for_unit(self.unit)).resolve()
        self.flags = list(_unit.flags_for_unit(self.unit))
        self.jobs = jobs
        self.base_env, self.base_shift = parse_with(base)
        self.base_gl = parse_gl_with(base)
        self.workdir = (STATES_ROOT / self.unit /
                        hashlib.sha256(self.symbol.encode()).hexdigest()[:12]).resolve()
        if self.workdir.exists():
            shutil.rmtree(self.workdir)
        self.workdir.mkdir(parents=True)
        self.streams = inline_force.capture_unit(self.unit)
        self.cache: dict[str, float | None] = {}
        self.pending: dict[str, threading.Event] = {}
        self.bytes: dict[str, bytes] = {}
        self.lock = threading.Lock()
        self.serial = 0
        self.replays = 0

    # -- replay -----------------------------------------------------------
    def replay(self, probe: Probe, keep_log: bool = False) -> tuple[Path, str]:
        from homm3.core import cc_wrap
        from homm3.vc6 import unstable_state
        from homm3.vc6.shim import build
        with self.lock:
            self.serial += 1
            slot = self.workdir / f"slot{self.serial}"
        slot.mkdir(parents=True, exist_ok=True)
        out, log = slot / "compiled.obj", slot / "shim.log"
        log.write_text("")
        env = merge_env(self.base_env, probe.env)
        env.update({"MSVC_DIR": str(build.OVERLAY_MSVC),
                    "HOMM3_VC6_INLINE_TRACE": self.name,
                    "HOMM3_VC6_SHIM_LOG": cc_wrap.winepath_w(log)})
        shift = self.base_shift + probe.shift
        streams = unstable_state.shifted_streams(self.streams, shift)
        edits = self.base_gl + probe.gl
        if edits:
            streams = dict(streams, gl=apply_gl_edits(streams["gl"], edits))
        process = build._traceReplay(out, self.source, self.flags, streams, env)
        if process.returncode or not out.is_file():
            raise RuntimeError(f"replay {probe.label} failed:\n{build._tail(process)}")
        with self.lock:
            self.replays += 1
        text = log.read_text(encoding="latin1")
        if "main " not in text:
            raise RuntimeError("the trace shim did not see the function: is the "
                               "inline-trace C2 shim installed?")
        return out, (text if keep_log else "")

    def function(self, obj: Path) -> bytes:
        from homm3.vc6 import unstable_state
        code = unstable_state.object_functions(obj).get(self.name)
        if code is None:
            raise RuntimeError(f"{self.name} not emitted in {obj}")
        return code

    def score(self, obj: Path) -> tuple[str, float | None]:
        """objdiff score of the function's assembly, once per distinct one."""
        from homm3.vc6 import unstable_state
        code = self.function(obj)
        sha = hashlib.sha1(code).hexdigest()[:16]
        with self.lock:
            event = self.pending.get(sha)
            owner = event is None
            if owner:
                event = self.pending[sha] = threading.Event()
                self.bytes[sha] = code
        if owner:
            try:
                self.cache[sha] = unstable_state.score_object(self.unit, obj).get(self.symbol)
            finally:
                event.set()
        else:
            event.wait()
        return sha, self.cache.get(sha)

    def run(self, probes: list[Probe], keep_log: bool = False,
            unit_scores: bool = False) -> list[Result]:
        """Replay and score each probe; with *unit_scores* every function
        of the unit is scored too (Result.unit), for collateral."""
        from homm3.vc6 import unstable_state

        def one(probe: Probe) -> Result:
            obj, log = self.replay(probe, keep_log)
            if unit_scores:
                scores = unstable_state.score_object(self.unit, obj)
                sha = hashlib.sha1(self.function(obj)).hexdigest()[:16]
                with self.lock:
                    self.cache.setdefault(sha, scores.get(self.symbol))
                    self.bytes.setdefault(sha, self.function(obj))
                result = Result(probe, sha, scores.get(self.symbol), log, scores)
            else:
                sha, value = self.score(obj)
                result = Result(probe, sha, value, log)
            shutil.rmtree(obj.parent, ignore_errors=True)
            return result
        with ThreadPoolExecutor(max_workers=max(1, self.jobs)) as pool:
            return list(pool.map(one, probes))

    def baseline(self) -> Result:
        """Plain replay (no shim knob) and the shim's inertness gate."""
        from homm3.vc6 import unstable_state
        from homm3.vc6.shim import build
        plain = self.workdir / "plain"
        plain.mkdir(exist_ok=True)
        out = plain / "compiled.obj"
        process = build._traceReplay(out, self.source, self.flags, self.streams, None)
        if process.returncode or not out.is_file():
            raise RuntimeError("plain replay failed:\n" + build._tail(process))
        self.name = compiler_name(unstable_state.object_functions(out), self.symbol)
        plain_code = self.function(out)
        self.plain_score = unstable_state.score_object(self.unit, out).get(self.symbol)
        from homm3.vc6 import _unit
        built = _unit.base_obj(self.unit)
        # The capture has checkout spellings and no precompiled header; say
        # when that alone makes the function differ from the build's object.
        self.replay_is_build = (unstable_state.object_functions(built).get(self.name)
                                == plain_code) if built is not None else None
        saved = (self.base_env, self.base_shift, self.base_gl)
        self.base_env, self.base_shift, self.base_gl = {}, 0, []
        try:
            inert = self.run([Probe("base", "captured", {"HOMM3_VC6_PRIO_TRACE": "1"})],
                             keep_log=True)[0]
        finally:
            self.base_env, self.base_shift, self.base_gl = saved
        if self.bytes.get(inert.sha) != plain_code:
            raise RuntimeError("the trace shim with no knob set is not inert for this unit")
        self.roots = {line.split(" ", 2)[1] for line in inert.log.splitlines()
                      if line.startswith("sym ") and line.split(" ", 2)[2] == self.name}
        self.base_log = inert.log
        self.base_sha = inert.sha
        if self.base_env or self.base_shift or self.base_gl:
            self.base = self.run([Probe("base", "with " + " ".join(
                sorted(self.base_env) + [f"{k}={n}:{v}" for k, n, v in self.base_gl]))],
                                 keep_log=True)[0]
        else:
            self.base = inert
        return self.base


# --------------------------------------------------------------------------
# knobs
# --------------------------------------------------------------------------

def function_typed(obj: Path) -> set[str]:
    """Names whose COFF symbol is function-typed (0x20), defined or not."""
    data = obj.read_bytes()
    _, nsym = struct.unpack_from("<II", data, 8)
    symptr = struct.unpack_from("<I", data, 8)[0]
    strtab = symptr + nsym * 18
    out, i = set(), 0
    while i < nsym:
        entry = data[symptr + i * 18:symptr + i * 18 + 18]
        if entry[:4] == b"\0\0\0\0":
            at = strtab + struct.unpack_from("<I", entry, 4)[0]
            name = data[at:data.index(b"\0", at)].decode("latin1")
        else:
            name = entry[:8].rstrip(b"\0").decode("latin1")
        if struct.unpack_from("<H", entry, 14)[0] == 0x20:
            out.add(name)
        i += 1 + entry[17]
    return out


def relevant_handles(oracle: Oracle) -> dict[str, int]:
    """IL handles of the data symbols and literals the function addresses
    (handle-period.md section 2): every non-function relocation target."""
    from homm3.vc6 import _il, state_impact
    obj = oracle.workdir / "plain" / "compiled.obj"
    refs = state_impact.object_references(obj).get(oracle.name, [])
    functions = function_typed(obj)
    names = []
    for target in refs:
        name = target[4:] if target.startswith("imm:") else target
        if name in functions or name in names or name.startswith((".", "$")):
            continue
        names.append(name)
    gl = oracle.streams["gl"]
    hw = _il.gl_highwater(gl)
    out = {}
    for name in names:
        needle = state_impact.obj_to_il_name(name).encode("latin1") + b"\0"
        at = gl.find(needle)
        while at >= 0:
            handle = state_impact.decode_record_handle(gl, at, hw)
            if handle is not None:
                out[name] = handle
                break
            at = gl.find(needle, at + 1)
    return out


def knob_handles(oracle: Oracle, offsets: int, positions: int) -> dict:
    probes = [Probe("handles", f"k={k}", {"HOMM3_VC6_HANDLE_SHIFT": f"1:{k}"} if k else {},
                    k, {"k": k, "h0": 1}) for k in range(offsets)]
    handles = relevant_handles(oracle)
    clusters = cluster_handles(handles)
    for index, cluster in enumerate(clusters[1:positions + 1], 1):
        h0 = cluster[0][1]
        probes += [Probe("handles", f"h0={h0:x} k={k}",
                         {"HOMM3_VC6_HANDLE_SHIFT": f"{h0:x}:{k}"}, k,
                         {"k": k, "h0": h0, "cluster": index}) for k in range(1, offsets)]
    results = oracle.run(probes)
    report = {"relevant": {n: h for n, h in sorted(handles.items(), key=lambda kv: kv[1])},
              "clusters": [[n for n, _ in c] for c in clusters], "sweeps": []}
    by_cluster: dict[int, list[Result]] = collections.defaultdict(list)
    for r in results:
        by_cluster[r.probe.params.get("cluster", 0)].append(r)
    for index, rows in sorted(by_cluster.items()):
        if index:
            rows = [Result(Probe("handles", "k=0", params={"k": 0}), oracle.base.sha,
                           oracle.base.score)] + rows
        scores = {r.probe.params["k"]: r.score for r in rows}
        exact = {k: (s or 0) >= 100.0 for k, s in scores.items()}
        best = max(scores.values(), key=lambda s: s or 0)
        before = clusters[index][0][0] if index < len(clusters) else None
        report["sweeps"].append(dict(
            cluster=index, before=before if index else "the top of the unit",
            h0=clusters[index][0][1] if index and index < len(clusters) else 1,
            classes=len({r.sha for r in rows}), scores=scores,
            exact=windows(exact, offsets if offsets == PERIOD else None),
            best=best, best_windows=windows({k: s == best for k, s in scores.items()},
                                            offsets if offsets == PERIOD else None)))
    return report


def knob_phase(oracle: Oracle) -> dict:
    results = oracle.run([Probe("phase", f"phase={p}", {"HOMM3_VC6_PHASE": str(p)})
                          for p in (0, 1)])
    return {"scores": {r.probe.label: r.score for r in results},
            "captured": _phase_of(oracle.base_log)}


def _phase_of(log: str) -> int | None:
    for line in log.splitlines():
        if line.startswith("main ") and " phase=" in line:
            return int(line.split(" phase=")[1].split()[0])
    return None


def _root_cb(log: str) -> int | None:
    for line in log.splitlines():
        if line.startswith("main ") and " cb=" in line:
            return int(line.split(" cb=")[1].split()[0])
    return None


def _trace_shim() -> None:
    from homm3.vc6.shim import build
    with contextlib.redirect_stdout(sys.stderr):
        build.compile_shim(inlineTrace=True)


def knob_inline(oracle: Oracle, cb_range: str | None) -> dict:
    """Traced-replay windows and solver fits, each window checked by C2."""
    from homm3.vc6 import inline_model, inline_replay, inline_trace, _unit
    report: dict = {"root_cb": _root_cb(oracle.base_log)}
    base_obj = _unit.base_obj(oracle.unit)
    analytic = []
    if base_obj is None:
        report["note"] = f"no build object for {oracle.unit}; run homm3 build --fast"
    else:
        try:
            with contextlib.redirect_stdout(sys.stderr):
                trace = inline_trace.capture_tu(oracle.source, oracle.flags, base_obj,
                                                filter_text=oracle.name)
        except (ValueError, RuntimeError) as exc:
            trace = None
            report["note"] = f"no inline trace: {exc}"
        finally:
            # capture_tu restores the hook-free shim; the knobs need the trace shim
            _trace_shim()
        if trace is not None:
            roots = [r for r in trace["roots"] if r["symbol"] == oracle.name]
            targets = inline_model._unit_targets(oracle.unit)
            rows = (inline_model.site_divergences(roots, targets) if targets is not None
                    else [])
            report["reproduced"] = bool(roots and roots[0].get("reproduced"))
            if not roots:
                report["note"] = "the root has no budget tests"
            elif not rows:
                report["divergences"] = []
                report["note"] = "every traced inline decision already gives retail's calls"
            else:
                root, row = roots[0], rows[0]
                wanted = {c["callee"]: c["retail_calls"] - c["base_calls"] for c in row["callees"]}
                report["divergences"] = [dict(callee=c["callee"], ours=c["base_calls"],
                                              retail=c["retail_calls"]) for c in row["callees"]]
                target = row.get("target")
                analytic = inline_replay.cb_windows(root, wanted, max(1, root["cb"] // 2),
                                                    root["cb"] * 2 + 200,
                                                    group=target.group if target else None)
                report["cb_windows"] = analytic
                report["solver"] = _solve(oracle, trace)
    values = set()
    for w in analytic:
        values |= {w["low"], (w["low"] + w["high"]) // 2, w["high"]}
    if cb_range:
        lo, hi, *step = (int(x) for x in cb_range.split(":"))
        values |= set(range(lo, hi + 1, step[0] if step else 1))
    elif report.get("divergences") and report.get("root_cb"):
        # the call-count windows are not the whole story (GameMapHeader's best
        # real cost lay outside them): also a coarse real sweep around the root
        cb = report["root_cb"]
        values |= set(range(max(1, cb - 120), cb + 41, 4))
    if values:
        results = oracle.run([Probe("inline", f"cb={v}", {"HOMM3_VC6_CB_SET": f"*root*={v}"},
                                    params={"cb": v}) for v in sorted(values)])
        report["real"] = {r.probe.params["cb"]: r.score for r in results}
        report["real_exact"] = sampled_windows({k: (v or 0) >= 100.0
                                                for k, v in report["real"].items()})
        best = max(report["real"].values(), key=lambda v: v or 0)
        report["real_best"] = dict(score=best, at=sampled_windows(
            {k: v == best for k, v in report["real"].items()}))
    return report


def _solve(oracle: Oracle, trace: dict) -> list[dict]:
    """One/two-edit fits from inline_solve, as `predict-inline --solve`."""
    import argparse
    from homm3.vc6 import inline_model
    out = oracle.workdir / "solve.json"
    args = argparse.Namespace(tu=oracle.unit, root=oracle.name, json=False,
                              json_out=str(out), max_edits=2, max_insert=12, top=6,
                              seconds=60.0)
    rows = inline_model.site_divergences(trace["roots"], inline_model._unit_targets(oracle.unit))
    text = io.StringIO()
    try:
        with contextlib.redirect_stdout(text):
            inline_model.run_solve(args, trace, rows, oracle.flags)
    except SystemExit:
        pass
    if not out.is_file():
        return []
    data = json.loads(out.read_text())
    fits = []
    for root in data.get("roots", []):
        for fit in root.get("fits", [])[:6]:
            fits.append(fit)
    return fits


def knob_rotate(oracle: Oracle, span: str | None) -> dict:
    from homm3.vc6 import inline_force
    rows = parse_rotations(oracle.base.log,
                           inline_force._root_addresses(oracle.base.log, oracle.name))
    report = {"requests": len(rows)}
    if not rows:
        report["note"] = "no rotating scratch request in this function"
        return report
    lo, hi = 1, len(rows)
    if span:
        a, _, b = span.partition(":")
        lo, hi = int(a or 1), int(b or len(rows))
    probes = [Probe("rotate", f"n={n} d={d}", {"HOMM3_VC6_ROTATE": f"{n}:{d}"},
                    params={"n": n, "d": d}) for n in range(lo, hi + 1) for d in (1, 2)]
    results = oracle.run(probes)
    report["probes"] = [dict(n=r.probe.params["n"], d=r.probe.params["d"], score=r.score,
                             sha=r.sha) for r in results]
    best = sorted(report["probes"], key=lambda p: -(p["score"] or 0))[:8]
    base = oracle.bytes.get(oracle.base.sha, b"")
    for row in best:
        row["first_diff"] = first_difference(base, oracle.bytes.get(row["sha"], b""))
    report["best"] = best
    return report


_BIN_VAR = re.compile(r"^binvar root=(\w+) n=(\d+) kind=(\d+) sym=(\w+) size=(\d+) "
                      r"weight=(\d+) var=(\d+)(?: as=\w+(?:/(\S+))?)?")
_BIN = re.compile(r"^bin root=(\w+) i=(\d+) (fixed|movable) size=(\d+) refs=(\d+) "
                  r"key=(\d+)(?: members=(\S+))?")


def parse_bins(log: str, roots: set[str] | None = None) -> tuple[list[dict], list[dict]]:
    """The shim's stack-bin trace (HOMM3_VC6_BIN_TRACE): the back-end symbol
    list AssignStackBins walks ("binvar", in walk order) and the bins it
    built ("bin", in home order), each with its members (var index, handle,
    name). A root C2 compiles twice keeps its last listing."""
    variables: dict[str, list[dict]] = {}
    bins: dict[str, list[dict]] = {}
    for line in log.splitlines():
        m = _BIN_VAR.match(line)
        if m and (roots is None or m.group(1) in roots):
            rows = variables.setdefault(m.group(1), [])
            if m.group(2) == "0":
                rows.clear()
            rows.append(dict(n=int(m.group(2)), kind=int(m.group(3)),
                             handle=int(m.group(4), 16), size=int(m.group(5)),
                             weight=int(m.group(6)), var=int(m.group(7)),
                             name=m.group(8)))
            continue
        m = _BIN.match(line)
        if m and (roots is None or m.group(1) in roots):
            rows = bins.setdefault(m.group(1), [])
            if m.group(2) == "0":
                rows.clear()
            members = []
            for item in (m.group(7) or "").split(","):
                if not item:
                    continue
                index, _, sym = item.partition(":")
                handle, _, name = sym.partition("/")
                members.append(dict(var=int(index), handle=int(handle, 16) if handle not in ("", "?") else None,
                                    name=name or None))
            rows.append(dict(i=int(m.group(2)), fixed=m.group(3) == "fixed",
                             size=int(m.group(4)), refs=int(m.group(5)),
                             key=int(m.group(6)), members=members))
    last = lambda d: d[list(d)[-1]] if d else []
    return last(variables), last(bins)


def knob_bins(oracle: Oracle, limit: int = 160) -> dict:
    """Stack-bin states: which value chooses its bin first (BIN_FIRST: the
    membership a creation-order change would give) and which bins trade
    homes (BIN_SWAP: the order a priority or tie change would give)."""
    traced = oracle.run([Probe("bins", "trace", {"HOMM3_VC6_BIN_TRACE": "1"})], keep_log=True)[0]
    roots = oracle.roots or None
    variables, bins = parse_bins(traced.log, roots)
    report: dict = {"variables": variables, "bins": bins}
    if not bins:
        report["note"] = "no stack bins traced for this function"
        return report
    probes = []
    for v in variables:
        if v["kind"] != 5 and v["n"] > 0:
            probes.append(Probe("bins", f"first h{v['handle']:x}",
                                {"HOMM3_VC6_BIN_FIRST": f"{v['handle']:x}"},
                                params={"first": v["handle"], "name": v["name"]}))
    movable = [b["i"] for b in bins if not b["fixed"]]
    for x in range(len(movable)):
        for y in range(x + 1, len(movable)):
            a, b = movable[x], movable[y]
            if bins[a]["size"] == bins[b]["size"] or y == x + 1:
                probes.append(Probe("bins", f"swap {a}:{b}", {"HOMM3_VC6_BIN_SWAP": f"{a}:{b}"},
                                    params={"swap": (a, b)}))
    probes = probes[:limit]
    results = oracle.run(probes)
    base = oracle.base.score or 0
    rows = []
    for r in results:
        row = dict(label=r.probe.label, score=r.score, sha=r.sha, **r.probe.params)
        rows.append(row)
    improving = sorted((r for r in rows if (r["score"] or 0) > base),
                       key=lambda r: -(r["score"] or 0))
    # Second round: two improving edits together (two symbols choosing
    # first, in either order, or a first with a home swap).
    firsts = [r for r in improving if "first" in r][:6]
    swaps = [r for r in improving if "swap" in r][:4]
    pairs = []
    for a in firsts:
        for b in firsts:
            if a is not b:
                pairs.append(Probe("bins", f"first h{a['first']:x},h{b['first']:x}",
                                   {"HOMM3_VC6_BIN_FIRST": f"{a['first']:x},{b['first']:x}"},
                                   params={"first": [a["first"], b["first"]]}))
        for w in swaps:
            x, y = w["swap"]
            pairs.append(Probe("bins", f"first h{a['first']:x} + swap {x}:{y}",
                               {"HOMM3_VC6_BIN_FIRST": f"{a['first']:x}",
                                "HOMM3_VC6_BIN_SWAP": f"{x}:{y}"},
                               params={"first": [a["first"]], "swap": (x, y)}))
    for r in oracle.run(pairs):
        row = dict(label=r.probe.label, score=r.score, sha=r.sha, **r.probe.params)
        rows.append(row)
        if (r.score or 0) > base:
            improving.append(row)
    report["probes"] = rows
    report["improving"] = sorted(improving, key=lambda r: -(r["score"] or 0))
    return report


_ADDR = re.compile(r"^addr root=(\w+) n=(\d+) site=(\w+) base=(\w+) index=(\w+) scale=(\d+)")


def parse_addresses(log: str, roots: set[str] | None = None) -> list[dict]:
    """The shim's two-register address trace (HOMM3_VC6_ADDR_TRACE): every
    [base + index] tuple the selected root forms, in order, with the C2
    site that formed it and the operands' symbol handles."""
    rows: dict[str, list[dict]] = {}
    for line in log.splitlines():
        m = _ADDR.match(line)
        if not m or (roots is not None and m.group(1) not in roots):
            continue
        out = rows.setdefault(m.group(1), [])
        if m.group(2) == "1":
            out.clear()
        out.append(dict(n=int(m.group(2)), site=int(m.group(3), 16), base=int(m.group(4), 16),
                        index=int(m.group(5), 16), scale=int(m.group(6))))
    return rows[list(rows)[-1]] if rows else []


def knob_addr(oracle: Oracle, limit: int = 200) -> dict:
    """Base/index order of each scale-1 [base + index] address: the tuple
    formed with its operands exchanged, one at a time, then improving pairs."""
    traced = oracle.run([Probe("addr", "trace", {"HOMM3_VC6_ADDR_TRACE": "1"})], keep_log=True)[0]
    rows = parse_addresses(traced.log, oracle.roots or None)
    report: dict = {"addresses": rows}
    swappable = [r for r in rows if r["scale"] == 0]
    if not swappable:
        report["note"] = "no scale-1 two-register address in this function"
        return report
    probes = [Probe("addr", f"swap #{r['n']}", {"HOMM3_VC6_ADDR_SWAP": str(r["n"])},
                    params={"n": [r["n"]], "base": r["base"], "index": r["index"]})
              for r in swappable[:limit]]
    base = oracle.base.score or 0
    results = oracle.run(probes)
    out = [dict(label=r.probe.label, score=r.score, sha=r.sha, **r.probe.params) for r in results]
    improving = sorted((r for r in out if (r["score"] or 0) > base), key=lambda r: -(r["score"] or 0))
    top = improving[:6]
    pairs = [Probe("addr", f"swap #{a['n'][0]},#{b['n'][0]}",
                   {"HOMM3_VC6_ADDR_SWAP": f"{a['n'][0]},{b['n'][0]}"},
                   params={"n": [a["n"][0], b["n"][0]]})
             for i, a in enumerate(top) for b in top[i + 1:]]
    for r in oracle.run(pairs):
        row = dict(label=r.probe.label, score=r.score, sha=r.sha, **r.probe.params)
        out.append(row)
        if (r.score or 0) > base:
            improving.append(row)
    report["probes"] = out
    report["improving"] = sorted(improving, key=lambda r: -(r["score"] or 0))
    return report


def collateral(base: dict | None, scores: dict | None, skip: str) -> list[dict]:
    """Functions of the unit, other than *skip*, whose score moved."""
    if not base or not scores:
        return []
    out = []
    for name, before in base.items():
        after = scores.get(name)
        if name != skip and after != before:
            out.append({"function": name, "before": before, "after": after})
    return sorted(out, key=lambda r: ((r["before"] or 0) < 100, r["function"]))


def knob_linkage(oracle: Oracle, limit: int = 40) -> dict:
    """Each data symbol the function addresses compiled with the other
    linkage (a file static as an external definition, an external as a
    file static) for C2 only, every function of the unit scored for
    collateral; then the improving flips in pairs."""
    # String literals (`??_C@`) are the compiler's: no source spelling
    # changes their linkage.
    names = [n for n in relevant_handles(oracle) if not n.startswith("??_C@")]
    gl = apply_gl_edits(oracle.streams["gl"], oracle.base_gl)
    records = {}
    for name in names:
        record = gl_data_record(gl, name)
        if record is not None:
            records[name] = record
    report: dict = {"symbols": {n: STORAGE_NAME[r["storage"]] for n, r in records.items()}}
    if not records:
        report["note"] = "the function addresses no data symbol with a gl data record"
        return report
    base = oracle.run([Probe("linkage", "base")], unit_scores=True)[0]
    report["base_unit"] = base.unit

    def flip(name: str) -> tuple[str, str, str]:
        return ("linkage", name, "static" if records[name]["storage"] != 4 else "extern")

    probes = [Probe("linkage", f"{n} {flip(n)[2]}", gl=[flip(n)], params={"symbols": [n]})
              for n in list(records)[:limit]]
    rows = []
    for r in oracle.run(probes, unit_scores=True):
        rows.append(dict(label=r.probe.label, score=r.score, sha=r.sha,
                         symbols=r.probe.params["symbols"],
                         collateral=collateral(base.unit, r.unit, oracle.symbol)))
    floor = base.score or 0
    improving = [r for r in rows if (r["score"] or 0) > floor]
    top = sorted(improving, key=lambda r: -(r["score"] or 0))[:6]
    pairs = [Probe("linkage", f"{a['label']} + {b['label']}",
                   gl=[flip(a["symbols"][0]), flip(b["symbols"][0])],
                   params={"symbols": a["symbols"] + b["symbols"]})
             for i, a in enumerate(top) for b in top[i + 1:]]
    for r in oracle.run(pairs, unit_scores=True):
        row = dict(label=r.probe.label, score=r.score, sha=r.sha,
                   symbols=r.probe.params["symbols"],
                   collateral=collateral(base.unit, r.unit, oracle.symbol))
        rows.append(row)
        if (r.score or 0) > floor:
            improving.append(row)
    report["probes"] = rows
    report["improving"] = sorted(improving, key=lambda r: -(r["score"] or 0))
    return report


def knob_color(oracle: Oracle) -> dict:
    from homm3.vc6 import color_trace, inline_force
    decisions = inline_force.parse_colors(oracle.base.log, oracle.name)
    probes = []
    for d in decisions:
        other = color_trace.alternative(d) if d["chosen"] else 0
        if other:
            probes.append(Probe("color", f"k={d['k']}->{REGISTERS.get(other, other)}",
                                {"HOMM3_VC6_REG_FORCE": f"{d['k']}:{other}"},
                                params={"k": d["k"], "reg": other}))
    results = oracle.run(probes) if probes else []
    base = oracle.base.score or 0
    rows = [dict(k=r.probe.params["k"], reg=REGISTERS.get(r.probe.params["reg"]),
                 priority=next(d["priority"] for d in decisions if d["k"] == r.probe.params["k"]),
                 score=r.score) for r in results]
    better = [r for r in results if (r.score or 0) > base]
    for row in rows:
        row["needs"] = _color_target(decisions, row["k"], row["reg"])
    combined = None
    if len(better) > 1:
        spec = ",".join(f"{r.probe.params['k']}:{r.probe.params['reg']}" for r in better)
        combined = oracle.run([Probe("color", "combined", {"HOMM3_VC6_REG_FORCE": spec},
                                     params={"spec": spec})])[0]
    return {"decisions": len(decisions), "probes": rows,
            "improving": [dict(k=r.probe.params["k"], reg=REGISTERS.get(r.probe.params["reg"]),
                               score=r.score,
                               needs=_color_target(decisions, r.probe.params["k"],
                                                   REGISTERS.get(r.probe.params["reg"])))
                          for r in better],
            "combined": dict(spec=combined.probe.params["spec"], score=combined.score)
            if combined else None}


def _color_target(decisions: list[dict], k: int, reg: str | None) -> str:
    """What a forced alternative asks of the priorities: the latest earlier
    group that took that register would have to come after group k."""
    number = next((n for n, name in REGISTERS.items() if name == reg), None)
    me = next((d for d in decisions if d["k"] == k), None)
    holder = next((d for d in reversed(decisions)
                   if d["k"] < k and d["chosen"] == number), None)
    if me is None:
        return ""
    if holder is None:
        return f"group k={k} (priority {me['priority']}) to cost {reg} least"
    return (f"group k={k} (priority {me['priority']}) colored before k={holder['k']} "
            f"(priority {holder['priority']}, holds {reg})")


def priority_needs(decisions: list[dict], k: int, reg: int,
                   nearest: int = 3) -> list[tuple[int, int]]:
    """(handle, delta) pairs that would let group k take `reg` by ordering.
    Which earlier holder of `reg` interferes with k is not logged, so for
    each of the nearest earlier holders: k raised just over it (ties go to
    the larger tie key), or that holder lowered just under k; and k raised
    over all of them."""
    me = next((d for d in decisions if d["k"] == k), None)
    holders = [d for d in decisions if d["k"] < k and d["chosen"] == reg and "handle" in d]
    if me is None or "handle" not in me or not holders:
        return []
    holders = holders[::-1][:nearest]

    def wins(a, b):           # extra priority a needs to precede b
        return b["priority"] - a["priority"] + (0 if a.get("tie", 0) > b.get("tie", 0) else 1)
    out: list[tuple[int, int]] = []
    for h in holders:
        out += [(me["handle"], wins(me, h)), (h["handle"], -wins(me, h))]
    out.append((me["handle"], max(wins(me, h) for h in holders)))
    seen, unique = set(), []
    for pair in out:
        if pair not in seen:
            seen.add(pair)
            unique.append(pair)
    return unique


def knob_priority(oracle: Oracle, color: dict | None, sweep: str | None) -> dict:
    from homm3.vc6 import inline_force
    decisions = inline_force.parse_colors(oracle.base.log, oracle.name)
    by_handle = {d.get("handle"): d for d in decisions if "handle" in d}
    asks: list[tuple[int, int]] = []
    for row in (color or {}).get("improving", []):
        number = next(n for n, name in REGISTERS.items() if name == row["reg"])
        asks += priority_needs(decisions, row["k"], number)
    probes = []
    for handle, need in asks:
        for delta in sorted({need, need + (1 if need > 0 else -1) * 2,
                             need + (1 if need > 0 else -1) * 6}):
            probes.append(Probe("priority", f"h{handle:x}{delta:+d}",
                                {"HOMM3_VC6_PRIO_ADD": f"{handle:x}:{delta}"},
                                params={"handle": handle, "delta": delta}))
    if sweep:
        handle, lo, hi = sweep.split(":")
        probes += [Probe("priority", f"h{handle}{d:+d}", {"HOMM3_VC6_PRIO_ADD": f"{handle}:{d}"},
                         params={"handle": int(handle, 16), "delta": d})
                   for d in range(int(lo), int(hi) + 1) if d]
    seen, unique = set(), []
    for p in probes:
        key = (p.params["handle"], p.params["delta"])
        if key not in seen:
            seen.add(key)
            unique.append(p)
    results = oracle.run(unique) if unique else []
    rows = []
    for r in results:
        d = by_handle.get(r.probe.params["handle"], {})
        rows.append(dict(handle=r.probe.params["handle"], delta=r.probe.params["delta"],
                         k=d.get("k"), priority=d.get("priority"), score=r.score))
    rows.sort(key=lambda row: -(row["score"] or 0))
    return {"probes": rows}


# --------------------------------------------------------------------------
# heap knob: C1XX recompiles, emission order against retail
# --------------------------------------------------------------------------

def object_order(obj: Path) -> list[str]:
    from homm3.vc6 import state_impact
    return state_impact.object_symbols(obj)[0]


def placement_order(text: str, unit: str, gap: int = 0x1000) -> list[str]:
    """The unit's functions in retail address order, from a placements.tsv
    (address, size, kind, name, unit, ...), within its largest run of
    functions less than `gap` bytes apart."""
    rows = []
    for line in text.splitlines():
        if not line or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) >= 5 and parts[2] == "func" and parts[4] == unit:
            rows.append((int(parts[0], 16), parts[3]))
    rows.sort()
    # The unit's own contiguous run; a COMDAT copy the linker took from
    # another object stands elsewhere and says nothing about this object.
    runs: list[list[tuple[int, str]]] = []
    for row in rows:
        if runs and row[0] - runs[-1][-1][0] <= gap:
            runs[-1].append(row)
        else:
            runs.append([row])
    best = max(runs, key=len, default=[])
    return [name for _, name in best]


def retail_unit_order(unit: str) -> list[str]:
    from homm3.core.images import path as image_path
    table = _common.REPO / image_path("config/retail/placements.tsv")
    if not table.is_file():          # the game keeps no placements table
        return []
    return placement_order(table.read_text(encoding="latin1"), unit)


def build_compile(out: Path, unit: str, source: Path, flags: list[str],
                  env: dict[str, str]):
    """One compile exactly as the build's ninja edge runs it: retail's source
    spelling and frozen clock (homm3.core.retail_source), so the heap holds
    retail's path strings and anonymous-namespace number."""
    import subprocess
    from homm3.core import retail_source
    from homm3.vc6 import _unit
    presented = retail_source.presentations(_common.REPO, _unit._manifest()["unit"])[unit]
    full = os.environ.copy()
    full.pop("MSVC_DIR", None)
    full.update(env)
    full["PYTHONPATH"] = str(_common.REPO / "scripts") + os.pathsep + full.get("PYTHONPATH", "")
    command = [sys.executable, "-m", "homm3.core.cc_wrap", "--out", str(out), "--src",
               str(source), "--retail-source", presented.source,
               "--compiled", str(presented.compiled), "--", *flags]
    return subprocess.run(command, env=full, capture_output=True, text=True)


def knob_heap(unit: str, pads: list[int], jobs: int, watch: list[str]) -> dict:
    """Compile `unit` normally (retail spellings) with N bytes before heap 0's
    first allocation; compare each object's function order with retail's."""
    from homm3.sema import _asm
    from homm3.vc6 import _unit
    from homm3.vc6.shim import build
    overlay = build.build_c1xx_overlay()
    source, flags = _unit.source_for_unit(unit), list(_unit.flags_for_unit(unit))
    work = (STATES_ROOT / unit / "heap").resolve()
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    pch = next((f for f in flags if f.upper().startswith("/YU")), None)
    creator = None
    if pch:
        from homm3.vc6._unit import _manifest
        header = pch[3:]
        for row in _manifest().get("unit", []):
            profile = _manifest().get("flags", {}).get(row.get("flags"), [])
            if any(f.upper() == "/YC" + header.upper() for f in profile):
                creator = (row["unit"], _common.REPO / row["source"], list(profile))
    retail_order = retail_unit_order(unit)

    def one(pad: int) -> tuple[int, list[str]]:
        slot = work / f"pad{pad}"
        slot.mkdir()
        env = {"MSVC_DIR": str(overlay)}
        if pad:
            env["HOMM3_C1XX_HEAP_PAD"] = str(pad)
        if creator:
            # a /Yu reader maps the creator's heap: pad the .pch as well
            process = build_compile(slot / f"{creator[0]}.obj", creator[0], creator[1],
                                    creator[2], env)
            if process.returncode:
                raise RuntimeError(f"pch at pad {pad} failed:\n{build._tail(process)}")
        out = slot / f"{unit}.obj"
        process = build_compile(out, unit, source, flags, env)
        if process.returncode or not out.is_file():
            raise RuntimeError(f"compile at pad {pad} failed:\n{build._tail(process)}")
        order = object_order(out)
        shutil.rmtree(slot, ignore_errors=True)
        return pad, order

    with ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
        orders = dict(pool.map(one, pads))
    distinct: dict[tuple, list[int]] = {}
    for pad in sorted(orders):
        distinct.setdefault(tuple(orders[pad]), []).append(pad)
    movable = movable_pairs([list(o) for o in distinct])
    rank = {n: i for i, n in enumerate(retail_order)}
    variants = []
    for order, at in distinct.items():
        good, total, bad = order_pairs(list(order), retail_order)
        moved_good = sum(1 for a, b in movable
                         if a in rank and b in rank and a in order and b in order
                         and (order.index(a) < order.index(b)) == (rank[a] < rank[b]))
        moved_total = sum(1 for a, b in movable if a in rank and b in rank)
        variants.append(dict(
            pads=at, pairs_in_retail_order=good, pairs=total,
            movable_in_retail_order=moved_good, movable=moved_total,
            out_of_order=[list(p) for p in bad[:12]],
            watch={w: [i for i, n in enumerate(order) if w in n] for w in watch},
            order=list(order)))
    variants.sort(key=lambda v: (-v["pairs_in_retail_order"], v["pads"][0]))
    built = _unit.base_obj(unit)
    same = (object_order(built) == orders[0]) if built is not None and 0 in orders else None
    return {"unit": unit, "pads": sorted(orders), "orders": len(distinct),
            "pad0_is_build_order": same,
            "movable_pairs": len(movable), "retail_order": retail_order,
            "variants": variants,
            "pch_creator": creator[0] if creator else None}


def heap_pads(spec: str | None) -> list[int]:
    """'0:16384:256' style range (end exclusive); default the 16 KB cycle in
    256-byte steps."""
    lo, hi, step = 0, HEAP_PERIOD, 256
    if spec:
        parts = [int(x, 0) for x in spec.split(":")]
        lo, hi = parts[0], parts[1] if len(parts) > 1 else HEAP_PERIOD
        step = parts[2] if len(parts) > 2 else step
    return list(range(lo, hi, step))


# --------------------------------------------------------------------------
# reporting
# --------------------------------------------------------------------------

def _pct(value) -> str:
    return "-" if value is None else f"{value:.2f}"


def format_report(report: dict) -> str:
    out = [f"[states] {report['symbol']} ({report['unit']}"
           + (f", retail 0x{report['rva']:x})" if report.get("rva") else ")")]
    if "plain_score" in report:
        out.append(f"  current {_pct(report.get('plain_score'))}"
                   + (f"; with {' '.join(report['with'])}: {_pct(report.get('base_score'))}"
                      if report.get("with") else ""))
    out.append("  patched-compiler output is diagnostic only: never scored into the ledger")
    if report.get("replay_is_build") is False:
        out.append("  NOTE: the frozen capture's function differs from the build object's "
                   "(checkout spellings / no .pch); states are relative to the capture")
    reach = []
    h = report.get("handles")
    if h:
        out.append(f"[handles] relevant: " + (", ".join(f"{n}={v:#x}" for n, v in
                                                        list(h["relevant"].items())[:10])
                                              or "none (no addressed data symbol)"))
        for sweep in h["sweeps"]:
            where = sweep["before"]
            line = (f"  shift before {where}: {sweep['classes']} assemblies, best "
                    f"{_pct(sweep['best'])} at " +
                    ", ".join(format_window(a, b) for a, b in sweep["best_windows"][:4]))
            out.append(line)
            if sweep["exact"]:
                text = ", ".join(format_window(a, b) for a, b in sweep["exact"])
                out.append(f"    EXACT at {text} handles before {where}")
                reach.append(f"{text} handles (mod 64) before {where}")
    p = report.get("phase")
    if p:
        out.append(f"[phase] captured {p['captured']}: " +
                   ", ".join(f"{k} {_pct(v)}" for k, v in p["scores"].items()))
        for k, v in p["scores"].items():
            if (v or 0) >= 100 and (report.get("base_score") or 0) < 100:
                reach.append(f"{k} (the previous function compiled leaves it)")
    i = report.get("inline")
    if i:
        out.append(f"[inline] root cb {i.get('root_cb')}"
                   + (f"; {i['note']}" if i.get("note") else ""))
        for d in i.get("divergences", [])[:8]:
            out.append(f"  {d['callee']}: ours {d['ours']} retail {d['retail']}")
        if "cb_windows" in i:
            text = ", ".join(f"{w['low']}..{w['high']}" + ("?" if w["incomplete"] else "")
                             for w in i["cb_windows"]) or "none"
            out.append(f"  replay: retail's calls at root cb {text}")
        for fit in i.get("solver", [])[:4]:
            edits = "; ".join(e.get("text") or e.get("kind", "?") for e in fit.get("edits", []))
            window = fit.get("cb_window")
            out.append(f"  fit: {edits}" + (f" (holds for root cost {window[0]:+d}..{window[1]:+d})"
                                             if window else ""))
        if i.get("real"):
            out.append("  real C2 at root cb: " +
                       ", ".join(f"{k}={_pct(v)}" for k, v in sorted(i["real"].items())))
            rb = i.get("real_best")
            if rb:
                out.append(f"  best real: {_pct(rb['score'])} at root cb " +
                           ", ".join(f"{a}..{b}" for a, b in rb["at"]) +
                           " (sampled points; edges are approximate)")
            for a, b in i.get("real_exact", []):
                reach.append(f"root cost {a}..{b} (inline budget)")
    r = report.get("rotate")
    if r:
        out.append(f"[rotate] {r['requests']} rotating scratch requests"
                   + (f"; {r['note']}" if r.get("note") else ""))
        for row in r.get("best", [])[:6]:
            at = row.get("first_diff")
            out.append(f"  before request {row['n']}: {rotation_label(row['d'])} -> "
                       f"{_pct(row['score'])}" + (f" (code moves from +{at:#x})"
                                                  if at is not None else ""))
            if (row["score"] or 0) >= 100:
                reach.append(f"{rotation_label(row['d'])} before scratch request {row['n']}")
    c = report.get("color")
    if c:
        out.append(f"[color] {c['decisions']} global decisions; improving alternatives: "
                   + (", ".join(f"k={x['k']}->{x['reg']} {_pct(x['score'])}"
                                for x in c["improving"][:8]) or "none"))
        for x in c["improving"][:4]:
            if x.get("needs"):
                out.append(f"  k={x['k']}->{x['reg']}: needs {x['needs']} "
                           "(color-trace --priority shows the block terms)")
        if c.get("combined"):
            out.append(f"  together ({c['combined']['spec']}): {_pct(c['combined']['score'])}")
    pr = report.get("priority")
    if pr:
        out.append("[priority] " + (", ".join(
            f"h{x['handle']:x} (k={x['k']}, {x['priority']}) {x['delta']:+d}: {_pct(x['score'])}"
            for x in pr["probes"][:8]) or "no ordering alternative to test"))
        for x in pr["probes"]:
            if (x["score"] or 0) >= 100:
                reach.append(f"priority of h{x['handle']:x} {x['delta']:+d} "
                             f"({x['priority']} -> {x['priority'] + x['delta']})")
    bn = report.get("bins")
    if bn:
        out.append(f"[bins] {len(bn.get('bins', []))} stack bins over "
                   f"{len(bn.get('variables', []))} back-end symbols"
                   + (f"; {bn['note']}" if bn.get("note") else "")
                   + "; improving: " + (", ".join(
                       f"{x['label']}{'/' + x['name'] if x.get('name') else ''} {_pct(x['score'])}"
                       for x in bn.get("improving", [])[:8]) or "none"))
        for x in bn.get("improving", []):
            if (x["score"] or 0) >= 100:
                reach.append(f"stack bins: {x['label']}"
                             + (f" ({x['name']} chooses its bin first)" if x.get("name") else ""))
    ad = report.get("addr")
    if ad:
        out.append(f"[addr] {len(ad.get('addresses', []))} two-register addresses"
                   + (f"; {ad['note']}" if ad.get("note") else "")
                   + "; improving: " + (", ".join(
                       f"{x['label']}" + (f" (base h{x['base']:x}, index h{x['index']:x})"
                                          if "base" in x else "") + f" {_pct(x['score'])}"
                       for x in ad.get("improving", [])[:8]) or "none"))
        for x in ad.get("improving", []):
            if (x["score"] or 0) >= 100:
                reach.append(f"base/index exchanged at address {x['label'][5:]}")
    lk = report.get("linkage")
    if lk:
        out.append("[linkage] " + (", ".join(f"{n} {v}" for n, v in lk["symbols"].items())
                                   or "no data symbol")
                   + (f"; {lk['note']}" if lk.get("note") else ""))
        for x in lk.get("probes", []):
            drops = [c for c in x["collateral"] if (c["before"] or 0) >= 100]
            moved = len(x["collateral"])
            out.append(f"  {x['label']}: {_pct(x['score'])}"
                       + (f"; moves {moved} other function(s)" if moved else "")
                       + (f", {len(drops)} exact: " + ", ".join(
                           f"{c['function']} {_pct(c['after'])}" for c in drops[:4])
                          if drops else ""))
            if (x["score"] or 0) >= 100:
                reach.append(f"linkage {x['label']}"
                             + (f" ({len(drops)} exact function(s) of the unit drop)"
                                if drops else " (no exact function of the unit drops)"))
    hp = report.get("heap")
    if hp:
        out.append(f"[heap] {hp['orders']} function orders over {len(hp['pads'])} pads; "
                   f"{hp['movable_pairs']} movable pairs; pad 0 "
                   + {True: "is", False: "is NOT", None: "not compared with"}[
                       hp.get("pad0_is_build_order")] + " the build object's order")
        for v in hp["variants"][:6]:
            pads = v["pads"]
            out.append(f"  pads {pads[0]}..{pads[-1]} ({len(pads)}): "
                       f"{v['pairs_in_retail_order']}/{v['pairs']} pairs, movable "
                       f"{v['movable_in_retail_order']}/{v['movable']} in retail's order")
            for w, at in v["watch"].items():
                out.append(f"    {w} at {at}")
    out.append("[reach] " + ("; ".join(reach) if reach else
                             "no single probed state reproduces retail"))
    out.append("  A state names what the compiler needs, not a source edit: reach it only "
               "through a natural change with structural evidence (native declarations, "
               "owner headers, retail objects); padding, header splits or reshuffles "
               "made for the state are not recovered source.")
    return "\n".join(out) + "\n"


# --------------------------------------------------------------------------
# entry point
# --------------------------------------------------------------------------

@contextlib.contextmanager
def _overlay_lock():
    import fcntl
    from homm3.vc6.shim import build
    path = build.OVERLAY / "states.lock"
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w") as handle:
        try:
            fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            print("[states] another states run holds this worktree's shim overlay; waiting",
                  file=sys.stderr)
            fcntl.flock(handle, fcntl.LOCK_EX)
        yield


def run(args) -> int:
    if getattr(args, "image", None) and os.environ.get("HOMM3_IMAGE") != args.image:
        # paths are bound at import time: rerun under the global --image
        exe = shutil.which("homm3") or "homm3"
        argv = [a for a in sys.argv[1:]]
        cleaned, skip = [], False
        for a in argv:
            if skip:
                skip = False
                continue
            if a == "--image":
                skip = True
                continue
            if a.startswith("--image="):
                continue
            cleaned.append(a)
        os.execvp(exe, [exe, "--image", args.image, *cleaned])
    knobs = tuple(k.strip() for k in (args.knob or ",".join(DEFAULT_KNOBS)).split(","))
    bad = [k for k in knobs if k not in KNOBS]
    if bad:
        _common.die(f"unknown knob(s) {bad}; choose from {', '.join(KNOBS)}")
    if knobs == ("heap",):
        unit = args.target
        heap = knob_heap(unit, heap_pads(args.heap_range), args.jobs, args.watch or [])
        report = dict(symbol=f"unit {unit}", unit=unit, rva=0, heap=heap)
        _emit(report, args, Path(STATES_ROOT / unit / "heap.json"))
        return 0
    from homm3.vc6 import inline_force
    oracle = Oracle(args.fn or args.target, args.target if args.fn else None,
                    args.jobs, args.with_ or [])
    report: dict = dict(selector=oracle.selector, unit=oracle.unit, symbol=oracle.symbol,
                        rva=oracle.rva, knobs=list(knobs), **({"with": args.with_}
                                                           if args.with_ else {}))
    # The overlay's C2.DLL is one file per worktree: a second shim user (another
    # states run, color-trace, predict-inline --trace) swaps it under this one.
    with _overlay_lock(), inline_force.forcing_shim():
        base = oracle.baseline()
        report["plain_score"] = oracle.plain_score
        report["replay_is_build"] = oracle.replay_is_build
        report["base_score"] = base.score
        if "handles" in knobs:
            report["handles"] = knob_handles(oracle, args.offsets, args.positions)
        if "phase" in knobs:
            report["phase"] = knob_phase(oracle)
        if "inline" in knobs:
            report["inline"] = knob_inline(oracle, args.cb_range)
        if "rotate" in knobs:
            report["rotate"] = knob_rotate(oracle, args.rotate_range)
        if "color" in knobs or "priority" in knobs:
            report["color"] = knob_color(oracle)
        if "priority" in knobs:
            report["priority"] = knob_priority(oracle, report["color"], args.prio_sweep)
        if "bins" in knobs:
            report["bins"] = knob_bins(oracle)
        if "addr" in knobs:
            report["addr"] = knob_addr(oracle)
        if "linkage" in knobs:
            report["linkage"] = knob_linkage(oracle)
    if "heap" in knobs:
        report["heap"] = knob_heap(oracle.unit, heap_pads(args.heap_range), args.jobs,
                                   args.watch or [])
    report["replays"] = oracle.replays
    report["assemblies"] = {sha: score for sha, score in oracle.cache.items()}
    _emit(report, args, oracle.workdir / "states.json")
    return 0


def _emit(report: dict, args, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, indent=1, default=str) + "\n")
    if getattr(args, "json", False):
        print(json.dumps(report, indent=1, default=str))
    else:
        print(format_report(report), end="")
        print(f"[saved] {path}")
