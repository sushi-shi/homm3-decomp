#!/usr/bin/env python3
"""homm3.vc6.shim.build - build the C2-slot shim overlay + inertness gate.

The shim (passthru.c) is a drop-in C2.DLL that logs the argv the CL driver
hands to the back end and forwards, unchanged, to the real C2.DLL.  This
module makes that mechanism usable and PROVES it inert:

  build     create build/vc6/toolchain-shim/msvc - a copy-overlay of the
            pinned toolchain whose bin/ holds the real back end renamed to
            C2_real.dll and the shim (compiled by the pinned VC6 itself)
            installed as C2.DLL.  Compiling with MSVC_DIR=<overlay>/msvc
            puts the shim in the loop; nothing pinned is modified in place.
  gate      the byte-identity gate: compile shim/sample_tu.cpp with the game
            profile through BOTH toolchains and require the .obj bytes to be
            identical outside the COFF TimeDateStamp (file bytes 4..7, the
            one measured nondeterminism - docs/vc6/shim.md).  Also compile
            once with /Bd through the overlay and require the shim-logged
            argv to equal the driver's own printed C2 command line token for
            token, then cross-check against the homm3.vc6.argv model.
  negative  the gate's negative control: install the deliberately non-inert
            shim variant (drops every "-Gy" token), require the gate to go
            RED, then restore the clean shim and require it green again.
  trace     capture one configured TU's front-end streams, replay them with
            inline-budget instrumentation and without, require exact object
            identity, then restore the normal shim.
  clean     remove the overlay and gate scratch.

rc: 0 = green, 1 = a gate answered NO, 2 = harness error (vc6 convention).
The canonical shim log is build/vc6/shim/argv.log (= homm3.vc6.argv.SHIM_LOG,
so `homm3 vc6 argv --verify` reads what the gate's last clean run captured).
Run inside `nix develop .#build` - the wine client must match the running
wineserver.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

from homm3.core import cc_wrap
from homm3.vc6 import _common, _toolchain

SHIM_DIR = Path(__file__).resolve().parent
OVERLAY = _common.REPO / "build/vc6/toolchain-shim"
OVERLAY_MSVC = OVERLAY / "msvc"
GATE_DIR = _common.REPO / "build/vc6/shim/gate"
ARGV_LOG = _common.REPO / "build/vc6/shim/argv.log"   # == homm3.vc6.argv.SHIM_LOG
SAMPLE = SHIM_DIR / "sample_tu.cpp"
GATE_FLAGS = ["/c", "/O2", "/Ob2", "/Oy-", "/Op", "/MT", "/Gr", "/GX"]
EXPECTED_EXPORTS = {"_InvokeCompilerPass@12", "_AbortCompilerPass@4"}
TS_BYTES = range(4, 8)  # COFF FileHeader.TimeDateStamp - the masked window


# ---------------------------------------------------------------------------
# environment / process plumbing
# ---------------------------------------------------------------------------

def _ensure_wine_env() -> None:
    """Mirror cc_wrap.main's wine anchoring for our own direct invocations."""
    if shutil.which("wine") is None:
        _common.die("wine not found - run inside `nix develop .#build`.")
    os.environ.setdefault("WINEDEBUG", "fixme-all,err-kerberos")
    cc_wrap.anchor_wine_prefix(root=_common.REPO, require=True)
    cc_wrap.ensure_wineserver()


def _wine(exe: Path, args: list[str], cwd: Path,
          extra_env: dict[str, str] | None = None) -> subprocess.CompletedProcess:
    env = os.environ.copy()
    env.update(extra_env or {})
    cwd.mkdir(parents=True, exist_ok=True)
    return subprocess.run(["wine", str(exe), *args], cwd=str(cwd), env=env,
                          stdin=subprocess.DEVNULL, capture_output=True,
                          encoding="latin1", errors="replace", timeout=300)


def _cc_wrap(out: Path, src: Path, flags: list[str],
             extra_env: dict[str, str] | None = None,
             presentation: list[str] | None = None) -> subprocess.CompletedProcess:
    """One compile through the canonical wrapper (what ninja itself runs).
    `presentation` is the wrapper's --retail-source/--compiled/--beside
    arguments (retail_presentation), when the compile must name its
    anonymous namespaces as the build's object does."""
    env = os.environ.copy()
    env.pop("MSVC_DIR", None)               # default = the real toolchain
    env.update(extra_env or {})
    scripts = str(_common.REPO / "scripts")
    env["PYTHONPATH"] = scripts + os.pathsep + env.get("PYTHONPATH", "")
    cmd = [sys.executable, "-m", "homm3.core.cc_wrap",
           "--out", str(out), "--src", str(src), *(presentation or []), "--", *flags]
    return subprocess.run(cmd, env=env, capture_output=True, text=True)


