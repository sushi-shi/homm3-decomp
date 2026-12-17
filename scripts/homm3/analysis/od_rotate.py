"""homm3.analysis.od_rotate - the scratch-rotation probe for VC5 bodies.

The Victor members compile with VC5 (C2 is `c2.exe` 11.00) and their byte
targets are the archive's `OD_ADDRESS` bodies, so `homm3 vc6 states` (the
patched VC6 C2.DLL, retail selectors) does not reach them. This is the one
state knob ported to VC5: the EAX/ECX/EDX scratch cursor of C2's local
register selector (docs/vc6/regalloc.md 3a; VC6 `0x33273`, VC5 `0x435c37`).

    homm3 --image h3ccmped odbuild rotate UNIT --pass P [--requests LO:HI]
                                               [--steps 1,2]
    homm3 --image h3ccmped odbuild rotate UNIT --find-passes LO:HI

A private copy of the VC5 tree gets a patched `c2.exe` (the rest are
symlinks): two hooks count C2's allocation passes (the cursor reset at
`0x42a90e`, once per function) and the rotating requests of each pass (the
cursor load at `0x435c90`), and at pass P, request N the cursor is moved
`steps` places on (wrapping as C2 does at `0x435e34`). The unit is compiled
exactly as the build's ninja edge does (retail source spelling and clock)
and every `OD_ADDRESS` claim of the unit is scored with `odbuild claims`'
masked compare. A probe at pass 0 must reproduce the build's object
(inertness). `--find-passes` maps pass numbers to the functions a few
early requests change. Probes run one at a time: the retail-path staging
of `cc_wrap` names one toolchain tree in the shared Wine prefix.

Nothing produced here is a matching artifact: a state names what C2 needs;
the source change that reaches it has to be natural.
"""
from __future__ import annotations

import argparse
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from homm3.core import common

ROOT = common.HOMM3_DIR

TEXT_RVA, TEXT_RAW, IMAGE_BASE = 0x1000, 0x600, 0x400000
RESET = 0x42A90E        # mov dword [cursor], table  (10 bytes), per function
RESET_NEXT = 0x42A918
LOAD = 0x435C90         # mov esi, [cursor]           (6 bytes), rotating path
LOAD_NEXT = 0x435C96
CURSOR, TABLE = 0x491120, 0x491100
CAVE = 0x48CF00         # .text slack behind the last function (raw-padded)
PASS_COUNT, REQUEST_COUNT, PASS_WANT, REQUEST_WANT, STEPS = (CAVE + 0xE0 + 4 * k
                                                              for k in range(5))
PRISTINE = {
    RESET: bytes.fromhex("c705") + struct.pack("<II", CURSOR, TABLE),
    LOAD: bytes.fromhex("8b35") + struct.pack("<I", CURSOR),
}


def _offset(va: int) -> int:
    return va - IMAGE_BASE - TEXT_RVA + TEXT_RAW


def _u32(value: int) -> bytes:
    return struct.pack("<I", value)


def _jump(source: int, target: int) -> bytes:
    """`jmp rel32` at `source`."""
    return b"\xe9" + struct.pack("<i", target - (source + 5))


def _cave_reset(at: int) -> bytes:
    code = (b"\xff\x05" + _u32(PASS_COUNT)                       # inc [passes]
            + b"\xc7\x05" + _u32(REQUEST_COUNT) + _u32(0)         # [requests] = 0
            + PRISTINE[RESET])                                    # the moved store
    return code + _jump(at + len(code), RESET_NEXT)


def _cave_load(at: int) -> bytes:
    code = bytearray(PRISTINE[LOAD])                              # mov esi,[cursor]
    code += b"\xff\x05" + _u32(REQUEST_COUNT)                     # inc [requests]
    code += b"\xa1" + _u32(PASS_COUNT) + b"\x3b\x05" + _u32(PASS_WANT)
    skip_pass = len(code); code += b"\x75\x00"                    # jne back
    code += b"\xa1" + _u32(REQUEST_COUNT) + b"\x3b\x05" + _u32(REQUEST_WANT)
    skip_request = len(code); code += b"\x75\x00"                 # jne back
    code += b"\x8b\x0d" + _u32(STEPS)                             # mov ecx,[steps]
    step = len(code)
    code += b"\x8b\x46\x04\x83\xc6\x04\x85\xc0"                   # eax=[esi+4]; esi+=4
    at_end = len(code); code += b"\x74\x00"                       # je wrap
    code += b"\x83\xf8\x04"                                       # cmp eax,4
    in_table = len(code); code += b"\x72\x00"                     # jb next
    wrap = len(code); code += b"\xbe" + _u32(TABLE)               # esi = table
    following = len(code); code += b"\x49"                        # dec ecx
    again = len(code); code += b"\x75\x00"                        # jnz step
    back = len(code); code += _jump(at + back, LOAD_NEXT)
    for site, target in ((skip_pass, back), (skip_request, back), (at_end, wrap),
                         (in_table, following), (again, step)):
        code[site + 1] = (target - (site + 2)) & 0xFF
    return bytes(code)


