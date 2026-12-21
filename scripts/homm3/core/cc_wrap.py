#!/usr/bin/env python3
"""homm3.core.cc_wrap - the `wine cl` compiler wrapper.

Shared toolchain engine: ninja's `cl` rule invokes it as a module
(homm3.build.configure emits the rule), `homm3 init` smoke-tests through it,
and homm3.build.link imports its helpers (msvc_dir, winepath_w, ...).

ninja drives the base/recompile side natively on Linux; the compiler is VC6 SP3
CL.EXE under Wine. This wrapper translates paths, sets the pinned MSVC include
root, runs `wine cl <flags> /Fo<obj.w> <src.w>`, and exits
non-zero if the .obj wasn't produced (wine noise can mask cl's real exit).

The Wine prefix stays STATELESS: INCLUDE is passed per invocation and cl.exe is
invoked by absolute path, so no registry PATH/INCLUDE/LIB setup exists to go
stale (a deliberate divergence from the Gruntz template's init-time registry
writes; homm3.build.link passes libraries per invocation the same way).

A unit that retail's image proves a compile path and second for
(config/retail/[<image>/]source-paths.tsv, homm3.core.retail_source) is
compiled as retail compiled it: `--retail-source` is the path CL is given
instead of the checkout's, and `--compiled` the second its clock is frozen
at. VC6 writes both into every anonymous-namespace name (`?%<path><number>@`),
which reaches the image through RTTI type descriptors. The retail path is a
symbolic link to the source inside the prefix's drive, made (or corrected)
by each such compile, so the prefix still carries no state a compile depends
on. `__FILE__` and the object's `.file` record take the retail spelling too.
A source staged alone refuses a header beside it from the checkout; every
include resolves through INCLUDE, except a header retail kept beside its
sources (config/retail/[<image>/]header-paths.tsv): `--beside
<spelling>=<header>` stages it in the source's retail directory, where a
plain quoted include finds it first.

The build gives every unit such a spelling and second (homm3.build.configure,
retail_source.presentations): a unit without retail evidence is presented as
the checkout under retail's project root, and the include directories take
fixed spellings as well (retail_source.include_spellings), each a symbolic
link in the prefix's drive. The object then does not depend on where the
checkout is: VC6 orders RTTI groups and per-class function batches by heap
addresses that move with the length of every path it stores
(docs/vc6/emission-order.md).

Toolchain + prefix come from `nix develop .#build` (MSVC_DIR, WINEPREFIX,
HOMM3_FAKETIME_LIB).
Usage (emitted into build.ninja by homm3.build.configure):
    python3 -m homm3.core.cc_wrap --out <obj> --src <src>
        [--retail-source <path> [--compiled <second>] [--beside <path>=<header>]...]
        -- <cl flags...>
"""
import argparse, os, re, shutil, signal, subprocess, sys, tempfile
from pathlib import Path
from homm3.core.common import HOMM3_DIR
from homm3.core.images import path as _image_path