def _tail(proc: subprocess.CompletedProcess, n: int = 10) -> str:
    return "\n".join((proc.stdout + proc.stderr).strip().splitlines()[-n:])


# ---------------------------------------------------------------------------
# PE export reader (local: the shim DLL is ours, not a pinned binary)
# ---------------------------------------------------------------------------

def dll_exports(path: Path) -> set[str]:
    d = path.read_bytes()
    pe = struct.unpack_from("<I", d, 0x3c)[0]
    if d[pe:pe + 4] != b"PE\0\0":
        _common.die(f"{path}: no PE header")
    nsec = struct.unpack_from("<H", d, pe + 6)[0]
    optsize = struct.unpack_from("<H", d, pe + 20)[0]
    exp_rva, exp_size = struct.unpack_from("<II", d, pe + 24 + 96)
    secs = []
    off = pe + 24 + optsize
    for _ in range(nsec):
        vsize, va, rsize, raw = struct.unpack_from("<IIII", d, off + 8)
        secs.append((va, max(vsize, rsize), raw))
        off += 40

    def rva2off(rva: int) -> int:
        for va, size, raw in secs:
            if va <= rva < va + size:
                return raw + (rva - va)
        _common.die(f"{path}: rva {rva:#x} outside sections")

    if exp_rva == 0:
        return set()
    e = rva2off(exp_rva)
    nnames = struct.unpack_from("<I", d, e + 0x18)[0]
    names_off = rva2off(struct.unpack_from("<I", d, e + 0x20)[0])
    out = set()
    for i in range(nnames):
        no = rva2off(struct.unpack_from("<I", d, names_off + 4 * i)[0])
        out.add(d[no:d.index(b"\0", no)].decode("latin1"))
    return out


# ---------------------------------------------------------------------------
# overlay construction
# ---------------------------------------------------------------------------

def build_overlay(force: bool = False) -> None:
    """Copy-overlay of the pinned msvc tree: bin/ copied (DLLs must be real
    files so the driver's LoadLibraryA hits the shim), the rest symlinked."""
    _toolchain.resolve("C2.DLL")            # hash-gate BEFORE copying; also
    _toolchain.resolve("CL.EXE")            # refuses to run with MSVC_DIR
    _toolchain.resolve("LINK.EXE")          # already pointed at an overlay
    real_msvc = cc_wrap.msvc_dir()
    if force and OVERLAY_MSVC.exists():
        shutil.rmtree(OVERLAY_MSVC)
    bin_dir = OVERLAY_MSVC / "bin"
    if not bin_dir.is_dir():
        OVERLAY_MSVC.mkdir(parents=True, exist_ok=True)
        for entry in sorted(real_msvc.iterdir()):
            if entry.name.lower() == "bin":
                continue
            dst = OVERLAY_MSVC / entry.name
            if not (dst.exists() or dst.is_symlink()):
                dst.symlink_to(entry.resolve())
        bin_dir.mkdir()
        for f in sorted((real_msvc / "bin").iterdir()):
            if f.is_file():
                shutil.copy2(f, bin_dir / f.name)
        cc_wrap.find_ci(bin_dir, "c2.dll").rename(bin_dir / "C2_real.dll")
        print(f"[shim] overlay tree created at {OVERLAY_MSVC}")
    want_sha, want_size = _toolchain.PINNED["C2.DLL"]
    real_copy = bin_dir / "C2_real.dll"
    if (real_copy.stat().st_size != want_size
            or hashlib.sha256(real_copy.read_bytes()).hexdigest() != want_sha):
        _common.die(f"{real_copy}: not the pinned C2 pressing - "
                    "rebuild the overlay with `build --force`")