def patch_c2(data: bytes, pass_index: int, request: int, steps: int = 1) -> bytes:
    """VC5 `c2.exe` with the rotation probe at (pass, request); pass 0 is inert."""
    image = bytearray(data)
    for va, expected in PRISTINE.items():
        if image[_offset(va):_offset(va) + len(expected)] != expected:
            raise ValueError(f"not the VC5 c2.exe this probe knows (0x{va:x})")
    pe = struct.unpack_from("<I", image, 0x3C)[0]
    header = pe + 24 + struct.unpack_from("<H", image, pe + 20)[0]
    if image[header:header + 5] != b".text":
        raise ValueError("c2.exe's first section is not .text")
    if any(image[_offset(CAVE):_offset(CAVE + 0x100)]):
        raise ValueError("c2.exe's .text slack is not empty")
    struct.pack_into("<I", image, header + 8, CAVE + 0x100 - IMAGE_BASE - TEXT_RVA)  # vsize
    struct.pack_into("<I", image, header + 36, 0xE0000020)       # code, read, write
    reset = _cave_reset(CAVE)
    load_at = CAVE + len(reset)
    load = _cave_load(load_at)
    if load_at + len(load) > PASS_COUNT:
        raise AssertionError("the probe code overruns its counters")
    image[_offset(CAVE):_offset(CAVE) + len(reset)] = reset
    image[_offset(load_at):_offset(load_at) + len(load)] = load
    struct.pack_into("<5I", image, _offset(PASS_COUNT), 0, 0, pass_index, request, steps)
    image[_offset(RESET):_offset(RESET) + 10] = _jump(RESET, CAVE) + b"\x90" * 5
    image[_offset(LOAD):_offset(LOAD) + 6] = _jump(LOAD, load_at) + b"\x90"
    return bytes(image)


def toolchain(dest: Path, source: Path, patch) -> Path:
    """A private VC5 tree at `dest` whose c2.exe is `patch(c2.exe's bytes)`."""
    if dest.exists():
        shutil.rmtree(dest)
    (dest / "bin").mkdir(parents=True)
    for entry in source.iterdir():
        if entry.name != "bin":
            (dest / entry.name).symlink_to(entry)
    c2 = None
    for entry in (source / "bin").iterdir():
        if entry.name.lower() == "c2.exe":
            c2 = entry
        else:
            (dest / "bin" / entry.name).symlink_to(entry)
    if c2 is None:
        raise FileNotFoundError(f"no c2.exe in {source / 'bin'}")
    (dest / "bin" / c2.name).write_bytes(patch(c2.read_bytes()))
    return dest