_INC_RE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*[<"]([^>"]+)[>"]', re.M)

def _include_file(root, name, cache):
    # On case-insensitive volumes is_file() accepts the include's spelling.
    # Record the directory entry instead so that one header has one receipt key.
    include = Path(name.replace('\\', '/'))
    path = root
    for part in include.parts:
        if part == include.anchor:
            path = Path(part)
            continue
        if part == '..':
            if not path.is_dir():
                return None
            path = path.resolve().parent
            continue
        key = ('directory', path)
        if key not in cache:
            entries = {}
            try:
                for entry in os.listdir(path):
                    entries.setdefault(entry.lower(), []).append(entry)
            except (FileNotFoundError, NotADirectoryError):
                pass
            cache[key] = entries
        matches = cache[key].get(part.lower())
        if not matches:
            return None
        # Case-sensitive trees can contain both spellings.
        path /= part if part in matches else matches[0]
    return path if path.is_file() else None

def scan_header_deps(src, *inc_roots, cache=None):
    """Recover header dependencies independently of compiler diagnostic output: recursively resolve
    every `#include` against the search roots (+ each file's own dir for "quoted"
    includes) and return the in-tree headers reached. System headers (<string.h> etc.) don't
    resolve under any root and are skipped — they never change. Over-approximates (ignores
    #if), which is SAFE for a depfile: worst case an extra rebuild, never a stale obj.
    The roots are the same list cc_wrap puts on INCLUDE minus the toolchain, in the
    same order, so <zlib.h> resolves here exactly as it does for CL.
    A caller may share a cache within one read pass; discard it before the next
    pass. Source comparison callers independently validate content receipts."""
    src = Path(src).resolve(); inc_roots = [Path(r) for r in inc_roots]
    cache = {} if cache is None else cache
    seen = set(); stack = [src]
    while stack:
        f = stack.pop()
        if f in seen:
            continue
        seen.add(f)
        key = ('includes', f)
        if key not in cache:
            try:
                cache[key] = _INC_RE.findall(f.read_text(errors="replace"))
            except OSError:
                continue
        for inc in cache[key]:
            for root in [f.parent, *inc_roots]:
                key = ('resolve', root, inc)
                if key not in cache:
                    cache[key] = _include_file(root, inc, cache)
                cand = cache[key]
                if cand is not None:
                    stack.append(cand.resolve()); break
    return sorted(str(p) for p in seen if p != src)

def die(m): print(f"[cc_wrap] ERROR: {m}", file=sys.stderr); sys.exit(1)
def find_ci(d, name):
    return next((p for p in d.iterdir() if p.name.lower() == name.lower()), None) if d.is_dir() else None
def msvc_dir(root=HOMM3_DIR):
    # A valid explicit override wins. Otherwise use the directory emitted by
    # create-toolchain-release.py, with build/toolchain retained as a supported
    # manually unpacked location.
    env = os.environ.get("MSVC_DIR")
    if env and find_ci(Path(env) / "bin", "cl.exe"):
        return Path(env)
    toolchain = os.environ.get("HOMM3_TOOLCHAIN")
    candidates = []
    if toolchain:
        candidates.append(Path(toolchain) / "msvc")
    from homm3.core.project import Project
    specification = root / "config/project.toml"
    locations = (Project(root).specification.get("toolchain", {}).get("locations", [])
                 if specification.is_file() else [])
    candidates.extend(root / path for path in locations or ["build/toolchain/msvc"])
    return next((path for path in candidates
                 if find_ci(path / "bin", "cl.exe")), candidates[0])


def unit_compiler(src, root=HOMM3_DIR):
    """The non-default manifest compiler of the unit whose source is `src`.

    A unit may name `compiler`; units without one, and probe or reference
    sources outside the manifest, use the [build] default and return None.
    Resolving against `root` keeps an isolated candidate tree's unit on its
    own compiler.
    """
    from homm3 import manifest
    root = Path(root).resolve()
    try:
        relative = Path(src).resolve().relative_to(root).as_posix()
    except ValueError:
        return None
    path = root / "config/units.toml"
    if not path.is_file():
        return None
    data = manifest.load(path)
    default = data.get("build", {}).get("compiler", "msvc6.0")
    for unit in data.get("unit", []):
        if unit.get("source") == relative:
            compiler = unit.get("compiler", default)
            return None if compiler == default else compiler
    return None


def compiler_dir(compiler, root=HOMM3_DIR):
    """The msvc/ root of a non-default manifest compiler.

    config/project.toml [toolchain.compilers."<name>"] names an environment
    variable (exported by `nix develop .#build`) and fallback tree locations.
    MSVC_DIR does not replace a named compiler: it selects the default
    toolchain or one of its A/B overlays.
    """
    from homm3.core.project import Project
    spec = Project(root).specification.get("toolchain", {}).get("compilers", {})
    entry = spec.get(compiler)
    if entry is None:
        die(f"unknown compiler {compiler!r}: add it to config/project.toml "
            "[toolchain.compilers]")
    found = find_compiler_dir(compiler, root)
    if found is None:
        die(f"{compiler} toolchain not found; set {entry.get('env')} "
            "(run inside `nix develop .#build`)")
    return found


def find_compiler_dir(compiler, root=HOMM3_DIR):
    """compiler_dir's msvc/ root, or None when it is not installed."""
    from homm3.core.project import Project
    entry = Project(root).specification.get("toolchain", {}).get("compilers", {}).get(compiler)
    if entry is None:
        return None
    candidates = []
    if os.environ.get(entry.get("env", "")):
        candidates.append(Path(os.environ[entry["env"]]))
    candidates.extend(Path(root) / path for path in entry.get("locations", []))
    return next((path for path in candidates if find_ci(path / "bin", "cl.exe")), None)


def source_msvc_dir(src, root=HOMM3_DIR):
    """The msvc/ root that compiles `src`: its unit's compiler, else msvc_dir()."""
    compiler = unit_compiler(src, root)
    return compiler_dir(compiler, root) if compiler else msvc_dir(root)


class WineUnavailable(SystemExit):
    """Wine could not translate a path, so no Wine tool can run here.

    A SystemExit carrying the explanation: every entry point (ninja's cc_wrap
    rule, `homm3 sema/vc6`, the linker) stops with the message and a non-zero
    status instead of a traceback, while a caller that can do without Wine
    may still catch it.
    """

    def __init__(self, message: str):
        super().__init__(f"[cc_wrap] ERROR: {message}")
        self.message = message


def wine_failure_advice(stderr: str) -> str:
    """One actionable explanation for a failed Wine helper launch."""
    prefix = os.environ.get("WINEPREFIX") or "(unset; ~/.wine)"
    lower = stderr.lower()
    if any(s in lower for s in ("operation not permitted", "permission denied",
                                "read-only file system")):
        cause = ("Wine was denied access: wineserver must create its socket "
                 "under /tmp and write the prefix. A sandboxed shell blocks "
                 "this; rerun the command outside the sandbox (or with "
                 "escalated permissions).")
    elif "not owned by you" in lower:
        cause = ("the Wine prefix belongs to another user; point WINEPREFIX "
                 "at a prefix you own or run `homm3 init --force`.")
    elif any(s in lower for s in ("could not load", "failed to initialize",
                                  "wine: could not", "wineboot")):
        cause = ("the Wine prefix is not initialised or is damaged; run "
                 "`homm3 init --force` to recreate build/wineprefix.")
    else:
        cause = ("check that the Wine prefix exists and is writable, and "
                 "stop a stale server with `wineserver -k` before retrying.")
    return f"{cause} WINEPREFIX={prefix}"


def winepath_w(p):
    """Translate a Linux path for Wine, or stop with an actionable error."""
    # Files, not pipes: a Wine launch can start wineserver or prefix
    # services that inherit the output handles and outlive winepath, and
    # reading a pipe to EOF would then block for as long as they run.
    with tempfile.TemporaryFile("w+") as out, tempfile.TemporaryFile("w+") as err:
        try:
            returncode = subprocess.run(["winepath", "-w", str(p)],
                                        stdin=subprocess.DEVNULL, stdout=out,
                                        stderr=err).returncode
        except FileNotFoundError:
            raise WineUnavailable("winepath not found on PATH - run inside "
                                  "`nix develop .#build`.") from None
        out.seek(0)
        err.seek(0)
        result = subprocess.CompletedProcess(["winepath"], returncode,
                                             out.read(), err.read())
    translated = result.stdout.strip()
    if result.returncode == 0 and translated:
        return translated
    detail = "\n".join(result.stderr.strip().splitlines()[-12:])
    raise WineUnavailable(
        f"`winepath -w {p}` failed (exit {result.returncode}); "
        + wine_failure_advice(result.stderr)
        + (f"\n[cc_wrap] winepath stderr:\n{detail}" if detail else
           "\n[cc_wrap] winepath printed no diagnostics."))
def anchor_wine_prefix(env=None, *, root=None, require=False) -> str:
    """Point WINEPREFIX at this tree's prefix unless a usable one is set.

    Test the string first: Path("") is PosixPath("."), whose is_dir() is
    True, so an ABSENT WINEPREFIX used to satisfy the guard and leave Wine
    on the shared ~/.wine prefix instead of this worktree's. Every tool
    that launches Wine directly uses this one anchor. With `require`, a
    missing tree prefix stops with the fix instead of letting Wine create
    an empty one.
    """
    env = os.environ if env is None else env
    prefix = env.get("WINEPREFIX", "")
    if prefix and Path(prefix).is_dir():
        return prefix
    tree = Path(root or HOMM3_DIR) / "build/wineprefix"
    if require and not tree.is_dir():
        raise WineUnavailable(
            f"Wine prefix {tree} does not exist"
            + (f" (WINEPREFIX={prefix} is not a directory)" if prefix else "")
            + "; run `homm3 init` in this worktree, or export WINEPREFIX "
              "to an initialised prefix.")
    env["WINEPREFIX"] = str(tree)
    return env["WINEPREFIX"]


def ensure_wineserver():
    # Keep the server across back-to-back compiles, but let an idle one exit
    # after 60 s: a bare -p never exits and leaves servers for every old
    # worktree holding memory.
    ws = shutil.which("wineserver")
    if ws: subprocess.run([ws, "-p60"], check=False, stdin=subprocess.DEVNULL,
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

def _run_cl(cmd, out, env=None):
    """Run CL; `env` adds to the environment of the Wine process only (the
    frozen clock of a retail compile)."""
    timeout = float(os.environ.get("HOMM3_CL_TIMEOUT", "300"))
    with tempfile.TemporaryFile() as logf:
        proc = subprocess.Popen(cmd, cwd=str(out.parent), stdin=subprocess.DEVNULL,
                                stdout=logf, stderr=subprocess.STDOUT, start_new_session=True,
                                env={**os.environ, **env} if env else None)
        try:
            proc.wait(timeout=timeout); rc = proc.returncode
        except subprocess.TimeoutExpired:
            try: os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
            except (ProcessLookupError, PermissionError): pass
            proc.wait()
            # CL creates the output before filling it. On a timeout even
            # a nonempty file can be a partial COFF object.
            logf.seek(0)
            output = logf.read().decode("latin1", "replace")
            return output + f"\n[cc_wrap] CL timed out after {timeout:g}s\n", 1
        logf.seek(0); return logf.read().decode("latin1", "replace"), rc

def _compile_staged(out, command, *, run=_run_cl):
    """Publish a new object only after the compiler has produced it.

    A failed Wine launch must not erase the previous object. Ninja can still
    report the failed rebuild, while --no-build retains a usable last build.
    """
    staged = out.with_name(f".{out.stem}.{os.getpid()}.tmp.obj")
    staged.unlink(missing_ok=True)
    try:
        output, rc = run(command(staged), staged)
        if rc != 0 or not staged.is_file():
            return output, rc, False
        if not staged.stat().st_size:
            return output + "\n[cc_wrap] CL produced an empty object\n", 1, False
        staged.replace(out)
        return output, rc, True
    finally:
        staged.unlink(missing_ok=True)

def forced_headers(flags, roots):
    """The project headers a compile reads through /FI, with their own
    includes: CL finds them on INCLUDE, so the source's scan never sees them.
    A standard header (/FIstring) resolves under no project root."""
    cache, found = {}, []
    for flag in flags:
        if not flag.upper().startswith("/FI") or len(flag) <= 3:
            continue
        name = flag[3:].strip('"')
        for root in roots:
            header = _include_file(Path(root), name, cache)
            if header is not None:
                found.append(header.resolve())
                break
    return found

def _deps_with_beside(src, roots, beside=(), forced=()):
    """The source's scanned headers and each staged header beside it with its
    own: the scan resolves a plain quoted include through the roots, not
    through the retail directory the header is staged in. A forced header
    counts with its includes."""
    deps = set(scan_header_deps(src, *roots))
    for header in [*(header for _name, header in beside), *forced]:
        deps.add(str(header))
        deps.update(scan_header_deps(header, *roots))
    return sorted(deps)

def _write_depfile(out, target, src, project_includes, beside=(), forced=()):
    """Emit a conservative depfile so Ninja recompiles on local-header edits."""
    deps = _deps_with_beside(src, project_includes, beside, forced)
    dep_list = " ".join(d.replace(" ", "\\ ") for d in deps)
    Path(str(out) + ".d").write_text(f"{target}: {dep_list}\n")

def _named_header(flag):
    """The header a /Yc or /Yu flag names (`/YuCampaignEditor/stdafx.h`),
    or None for /YX and a bare /Yc or /Yu."""
    if flag.upper().startswith(("/YC", "/YU")) and len(flag) > 3:
        return flag[3:].strip('"')
    return None

def shared_pch(header, out):
    """The one precompiled-header file of `header` in the directory of the
    image's objects: `CampaignEditor/stdafx.h` -> `CampaignEditor_stdafx.pch`.
    The /Yc object writes it and every /Yu object of the same header reads
    it, as Developer Studio's one `.pch` per project (configure orders the
    /Yu compiles behind the /Yc one)."""
    stem = re.sub(r"[\\/]+", "_", str(Path(header).with_suffix("")))
    return Path(out).parent / f"{stem}.pch"

def precompiled_header(flags, out, *, automatic=None):
    """The precompiled-header file of a compile: (flags with its /Fp added,
    the file to delete before compiling, the file this compile must write).

    - The first /YX<header> source in the project builds a common prefix.
      With --auto-pch all its readers use this same file. Standalone probes
      without the project graph still compile independently.
    - Other /YX compiles (and a bare /Yc or /Yu) get a file per object,
      `<obj>.pch`, deleted before compiling, so /YX never reuses a stale
      header: every object of an image compiles in one directory, where the
      default vc60.pch would be shared between unrelated units.
    - /Yc<header> writes, and /Yu<header> reads, the header's one shared
      file (shared_pch); the /Yc compile deletes it first, a /Yu compile
      never deletes it.
    Flags that name a file (/Fp) are left alone. No precompiled header:
    (flags, None, None)."""
    flags = list(flags)
    if not any(f.upper().startswith(("/YX", "/YC", "/YU")) for f in flags):
        return flags, None, None
    if any(f.upper().startswith("/FP") for f in flags):
        return flags, None, None
    if automatic:
        pch = Path(out).with_name(automatic + ".pch")
        writes = pch if Path(out).stem == automatic else None
        return [*flags, f"/Fp{winepath_w(pch)}"], writes, writes
    named = [(f.upper()[:3], _named_header(f)) for f in flags
             if _named_header(f) is not None]
    if named:
        kind, header = named[0]
        pch = shared_pch(header, out)
        flags.append(f"/Fp{winepath_w(pch)}")
        return (flags, pch, pch) if kind == "/YC" else (flags, None, None)
    pch = Path(out).with_suffix(".pch")
    return [*flags, f"/Fp{winepath_w(pch)}"], pch, None

def retail_compile(src, spelling, second, deps, prefix, includes=(), root=HOMM3_DIR,
                   beside=()):
    """Stage `src` under the fixed path `spelling`, each `(spelling,
    directory)` of `includes` and each `(spelling, header)` of `beside`, and
    return what CL is given and how it runs: (source argument, run function).

    A spelling that is the checkout's own (`retail_source.tree_spelling`)
    presents the whole tree directory, headers beside the source included.
    Any other spelling stages the source alone in a directory of its own:
    quoted includes search the directory of the including file first, so a
    header beside the source would resolve from the checkout path; refuse it.
    The run function fails a compile after which a spelling no longer names
    its file (another checkout compiling through the same prefix).

    A header of `beside` stands in the source's retail directory, so only a
    source staged alone can have one."""
    from homm3.core import retail_source
    try:
        whole = spelling == retail_source.tree_spelling(root, src)
    except ValueError:
        whole = False
    local = [d for d in deps if Path(d).parent == Path(src).parent]
    if local and not whole:
        die(f"{Path(src).name} includes a file beside itself ({Path(local[0]).name}); "
            f"a source compiled from its retail path {spelling} resolves its "
            "includes through INCLUDE only")
    if beside and whole:
        die(f"{Path(src).name} is presented with its tree directory; a header "
            "cannot be staged beside it")
    directory = spelling.rsplit("\\", 1)[0].lower()
    for name, _header in beside:
        if name.rsplit("\\", 1)[0].lower() != directory:
            die(f"{name} is not beside {spelling}")
    staged = [(spelling, Path(src))]
    try:
        if whole:
            retail_source.stage_tree(prefix, root, src)
        else:
            retail_source.stage(prefix, spelling, src)
        for name, header in beside:
            retail_source.stage(prefix, name, header)
            staged.append((name, Path(header)))
        for name, directory in includes:
            try:
                tree = name == retail_source.tree_spelling(root, directory)
            except ValueError:
                tree = False
            if tree:
                retail_source.stage_tree(prefix, root, directory)
            else:
                retail_source.stage_directory(prefix, name, directory)
            staged.append((name, Path(directory)))
        env = retail_source.frozen_clock(second) if second is not None else None
    except (OSError, ValueError, RuntimeError) as error:
        die(str(error))

    def run(cmd, out):
        output, rc = _run_cl(cmd, out, env)
        for name, path in staged:
            if not retail_source.names(prefix, name, path):
                return (output + f"\n[cc_wrap] {name} stopped naming {path} during the "
                        "compile: another checkout uses this Wine prefix\n"), rc or 1
        return output, rc
    return spelling, run


def default_compiler(root=HOMM3_DIR):
    from homm3 import manifest
    path = Path(root) / "config/units.toml"
    if not path.is_file():
        return "msvc6.0"
    return manifest.load(path).get("build", {}).get("compiler", "msvc6.0")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True); ap.add_argument("--src", required=True)
    ap.add_argument("--auto-pch", metavar="UNIT",
                    help="first object sharing this named automatic header")
    ap.add_argument("--retail-source",
                    help="the fixed path CL is given for this source: retail's, "
                         "or the checkout's under retail's project root")
    ap.add_argument("--compiled", type=int,
                    help="the UTC second (since 1970) the compiler's clock is frozen at")
    ap.add_argument("--beside", action="append", default=[], metavar="SPELLING=HEADER",
                    help="a header retail kept beside the source, staged at its "
                         "retail path (config/retail/[<image>/]header-paths.tsv)")
    ap.add_argument("flags", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    if a.compiled is not None and not a.retail_source:
        ap.error("--compiled needs --retail-source")
    if a.beside and not a.retail_source:
        ap.error("--beside needs --retail-source")
    beside = []
    for item in a.beside:
        name, sep, header = item.partition("=")
        if not sep or not name or not header:
            ap.error(f"--beside takes SPELLING=HEADER, not {item!r}")
        beside.append((name, Path(header).resolve()))
    flags = a.flags[1:] if a.flags and a.flags[0] == "--" else a.flags
    src = Path(a.src).resolve(); out = Path(a.out).resolve()
    if not src.exists(): die(f"source missing: {src}")
    msvc = source_msvc_dir(src); cl = find_ci(msvc / "bin", "cl.exe")
    if not cl: die(f"CL.EXE not under {msvc}/bin - run inside `nix develop .#build`.")
    if shutil.which("wine") is None: die("wine not found - run inside `nix develop .#build`.")
    out.parent.mkdir(parents=True, exist_ok=True)
    os.environ.setdefault("WINEDEBUG", "fixme-all,err-kerberos")
    prefix = anchor_wine_prefix()
    flags, pch, writes_pch = precompiled_header(flags, out, automatic=a.auto_pch)
    if a.auto_pch:
        # The source clocks can differ while the actual header files stay
        # unchanged. VC6 discards the PCH if it sees a different mtime.
        os.environ["NO_FAKE_STAT"] = "1"
    from homm3.core.project import Project
    project_includes = Project(HOMM3_DIR).includes
    incs = [msvc / "include", *(p for p in project_includes if p.is_dir())]
    from homm3.core import compile_receipt
    forced = forced_headers(flags, project_includes)
    deps = _deps_with_beside(src, incs, beside, forced)
    retail = spelled_incs = None
    if a.retail_source:
        from homm3.core import retail_source
        try:
            spelled_incs = retail_source.include_spellings(
                HOMM3_DIR, incs,
                {msvc / "include": unit_compiler(src) or default_compiler()})
        except ValueError as error:
            die(str(error))
        retail = {"source": a.retail_source, "compiled": a.compiled,
                  "includes": [name for name, _directory in spelled_incs]}
        if beside:
            retail["beside"] = [name for name, _header in beside]
    inputs = compile_receipt.snapshot([
        src, *deps,
        *[p for p in (msvc / 'bin').iterdir()
          if p.is_file() and p.suffix.lower() in ('.exe', '.dll')],
        HOMM3_DIR / 'config/project.toml',
        Path(__file__), Path(compile_receipt.__file__),
    ])
    # config/units.toml is not an input of its own: what it decides for this
    # object is already here (the flags, the retail identity, and the
    # compiler through the toolchain files above), so adding a unit or
    # changing another unit's profile keeps every other verified object.
    # The receipt covers every byte that decides the object (source, scanned
    # headers, toolchain, flags, this wrapper). When Ninja reruns an edge whose
    # inputs only changed mtime - a fresh worktree seeded by `homm3 worktree
    # new`, a branch switch and back - keep the verified object. Touch it so
    # Ninja sees an output newer than its inputs, as after a real compile.
    # A seeded worktree can adopt objects without their precompiled headers.
    # Compile a producer again if its readers still need the file.
    if (compile_receipt.matches(out, inputs, flags, retail)
            and (writes_pch is None or writes_pch.is_file())):
        os.utime(out)
        if writes_pch and a.auto_pch:
            os.utime(writes_pch)
        _write_depfile(out, a.out, src, project_includes, beside, forced)
        sys.exit(0)
    ensure_wineserver()
    if pch is not None:
        pch.unlink(missing_ok=True)
    if retail:
        os.environ["INCLUDE"] = ";".join(retail["includes"])
        spelled, run = retail_compile(src, a.retail_source, a.compiled, deps, prefix,
                                      spelled_incs, beside=beside)
    else:
        os.environ["INCLUDE"] = ";".join(winepath_w(p) for p in incs)
        spelled, run = winepath_w(src), _run_cl
    output, rc, produced = _compile_staged(
        out, lambda staged: ["wine", str(cl), *flags,
                             f"/Fo{winepath_w(staged)}", spelled], run=run)
    if not produced:
        diagnostic_log = out.with_suffix(".compile.log")
        diagnostic_log.write_text(output)
        sys.stderr.write(f"[cc_wrap] full diagnostics: {diagnostic_log}\n")
        sys.stderr.write(f"[cc_wrap] FAILED {src.name} -> {out}\n" + "\n".join(output.strip().splitlines()[-15:]) + "\n")
        sys.exit(rc or 1)
    if writes_pch is not None and not writes_pch.is_file():
        die(f"{src.name} produced no precompiled header at {writes_pch}")
    try:
        compile_receipt.publish(out, inputs, flags, retail)
    except (OSError, ValueError) as error:
        die(str(error))
    _write_depfile(out, a.out, src, project_includes, beside, forced)
    sys.exit(0)

if __name__ == "__main__": main()