def compile_shim(negative: bool = False, *, inlineTrace: bool = False,
                 registerTrace: bool = False) -> set[str]:
    """Compile passthru.c with the pinned VC6 into <overlay>/bin/C2.DLL."""
    if sum((negative, inlineTrace, registerTrace)) > 1:
        raise ValueError("select one shim variant")
    real_cl = _toolchain.resolve("CL.EXE")
    real_link = _toolchain.resolve("LINK.EXE")
    real_msvc = cc_wrap.msvc_dir()
    work = OVERLAY / "shim-build"
    work.mkdir(parents=True, exist_ok=True)
    w = cc_wrap.winepath_w
    obj, dll = work / "passthru.obj", work / "C2.DLL"
    for p in (obj, dll):
        p.unlink(missing_ok=True)

    cc_args = ["/c", "/nologo", "/W3", "/O1"]
    if negative:
        cc_args.append("/DSHIM_NEGATIVE_CONTROL")
    if inlineTrace:
        cc_args.append("/DSHIM_INLINE_TRACE")
    if registerTrace:
        cc_args.append("/DSHIM_REGISTER_TRACE")
    cc_args += [f"/Fo{w(obj)}", w(SHIM_DIR / "passthru.c")]
    proc = _wine(real_cl, cc_args, work, {"INCLUDE": w(real_msvc / "include")})
    if not obj.is_file():
        _common.die(f"shim compile failed:\n{_tail(proc)}")

    k32 = cc_wrap.find_ci(real_msvc / "lib", "kernel32.lib")
    if k32 is None:
        _common.die(f"kernel32.lib not under {real_msvc}/lib")
    ld_args = ["/nologo", "/DLL", "/NOENTRY",
               f"/DEF:{w(SHIM_DIR / 'passthru.def')}",
               f"/OUT:{w(dll)}", w(obj), w(k32)]
    proc = _wine(real_link, ld_args, work)
    if not dll.is_file():
        _common.die(f"shim link failed:\n{_tail(proc)}")

    exports = dll_exports(dll)
    if exports != EXPECTED_EXPORTS:
        _common.die(f"shim exports {sorted(exports)} != "
                    f"expected {sorted(EXPECTED_EXPORTS)}")
    shutil.copy2(dll, OVERLAY_MSVC / "bin" / "C2.DLL")
    variant = ("NEGATIVE-CONTROL" if negative else "inline-trace" if inlineTrace
               else "register-trace" if registerTrace else "clean")
    print(f"[shim] {variant} shim installed as {OVERLAY_MSVC / 'bin' / 'C2.DLL'}"
          f" (exports: {', '.join(sorted(exports))})")
    return exports


C1XX_OVERLAY_MSVC = _common.REPO / "build/vc6/toolchain-c1xx/msvc"


def build_c1xx_overlay() -> Path:
    """A second copy-overlay whose C1XX.DLL is the diagnostic heap shim
    (c1xx_heap.c) forwarding to C1XX_real.dll; C2 stays the pinned one.
    Rebuilt when the shim source is newer than the installed DLL."""
    _toolchain.resolve("C1XX.DLL")          # hash-gate the pressing first
    real_msvc = cc_wrap.msvc_dir()
    bin_dir = C1XX_OVERLAY_MSVC / "bin"
    if not bin_dir.is_dir():
        C1XX_OVERLAY_MSVC.mkdir(parents=True, exist_ok=True)
        for entry in sorted(real_msvc.iterdir()):
            dst = C1XX_OVERLAY_MSVC / entry.name
            if entry.name.lower() != "bin" and not (dst.exists() or dst.is_symlink()):
                dst.symlink_to(entry.resolve())
        bin_dir.mkdir()
        for f in sorted((real_msvc / "bin").iterdir()):
            if f.is_file():
                shutil.copy2(f, bin_dir / f.name)
        cc_wrap.find_ci(bin_dir, "c1xx.dll").rename(bin_dir / "C1XX_real.dll")
    want_sha, want_size = _toolchain.PINNED["C1XX.DLL"]
    real_copy = bin_dir / "C1XX_real.dll"
    if (real_copy.stat().st_size != want_size
            or hashlib.sha256(real_copy.read_bytes()).hexdigest() != want_sha):
        _common.die(f"{real_copy}: not the pinned C1XX pressing; delete "
                    f"{C1XX_OVERLAY_MSVC} and rerun")
    shim, source = bin_dir / "C1XX.DLL", SHIM_DIR / "c1xx_heap.c"
    if shim.is_file() and shim.stat().st_mtime >= source.stat().st_mtime:
        return C1XX_OVERLAY_MSVC
    _ensure_wine_env()
    work = C1XX_OVERLAY_MSVC.parent / "shim-build"
    work.mkdir(parents=True, exist_ok=True)
    w = cc_wrap.winepath_w
    obj, dll = work / "c1xx_heap.obj", work / "C1XX.DLL"
    for p in (obj, dll):
        p.unlink(missing_ok=True)
    proc = _wine(_toolchain.resolve("CL.EXE"),
                 ["/c", "/nologo", "/W3", "/O1", f"/Fo{w(obj)}", w(source)], work,
                 {"INCLUDE": w(real_msvc / "include")})
    if not obj.is_file():
        _common.die(f"C1XX shim compile failed:\n{_tail(proc)}")
    k32 = cc_wrap.find_ci(real_msvc / "lib", "kernel32.lib")
    proc = _wine(_toolchain.resolve("LINK.EXE"),
                 ["/nologo", "/DLL", "/NOENTRY", "/BASE:0x20000000",
                  f"/DEF:{w(SHIM_DIR / 'c1xx_heap.def')}", f"/OUT:{w(dll)}", w(obj), w(k32)],
                 work)
    if not dll.is_file() or dll_exports(dll) != EXPECTED_EXPORTS:
        _common.die(f"C1XX shim link failed:\n{_tail(proc)}")
    shutil.copy2(dll, shim)
    return C1XX_OVERLAY_MSVC