class Probe:
    """One unit: its compile command, the archive reader and its claims."""

    def __init__(self, unit: str):
        from homm3.analysis import od_claims
        from homm3.core import cc_wrap, retail_source
        from homm3.vc6 import _unit
        self.unit = unit
        self.source = _unit.source_for_unit(unit)
        if self.source is None:
            common.die(f"unknown unit {unit!r}")
        self.flags = _unit.flags_for_unit(unit) or []
        manifest = _unit._manifest()
        compiler = next((u.get("compiler") for u in manifest["unit"] if u.get("unit") == unit), None)
        if compiler != "msvc5.0":
            common.die(f"{unit} compiles with {compiler!r}, not msvc5.0; use `homm3 vc6 states`")
        self.vc5 = cc_wrap.compiler_dir("msvc5.0", ROOT)
        self.presented = retail_source.presentations(ROOT, manifest["unit"])[unit]
        self.claims = od_claims.claims_in(self.source.read_text(errors="replace"), unit)
        self.read = od_claims.reader()
        self.work = Path(tempfile.mkdtemp(prefix=f"od-rotate-{unit}-",
                                          dir=ROOT / "build"))

    def compile(self, msvc: Path, out: Path, extra: dict[str, str] | None = None) -> None:
        """Compile the unit with the VC5 tree `msvc`; `extra` adds to the
        compiler's environment."""
        env = os.environ.copy()
        env.update(extra or {})
        env.pop("MSVC_DIR", None)
        env["HOMM3_MSVC5_DIR"] = str(msvc)
        env["PYTHONPATH"] = str(ROOT / "scripts") + os.pathsep + env.get("PYTHONPATH", "")
        command = [sys.executable, "-m", "homm3.core.cc_wrap", "--out", str(out),
                   "--src", str(self.source), "--retail-source", self.presented.source,
                   "--compiled", str(self.presented.compiled), "--", *self.flags]
        done = subprocess.run(command, env=env, capture_output=True, text=True)
        if done.returncode or not out.is_file():
            raise RuntimeError(f"compile failed:\n{done.stdout[-2000:]}{done.stderr[-2000:]}")

    def scores(self, obj: Path) -> dict[str, float | None]:
        return self.scores_of(obj.read_bytes())

    def scores_of(self, data: bytes) -> dict[str, float | None]:
        from homm3.analysis import od_claims
        table = od_claims.functions(data)
        out = {}
        for claim in self.claims:
            r = od_claims.compare(claim, table, self.read)
            out[claim.name] = (None if not r.found else 100.0 if r.exact
                               else round(100.0 * r.same / max(r.compared, 1), 2))
        return out

    def run(self, pass_index: int, request: int, steps: int) -> tuple[bytes, dict]:
        slot = self.work / f"p{pass_index}-r{request}-s{steps}"
        msvc = toolchain(slot / "msvc", self.vc5,
                         lambda data: patch_c2(data, pass_index, request, steps))
        obj = slot / f"{self.unit}.obj"
        self.compile(msvc, obj)
        data = obj.read_bytes()
        result = self.scores(obj)
        shutil.rmtree(slot, ignore_errors=True)
        return data, result


def _span(text: str) -> range:
    lo, hi = (int(x, 0) for x in text.split(":"))
    return range(lo, hi)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(prog="homm3 odbuild rotate", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("unit")
    ap.add_argument("--pass", dest="pass_index", type=int, help="C2 allocation pass (function)")
    ap.add_argument("--requests", default="1:120", help="rotating requests LO:HI (default 1:120)")
    ap.add_argument("--steps", default="1,2", help="cursor moves to probe (default 1,2)")
    ap.add_argument("--find-passes", metavar="LO:HI",
                    help="map passes to the claims their first requests change")
    args = ap.parse_args(argv)
    probe = Probe(args.unit)
    try:
        _baseline, base = probe.run(0, 0, 1)
        built = ROOT / f"build/{os.environ.get('HOMM3_IMAGE', 'h3ccmped')}/objdiff/base/{args.unit}.obj"
        if built.is_file() and probe.scores(built) != base:
            common.die("the inert probe (pass 0) does not reproduce the build's scores")
        print(f"[rotate] {args.unit}: inert probe agrees; "
              + ", ".join(f"{k} {v}" for k, v in base.items() if v != 100.0))
        if args.find_passes:
            jobs = [(p, r, 1) for p in _span(args.find_passes) for r in (1, 2, 4, 8)]
        elif args.pass_index:
            steps = [int(s) for s in args.steps.split(",")]
            jobs = [(args.pass_index, r, s) for s in steps for r in _span(args.requests)]
        else:
            ap.error("give --pass P or --find-passes LO:HI")
        best: dict[str, tuple[float, tuple]] = {}
        seen: dict[int, set[str]] = {}
        for job in jobs:
            _data, result = probe.run(*job)
            for name, value in result.items():
                if value == base[name]:
                    continue
                seen.setdefault(job[0], set()).add(name)
                if value is not None and value > best.get(name, (base[name] or 0, None))[0]:
                    best[name] = (value, job)
        if args.find_passes:
            for p in sorted(seen):
                print(f"  pass {p}: {', '.join(sorted(seen[p]))}")
        for name, (value, (p, r, s)) in sorted(best.items()):
            print(f"  {name}: {base[name]} -> {value} at pass {p}, request {r}, "
                  f"{s} step{'s' if s > 1 else ''}")
        if not best:
            print("  no rotation improves a claim")
        return 0
    finally:
        shutil.rmtree(probe.work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