#: The C1XX callers of the `$S<n>` name maker (c1xx_heap.c's counter hook),
#: as RVAs in the pinned C1XX.DLL: what each draw of the guard counter is.
COUNTER_CALLERS = {
    0x24B41: "static data member (or a static-bearing template instantiation)",
    0x535B2: "guard of a function-local static",
    0x53854: "namespace-scope object with a dynamic initializer (the third of its numbers)",
}


def counter_shift_env(shifts: dict[int, int]) -> dict[str, str]:
    """HOMM3_C1XX_SSHIFT for {draw index: delta}: the guard counter moves by
    delta just before that draw (c1xx_heap.c)."""
    return {"HOMM3_C1XX_SSHIFT": ",".join(f"{draw}:{delta:+d}" for draw, delta
                                          in sorted(shifts.items()))} if shifts else {}


def read_counter_log(path: Path) -> list[tuple[int, int, int, str]]:
    """HOMM3_C1XX_SLOG's lines as (draw, number, caller RVA, what the caller
    is). Numbers a draw skips were taken by the second maker (0x1045317e,
    the other numbers of a dynamic initializer)."""
    rows = []
    for line in Path(path).read_text().splitlines():
        if line.strip():
            draw, number, caller = (int(x, 16) for x in line.split())
            rows.append((draw, number, caller, COUNTER_CALLERS.get(caller, "?")))
    return rows


def ensure_overlay() -> None:
    if not (OVERLAY_MSVC / "bin" / "C2_real.dll").is_file():
        build_overlay()
        compile_shim(negative=False)
    else:
        build_overlay()   # re-gates the pinned hashes even when present
        if not (OVERLAY_MSVC / "bin" / "C2.DLL").is_file():
            compile_shim(negative=False)


# ---------------------------------------------------------------------------
# the gate
# ---------------------------------------------------------------------------

def _masked_diff(a: bytes, b: bytes) -> list[int]:
    """Byte positions that differ outside the COFF TimeDateStamp window."""
    n = min(len(a), len(b))
    diffs = [i for i in range(n) if a[i] != b[i] and i not in TS_BYTES]
    diffs += list(range(n, max(len(a), len(b))))
    return diffs


def _last_c2_line(text: str) -> list[str] | None:
    """Last non-comment line mentioning c2.dll, tokenized (log or /Bd)."""
    hit = None
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("#"):
            continue
        if "c2.dll" in line.lower():
            hit = line.strip("`'")
    return hit.split() if hit else None


def _identity_check(tag: str, overlay_env: dict[str, str]) -> tuple[bool, str]:
    """Compile SAMPLE via real and overlay toolchains; compare masked bytes."""
    out_dir = GATE_DIR / tag
    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True)
    ref, shim = out_dir / "ref.obj", out_dir / "shim.obj"
    p1 = _cc_wrap(ref, SAMPLE, GATE_FLAGS)
    if not ref.is_file():
        _common.die(f"reference compile failed:\n{_tail(p1)}")
    p2 = _cc_wrap(shim, SAMPLE, GATE_FLAGS, overlay_env)
    if not shim.is_file():
        _common.die(f"overlay compile failed:\n{_tail(p2)}")
    a, b = ref.read_bytes(), shim.read_bytes()
    diffs = _masked_diff(a, b)
    if not diffs:
        return True, (f"byte-identical outside TimeDateStamp "
                      f"({len(a)} bytes, ref={ref}, shim={shim})")
    head = ", ".join(f"0x{i:x}" for i in diffs[:10])
    return False, (f"{len(diffs)} byte(s) differ (sizes {len(a)}/{len(b)}), "
                   f"first at: {head}  [ref={ref} shim={shim}]")


def _bd_check() -> tuple[bool, str, list[str] | None]:
    """/Bd oracle: one overlay compile; driver-printed C2 line must equal the
    shim-logged argv token for token (same process, same temp names)."""
    bd_dir = GATE_DIR / "bd"
    if bd_dir.exists():
        shutil.rmtree(bd_dir)
    bd_dir.mkdir(parents=True)
    bd_log = bd_dir / "bd-argv.log"
    w = cc_wrap.winepath_w
    cl = cc_wrap.find_ci(OVERLAY_MSVC / "bin", "cl.exe")
    args = [*GATE_FLAGS, "/Bd", f"/Fo{w(bd_dir / 'sample_bd.obj')}", w(SAMPLE)]
    proc = _wine(cl, args, bd_dir,
                 {"INCLUDE": w(OVERLAY_MSVC / "include"),
                  "HOMM3_VC6_SHIM_LOG": w(bd_log)})
    if not (bd_dir / "sample_bd.obj").is_file():
        _common.die(f"/Bd overlay compile failed:\n{_tail(proc)}")
    printed = _last_c2_line(proc.stdout)
    if printed is None:
        _common.die(f"/Bd printed no c2 command line:\n{_tail(proc)}")
    if not bd_log.is_file():
        return False, "shim wrote no log - is the shim actually loaded?", None
    logged = _last_c2_line(bd_log.read_text(errors="replace"))
    if logged is None:
        return False, f"no argv line in {bd_log}", None
    if logged == printed:
        return True, f"{len(logged)} tokens equal to the driver's /Bd line", logged
    delta = next((i for i, (x, y) in enumerate(zip(logged, printed)) if x != y),
                 min(len(logged), len(printed)))
    return False, (f"token {delta} differs: logged={logged[delta:delta+1]} "
                   f"printed={printed[delta:delta+1]}"), logged


def _model_check(canonical_flags: list[str]) -> tuple[bool, str]:
    """Compare the canonical run's logged argv with the homm3.vc6.argv model
    (same flags cc_wrap sent, -il value normalized to the model's <tmp>)."""
    from homm3.vc6 import argv as argv_mod
    logged = _last_c2_line(ARGV_LOG.read_text(errors="replace"))
    if logged is None:
        return False, f"no argv line in {ARGV_LOG}"
    model = argv_mod.expand(canonical_flags)

    def norm(tokens: list[str]) -> list[str]:
        out, skip = [], False
        for t in tokens:
            out.append("<tmp>" if skip else t)
            skip = (t == "-il")
        return out

    actual, predicted = norm(logged[1:]), norm(model["c2"])
    if actual == predicted:
        return True, f"{len(actual)} tokens agree with homm3.vc6.argv"
    delta = next((i for i, (x, y) in enumerate(zip(actual, predicted))
                  if x != y), min(len(actual), len(predicted)))
    return False, (f"token {delta}: logged={actual[delta:delta+1]} "
                   f"model={predicted[delta:delta+1]} "
                   f"(logged n={len(actual)}, model n={len(predicted)})")


def run_gate(rebuild: bool = False) -> int:
    _ensure_wine_env()
    if rebuild:
        build_overlay(force=True)
        compile_shim(negative=False)
    else:
        ensure_overlay()
    rc = 0

    # 1. argv capture vs the /Bd oracle (throwaway log, separate obj)
    ok, detail, _ = _bd_check()
    print(f"[shim] gate /Bd-argv    {'PASS' if ok else 'FAIL'}  {detail}")
    rc = rc or (0 if ok else 1)

    # 2. byte identity, canonical log LAST so argv --verify sees a plain run
    ARGV_LOG.parent.mkdir(parents=True, exist_ok=True)
    ARGV_LOG.write_text("")
    w = cc_wrap.winepath_w
    overlay_env = {"MSVC_DIR": str(OVERLAY_MSVC),
                   "HOMM3_VC6_SHIM_LOG": w(ARGV_LOG)}
    ok, detail = _identity_check("identity", overlay_env)
    print(f"[shim] gate identity    {'PASS' if ok else 'FAIL'}  {detail}")
    rc = rc or (0 if ok else 1)
    if not ARGV_LOG.read_text(errors="replace").strip():
        print(f"[shim] gate shim-log    FAIL  {ARGV_LOG} empty - shim not in loop")
        rc = rc or 1
        return rc

    # 3. model agreement on exactly what cc_wrap sent for the shim compile
    shim_obj = GATE_DIR / "identity" / "shim.obj"
    canonical = [*GATE_FLAGS, f"/Fo{w(shim_obj)}", w(SAMPLE)]
    ok, detail = _model_check(canonical)
    print(f"[shim] gate argv-model  {'PASS' if ok else 'FAIL'}  {detail}")
    rc = rc or (0 if ok else 1)

    print(f"[shim] gate {'GREEN' if rc == 0 else 'RED'}")
    return rc


def run_negative() -> int:
    """Negative control: the gate MUST reject a shim that mutates the argv."""
    _ensure_wine_env()
    ensure_overlay()
    rc = 0
    compile_shim(negative=True)
    try:
        overlay_env = {"MSVC_DIR": str(OVERLAY_MSVC)}   # scratch run, no log
        identical, detail = _identity_check("negative", overlay_env)
        if identical:
            print("[shim] negative control FAIL  mutated shim went undetected "
                  f"({detail})")
            rc = 1
        else:
            print(f"[shim] negative control PASS  gate went red as required "
                  f"({detail})")
    finally:
        compile_shim(negative=False)
    identical, detail = _identity_check("restore", {"MSVC_DIR": str(OVERLAY_MSVC)})
    print(f"[shim] restore identity {'PASS' if identical else 'FAIL'}  {detail}")
    return rc or (0 if identical else 1)


def without_precompiled_header(flags: list[str]) -> list[str]:
    """The flags without a precompiled header (/YX, /Yc, /Yu, /Yd, /Fp).

    The /d1il capture keeps only the source's own front-end streams; a
    precompiled header leaves part of the function bodies in the .pch
    stream, which the redirected back end cannot read (C1001 at the first
    line behind the includes). A precompiled header changes where the back
    end emits bodies, not their bytes, and every trace is gated on the
    traced function's bytes against the build object, so compiling the
    capture without one is safe; a function it would change is refused by
    that gate, not traced wrongly."""
    return [f for f in flags
            if not f.upper().startswith(("/YX", "/YC", "/YU", "/YD", "/FP",
                                         "-YX", "-YC", "-YU", "-YD", "-FP"))]


def retail_presentation(unit: str) -> list[str]:
    """The cc_wrap arguments the build's ninja edge gives `unit`: retail's
    source spelling, its frozen second and the headers staged beside it
    (homm3.core.retail_source, homm3.build.configure). The front end draws
    the anonymous-namespace number from that spelling and second, so a
    capture compiled from the checkout path names `?A0x...` functions
    differently from the build's object and the retail target."""
    from homm3.core import retail_source
    from homm3.vc6 import _unit
    presented = retail_source.presentations(
        _common.REPO, _unit._manifest()["unit"])[unit]
    args = ["--retail-source", presented.source, "--compiled", str(presented.compiled)]
    for name, header in retail_source.headers_beside(_common.REPO, presented.source):
        args += ["--beside", f"{name}={header}"]
    return args


def _traceCapture(source: Path, flags: list[str], output: Path,
                  presentation: list[str] | None = None) -> dict[str, bytes]:
    """Freeze one front-end result.

    VC6 salts anonymous-namespace names on each front-end invocation. Even
    identical section bytes can then have different symbol/relocation table
    order. Replaying one unmodified IL capture keeps the full-object identity
    gate strict; no symbol names, indices, or section contents are masked.
    With `presentation` (retail_presentation) the front end sees the build's
    spelling and second, so its names are the build object's.
    """
    from homm3.vc6 import _il, il

    capture = output / "capture"
    if capture.exists():
        shutil.rmtree(capture)
    capture.mkdir()
    prefix = cc_wrap.winepath_w(capture / "il")
    process = _cc_wrap(capture / "unused.obj", source,
                       [*without_precompiled_header(flags), f"/d1il{prefix}"],
                       presentation=presentation)
    # C2's missing seed input is expected: /d1il redirects only pass one.
    errors = il._real_errors(process)
    streams = {suffix: (capture / f"il{suffix}").read_bytes()
               for suffix in _il.STREAM_ORDER
               if (capture / f"il{suffix}").is_file()}
    missing = {"in", "gl", "sy", "ex"} - streams.keys()
    if errors or missing:
        _common.die(f"trace front-end capture failed (missing {sorted(missing)}):\n"
                    f"{_tail(process)}")
    return streams


def _traceReplay(out: Path, source: Path, flags: list[str],
                 streams: dict[str, bytes], extra_env: dict[str, str] | None = None
                 ) -> subprocess.CompletedProcess:
    """Give each C2 run fresh copies of the same captured IL streams."""
    feed = out.parent / "feed"
    if feed.exists():
        shutil.rmtree(feed)
    feed.mkdir()
    for suffix, data in streams.items():
        (feed / f"il{suffix}").write_bytes(data)
    prefix = cc_wrap.winepath_w(feed / "il")
    return _cc_wrap(out, source, [*without_precompiled_header(flags), f"/d2il{prefix}"],
                    extra_env)


def _formatInlineTrace(rows: list[str]) -> str:
    """Label the passive observations with the compiler's own symbol names."""
    from homm3.core import undname

    symbols = {}
    for row in rows:
        if row.startswith("sym "):
            _, address, name = row.split(" ", 2)
            symbols[address] = name
    demangled = undname.demangle(symbols.values())

    def label(address: str) -> str:
        name = symbols.get(address)
        if name is None:
            return f"<unresolved symbol {address}>"
        return demangled.get(name, name)

    lines = ["Verified passive observations; budget comparisons are not final inline decisions."]
    number = 0
    for row in rows:
        if row.startswith("main "):
            _, address, estimate = row.split()
            lines.extend(["", f"Function: {label(address)} ({estimate})"])
        elif row.startswith("candidate "):
            fields = dict(word.split("=", 1) for word in row.split()[1:])
            allowed = (int(fields["body_flags"], 16) & 0x18000
                       or not (int(fields["callee_flags"], 16) & 0x300))
            if not allowed:
                lines.append(f"Caller-state gate rejects {label(fields['callee'])} "
                             "before budget testing.")
        elif row.startswith("site "):
            fields = dict(word.split("=", 1) for word in row.split()[1:])
            number += 1
            lines.extend([
                f"#{number} depth={fields['depth']}  {label(fields['callee'])}",
                f"  owner: {label(fields['owner'])}",
                f"  size={fields['cb']} budget={fields['budget']} "
                f"sites remaining={fields['remain']} running size={fields['running']}",
            ])
    return "\n".join(lines) + "\n"


def runInlineTrace(unit: str, function: str) -> int:
    """Observe a real TU's C2 budget comparisons, fenced by byte equality.

    The caller's exact manifest profile and source are captured once; both
    back ends consume identical IL. A trace is usable only when its object
    equals the uninstrumented replay's object
    outside the four-byte timestamp. Later vetoes can still reject a candidate
    that passes this comparison; the emitted code owns the final verdict.
    """
    return _runPassiveTrace(unit, function, registers=False)


def runRegisterTrace(unit: str, function: str) -> int:
    """Observe two temporary-binding stores; no claim of complete allocation."""
    return _runPassiveTrace(unit, function, registers=True)


def _runPassiveTrace(unit: str, function: str, *, registers: bool) -> int:
    from homm3.vc6 import _unit

    source = _unit.source_for_unit(unit)
    flags = _unit.flags_for_unit(unit)
    if source is None or flags is None:
        _common.die(f"unknown unit/profile {unit!r}")
    if not function or len(function.encode("utf-8")) >= 256:
        _common.die("--fn needs a nonempty function-name substring under 256 bytes")
    _ensure_wine_env()
    ensure_overlay()
    kind = "register" if registers else "inline"
    stem = "bindings" if registers else "comparisons"
    event = "register " if registers else "main "
    environment_key = "HOMM3_VC6_REGISTER_TRACE" if registers else "HOMM3_VC6_INLINE_TRACE"
    limitation = ("Observations cover two temporary-binding stores, not the full allocator.\n"
                  if registers else "Observations are budget comparisons, not final inline decisions.\n")
    output = GATE_DIR / f"{kind}-trace" / unit
    output.mkdir(parents=True, exist_ok=True)
    reference = output / "reference.obj"
    instrumented = output / "instrumented.obj"
    compiled = output / "compiled.obj"
    observations = output / f"{stem}.log"
    named = output / f"{stem}.txt"
    verdict = output / "verdict.txt"
    observations.write_text("")
    named.unlink(missing_ok=True)
    verdict.write_text("UNVERIFIED: compilation/identity checks pending\n")
    streams = _traceCapture(source, flags, output)
    # /Z7 records the object path: use the SAME output for both replays.
    # Save each result after compilation; never broaden the byte mask.
    compiled.unlink(missing_ok=True)
    process = _traceReplay(compiled, source, flags, streams)
    if process.returncode or not compiled.is_file():
        _common.die(f"reference compile failed:\n{_tail(process)}")
    reference.write_bytes(compiled.read_bytes())
    try:
        if registers:
            compile_shim(registerTrace=True)
        else:
            compile_shim(inlineTrace=True)
        compiled.unlink(missing_ok=True)
        process = _traceReplay(compiled, source, flags, streams, {
            "MSVC_DIR": str(OVERLAY_MSVC),
            "HOMM3_VC6_SHIM_LOG": cc_wrap.winepath_w(observations),
            environment_key: function,
        })
        if process.returncode or not compiled.is_file():
            _common.die(f"instrumented compile failed:\n{_tail(process)}")
        instrumented.write_bytes(compiled.read_bytes())
        original = reference.read_bytes()
        observed = instrumented.read_bytes()
        differences = _masked_diff(original, observed)
        if differences:
            verdict.write_text(
                f"FAIL: {len(differences)} object differences outside timestamp; "
                f"first offsets {differences[:10]}\n")
            print(f"[shim] {kind} trace INVALID: {verdict}")
            return 1
        rows = observations.read_text().splitlines()
        if not any(row.startswith(event) for row in rows):
            verdict.write_text("FAIL: no matching function was observed\n")
            _common.die(f"no matching function {function!r} reached the {kind} observation sites")
        message = (
            f"PASS: {len(original)} object bytes equal outside TimeDateStamp; "
            f"profile: {' '.join(flags)}\n"
            "Both back ends consumed the same captured front-end streams.\n"
            + limitation)
        if registers:
            from homm3.vc6.register_trace import format_observations
            named.write_text(format_observations(rows))
        else:
            named.write_text(_formatInlineTrace(rows))
        verdict.write_text(message)
        print(f"[shim] {message.strip()}")
        print(f"[shim] named {stem}: {named}")
        print(f"[shim] {stem}: {observations}")
        return 0
    finally:
        compile_shim(negative=False)


def run_clean() -> int:
    for p in (OVERLAY, _common.REPO / "build/vc6/shim"):
        if p.exists():
            shutil.rmtree(p)
            print(f"[shim] removed {p}")
    return 0


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def main(argv: list[str] | None = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    ap = argparse.ArgumentParser(
        prog="python3 -m homm3.vc6.shim.build", description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build", help="create/refresh the shim overlay")
    b.add_argument("--force", action="store_true",
                   help="recreate the overlay tree from scratch")
    g = sub.add_parser("gate", help="byte-identity + argv gates")
    g.add_argument("--rebuild", action="store_true",
                   help="force-rebuild the overlay first")
    sub.add_parser("negative", help="negative control (must go red, then restore)")
    trace = sub.add_parser("trace", help="observe inline budgets with an object-identity gate")
    trace.add_argument("unit", help="unit in config/units.toml")
    trace.add_argument("--fn", required=True, help="function-name substring")
    sub.add_parser("clean", help="remove overlay and gate scratch")
    args = ap.parse_args(argv)

    if args.cmd == "build":
        _ensure_wine_env()
        build_overlay(force=args.force)
        compile_shim(negative=False)
        rc = 0
    elif args.cmd == "gate":
        rc = run_gate(rebuild=args.rebuild)
    elif args.cmd == "negative":
        rc = run_negative()
    elif args.cmd == "trace":
        rc = runInlineTrace(args.unit, args.fn)
    else:
        rc = run_clean()
    import shlex
    _common.log_invocation(rc, shlex.join(
        ["python3", "-m", "homm3.vc6.shim.build", *argv]))
    return rc


if __name__ == "__main__":
    sys.exit(main())
