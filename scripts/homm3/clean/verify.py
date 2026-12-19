"""homm3.clean.verify - `homm3 clean --verify`: prove the generator changed no code.

Compiles every manifest unit of every pinned image twice with the pinned VC6
toolchain and that unit's own profile: once from the matching tree and once
from the generated tree, into a scratch directory of its own (never the
matching build's objects). The two compiles differ only in their source and
project include roots; MFC overlays, the toolchain, flags, working-directory
shape and Wine prefix are the same. Each object pair is then compared:

  identical      the files are equal once the COFF header timestamp is masked
  equivalent     every section's bytes and relocations are equal, in the
                 same order, once compiler-counter symbol names ($SG1234,
                 $L5678, ...) are resolved to the section offsets they name
                 and symbol-table order is ignored; the external symbol sets
                 are equal
  section order  equivalent but for the order of the sections, which LINK
                 follows when it lays out the image
  data placement the code is equal, static data sits in another order
  different      anything else; the differing sections are listed

Both sides are compiled as the matching build compiles each unit (its
source and include directories under their fixed spellings, its clock
frozen, an automatic precompiled header written by the unit that writes it
in project order), so a difference is the generator's. The generated side
is compiled with the line numbers the reproducible build gives it
(homm3.clean.lines, the tree's cmake/line-numbers.tsv). Units compiled from
vendor/ are copied verbatim into the generated tree and are not compiled.
Both sides are compiled fresh, so a stale matching object cannot hide or
invent a difference.
"""
from __future__ import annotations

import os
import re
import shutil
import struct
import sys
import tomllib
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
from pathlib import Path

from homm3.clean import lines
from homm3.clean.source import CleanError, Result, VERBATIM_TREES, verbatim

VERIFY_MARKER = ".homm3-clean-verify"
VERIFY_MARKER_CONTENT = "Scratch objects of homm3 clean --verify; safe to replace.\n"


# --------------------------------------------------------------------------
# COFF comparison
# --------------------------------------------------------------------------

IMAGE_SCN_LNK_COMDAT = 0x1000
IMAGE_SCN_CNT_UNINITIALIZED_DATA = 0x80
_COUNTER = re.compile(r"^\$[A-Za-z]+\d+$")
# VC6 names an anonymous namespace after the absolute path of the file that
# opens it and a number derived from that file's time stamp and contents
# (`?%Z:\\tree\\src\\a.cpp1334815906@`, also spelled inside RTTI type names),
# and orders the static data it owns by those names. Both sides compile from
# one staging path, so the path part compares exactly; the number cannot
# agree for files whose contents differ and is masked.
_ANONYMOUS = re.compile(r"(\?%[A-Za-z]:\\[^@]*?\.(?:cpp|c|h|hpp|inl))\d+@", re.I)
STAGE_MTIME = 946684800              # 2000-01-01T00:00:00Z


def _anonymous(name: str) -> str:
    return _ANONYMOUS.sub(lambda m: m.group(1) + "#@", name)


@dataclass
class _Section:
    name: str
    characteristics: int
    data: bytes
    relocations: list[tuple[int, int, int]]     # (offset, symbol index, type)


@dataclass
class _Symbol:
    name: str
    value: int
    section: int
    storage: int
    aux: bytes


def _parse(data: bytes):
    machine, nsec, _stamp, symptr, nsym, optsz, _chars = struct.unpack_from("<HHIIIHH", data, 0)
    if machine != 0x14C:
        raise ValueError("not an i386 COFF object")
    strtab = symptr + nsym * 18

    def string(offset: int) -> str:
        start = strtab + offset
        return data[start:data.find(b"\0", start)].decode("latin-1")

    sections = []
    for i in range(nsec):
        base = 20 + optsz + i * 40
        raw_name = data[base:base + 8].rstrip(b"\0").decode("latin-1")
        name = string(int(raw_name[1:])) if raw_name.startswith("/") else raw_name
        (_vsize, _vaddr, size, rawptr, relocptr, _lineptr, nreloc, _nline,
         chars) = struct.unpack_from("<IIIIIIHHI", data, base + 8)
        content = (b"\0" * size if chars & IMAGE_SCN_CNT_UNINITIALIZED_DATA or not rawptr
                   else data[rawptr:rawptr + size])
        relocations = [struct.unpack_from("<IIH", data, relocptr + r * 10) for r in range(nreloc)]
        # RTTI type descriptors spell the same anonymous scope as text.
        content = _anonymous(content.decode("latin-1")).encode("latin-1")
        sections.append(_Section(name, chars, content, relocations))
    symbols: dict[int, _Symbol] = {}
    i = 0
    while i < nsym:
        o = symptr + i * 18
        raw = data[o:o + 8]
        name = string(struct.unpack_from("<I", raw, 4)[0]) if raw[:4] == b"\0\0\0\0" \
            else raw.rstrip(b"\0").decode("latin-1")
        value, section, _type, storage, naux = struct.unpack_from("<IhHBB", data, o + 8)
        symbols[i] = _Symbol(_anonymous(name), value, section, storage,
                             data[o + 18:o + 18 + naux * 18])
        i += 1 + naux
    return sections, symbols


_COUNTER_TOKEN = re.compile(r"\$(SG|S|E|L|T)(\d+)")


def _rank_counters(symbols: dict[int, _Symbol]) -> None:
    """Rename compiler counters by rank: deleting includes and macro
    definitions shifts VC6's one running counter (`$SG1234`, `$L5678`, the
    `_$E28` initializer functions, `$S12` local-static suffixes) without
    changing the order in which it numbers things."""
    numbers = sorted({int(m.group(2)) for symbol in symbols.values()
                      if not symbol.name.startswith("??_C@")
                      for m in _COUNTER_TOKEN.finditer(symbol.name)})
    rank = {number: index for index, number in enumerate(numbers)}
    for symbol in symbols.values():
        if not symbol.name.startswith("??_C@"):
            symbol.name = _COUNTER_TOKEN.sub(
                lambda m: f"${m.group(1)}#{rank[int(m.group(2))]}", symbol.name)


def _is_counter(name: str) -> bool:
    return bool(_COUNTER.match(name)) or name.startswith("$") and "#" in name


def canonical(data: bytes, layout: bool = True) -> tuple[dict, frozenset]:
    """Sections keyed by identity, with relocations naming their targets
    independently of symbol-table order and compiler counters.

    With `layout` false, data sections are compared datum by datum (each
    symbol's extent, trailing zero padding ignored) and data symbols by name
    only, so a different placement of the same data inside .data/.bss does
    not count; code sections are compared exactly either way."""
    sections, symbols = _parse(data)
    _rank_counters(symbols)
    comdat_name: dict[int, str] = {}
    selection: dict[int, tuple[int, int]] = {}        # section -> (selection, associated)

    def section_symbol(symbol: _Symbol) -> bool:
        return (symbol.storage == 3 and symbol.value == 0 and bool(symbol.aux)
                and 1 <= symbol.section <= len(sections)
                and symbol.name == sections[symbol.section - 1].name)

    for symbol in symbols.values():
        if section_symbol(symbol) and len(symbol.aux) >= 18:
            number, chosen = struct.unpack_from("<HB", symbol.aux, 12)
            selection[symbol.section] = (chosen, number)
    for symbol in symbols.values():
        index = symbol.section
        if 1 <= index <= len(sections) and sections[index - 1].characteristics & IMAGE_SCN_LNK_COMDAT \
                and index not in comdat_name and symbol.storage in (2, 3) \
                and not section_symbol(symbol):
            comdat_name[index] = symbol.name

    keys: dict[int, tuple] = {}
    ordinal: dict[str, int] = {}

    def key(index: int) -> tuple:
        if index in keys:
            return keys[index]
        section = sections[index - 1]
        chosen, associated = selection.get(index, (0, 0))
        if section.characteristics & IMAGE_SCN_LNK_COMDAT and chosen == 5:
            keys[index] = ("associative", section.name, key(associated))
        elif section.characteristics & IMAGE_SCN_LNK_COMDAT and index in comdat_name:
            keys[index] = ("comdat", section.name, comdat_name[index])
        else:
            ordinal[section.name] = ordinal.get(section.name, 0) + 1
            keys[index] = ("plain", section.name, ordinal[section.name])
        return keys[index]

    for index in range(1, len(sections) + 1):
        key(index)

    def code(index: int) -> bool:
        return bool(sections[index - 1].characteristics & 0x20)

    # Each data symbol's extent: up to the next symbol in its section.
    starts: dict[int, list[int]] = {}
    for symbol in symbols.values():
        if 1 <= symbol.section <= len(sections) and not section_symbol(symbol) \
                and symbol.storage in (2, 3, 6):
            starts.setdefault(symbol.section, []).append(symbol.value)
    for offsets in starts.values():
        offsets.sort()

    def extent(index: int, offset: int) -> tuple[int, int]:
        following = [o for o in starts.get(index, []) if o > offset]
        return offset, following[0] if following else len(sections[index - 1].data)

    def content(index: int, offset: int) -> bytes:
        begin, end = extent(index, offset)
        return sections[index - 1].data[begin:end].rstrip(b"\0")

    def target(symbol_index: int):
        symbol = symbols[symbol_index]
        if symbol.storage == 2 or symbol.section <= 0:
            return ("external", symbol.name)
        if section_symbol(symbol):
            return ("section", key(symbol.section))
        if not code(symbol.section) and (_is_counter(symbol.name) or not layout):
            # A literal or local datum: what it holds, not where it sits.
            return ("datum", sections[symbol.section - 1].name,
                    symbol.name if not _is_counter(symbol.name) else "",
                    content(symbol.section, symbol.value))
        if _is_counter(symbol.name) or symbol.storage == 6:
            return ("local", key(symbol.section), symbol.value)
        return ("named", symbol.name, key(symbol.section), symbol.value)

    order = tuple(key(index) for index in range(1, len(sections) + 1))
    described = {}
    for index, section in enumerate(sections, 1):
        k = key(index)
        if k in described:
            raise ValueError(f"duplicate section identity {k}")
        relocations = [(offset, kind, target(sym)) for offset, sym, kind in section.relocations]
        if layout or code(index) or not starts.get(index):
            described[k] = (section.characteristics,
                            section.data if layout or code(index) else section.data.rstrip(b"\0"),
                            tuple(sorted(relocations)))
            continue
        # Datum by datum, keyed by the datum's symbol (counters by content).
        data = {}
        for symbol in symbols.values():
            if symbol.section != index or section_symbol(symbol):
                continue
            begin, end = extent(index, symbol.value)
            name = symbol.name if not _is_counter(symbol.name) else "#" + content(index, begin).hex()
            inner = tuple(sorted((offset - begin, kind, t) for offset, kind, t in relocations
                                 if begin <= offset < end))
            data.setdefault(name, []).append((section.data[begin:end].rstrip(b"\0"), inner))
        described[k] = (section.characteristics,
                        tuple(sorted((n, tuple(sorted(v))) for n, v in data.items())), ())
    names = frozenset(
        (symbol.name, key(symbol.section) if symbol.section > 0 else symbol.section,
         symbol.value if layout or symbol.section <= 0 or code(symbol.section) else None)
        for symbol in symbols.values()
        if symbol.storage == 2 or (symbol.storage == 3 and not _is_counter(symbol.name)
                                   and not section_symbol(symbol)))
    return described, names, order


def _differences(left, right) -> list[str]:
    left_sections, left_names, _left_order = left
    right_sections, right_names, _right_order = right
    problems = []
    for k in sorted(set(left_sections) | set(right_sections), key=repr):
        a, b = left_sections.get(k), right_sections.get(k)
        if a is None or b is None:
            problems.append(f"{'+' if a is None else '-'}{k[1]}:{k[2]}")
        elif a != b:
            what = "flags" if a[0] != b[0] else "bytes" if a[1] != b[1] else "relocations"
            problems.append(f"{k[1]}:{k[2]} {what}")
    if left_names != right_names:
        only_left = sorted(n[0] for n in left_names - right_names)
        only_right = sorted(n[0] for n in right_names - left_names)
        problems.append(f"symbols -{only_left[:5]} +{only_right[:5]}")
    return problems


def compare(matching: bytes, cleaned: bytes) -> tuple[str, str]:
    """(verdict, detail) for one object pair."""
    if matching[:4] + matching[8:] == cleaned[:4] + cleaned[8:]:
        return "identical", ""
    left, right = canonical(matching), canonical(cleaned)
    if not _differences(left, right):
        if left[2] == right[2]:
            return "equivalent", ""
        at = next((i for i, (a, b) in enumerate(zip(left[2], right[2])) if a != b),
                  min(len(left[2]), len(right[2])))
        moved = sum(a != b for a, b in zip(left[2], right[2]))
        return "section order", (f"{moved} of {len(left[2])} sections elsewhere, from "
                                 f"#{at} {left[2][at][1]}:{left[2][at][-1]}")
    problems = _differences(canonical(matching, layout=False), canonical(cleaned, layout=False))
    if not problems:
        moved = _differences(canonical(matching), canonical(cleaned))
        return "data placement", "; ".join(moved[:6]) + (" ..." if len(moved) > 6 else "")
    return "different", "; ".join(problems[:8]) + (" ..." if len(problems) > 8 else "")


# --------------------------------------------------------------------------
# Compilation
# --------------------------------------------------------------------------

@dataclass
class Job:
    image: str
    unit: str
    source: str
    flags: list[str]
    includes: list[str]
    # What the matching build tells CL (homm3.core.retail_source): the
    # spelling of the source, the second the clock is frozen at, and the
    # headers retail kept beside the source, (spelling, tree header).
    spelling: str = ""
    compiled: int = 0
    beside: tuple = ()
    # The unit that writes the automatic precompiled header this one reads
    # (`/YX<header>`, homm3.build.configure.automatic_headers): the matching
    # build's project-order rule. None for a private or no precompiled header.
    automatic: str | None = None


def jobs_for(repo: Path, result: Result, selection: list[str] | None) -> list[Job]:
    from homm3.core import images as pinned, retail_source
    wanted = None
    if selection:
        wanted = set()
        for item in selection:
            image, _, unit = item.rpartition(":")
            wanted.add((image or None, unit))
    jobs = []
    for image in result.images:
        with (repo / pinned.path("config/units.toml", image.key)).open("rb") as stream:
            data = tomllib.load(stream)
        includes = data["build"].get("includes", ["include"])
        try:
            presented = retail_source.presentations(repo, data.get("unit", []), image.key)
        except ValueError as error:
            raise CleanError(str(error)) from error
        from homm3.build.configure import automatic_headers
        creators = automatic_headers(data["flags"], data.get("unit", []), presented)
        for unit in data.get("unit", []):
            if verbatim(unit["source"]):
                continue
            if wanted is not None and (image.key, unit["unit"]) not in wanted \
                    and (None, unit["unit"]) not in wanted:
                continue
            spelling = presented[unit["unit"]]
            try:
                beside = retail_source.headers_beside(repo, spelling.source, image.key)
            except ValueError as error:
                raise CleanError(str(error)) from error
            jobs.append(Job(image.key, unit["unit"], unit["source"],
                            list(data["flags"][unit["flags"]]), includes,
                            spelling.source, spelling.compiled, tuple(beside),
                            creators.get(unit["unit"])))
    if wanted is not None:
        found = {(j.image, j.unit) for j in jobs} | {(None, j.unit) for j in jobs}
        missing = sorted(f"{i + ':' if i else ''}{u}" for i, u in wanted - found)
        if missing:
            raise CleanError("unknown or verbatim unit(s): " + ", ".join(missing))
    return jobs


def _compile(repo: Path, tree: Path, job: Job, out: Path) -> tuple[bool, str]:
    """Compile one unit of `tree` (the staged matching or generated tree)
    as homm3.core.cc_wrap compiles it for the matching build: the source,
    each include directory and each header beside the source presented
    under its fixed spelling in the Wine prefix, the clock frozen at the
    unit's second, and a precompiled-header file of the object's own (a /Yc
    one per header). Only the tree behind the spellings differs between
    the two sides."""
    import subprocess
    from homm3.core import cc_wrap, retail_source
    msvc = cc_wrap.source_msvc_dir(repo / job.source, repo)
    cl = cc_wrap.find_ci(msvc / "bin", "cl.exe")
    if cl is None:
        raise CleanError(f"CL.EXE not under {msvc}/bin; run inside `nix develop .#build`")
    toolchain = cc_wrap.unit_compiler(repo / job.source, repo) or cc_wrap.default_compiler(repo)
    table = retail_source.read_include_paths(repo / retail_source.INCLUDE_TABLE)
    key = f"toolchain:{toolchain}/include"
    if key not in table:
        raise CleanError(f"{retail_source.INCLUDE_TABLE} has no row for {key}")
    spelled = [(table[key], msvc / "include")]
    for include in job.includes:
        base = repo if include.startswith("build/") else tree
        if (base / include).is_dir():
            spelled.append((table.get(include) or retail_source.tree_spelling(base, base / include),
                            base / include))
    source = tree / job.source
    beside = [(name, tree / header) for name, header in job.beside]
    env = dict(os.environ)
    env.setdefault("WINEDEBUG", "fixme-all,err-kerberos")
    prefix = cc_wrap.anchor_wine_prefix(env, root=repo, require=True)
    env["INCLUDE"] = ";".join(name for name, _directory in spelled)
    try:
        env.update(retail_source.frozen_clock(job.compiled))
    except RuntimeError as error:
        raise CleanError(str(error)) from error
    if job.automatic:
        # As cc_wrap: a reader's clock differs from its writer's, and CL
        # discards a .pch whose headers' times it sees differ.
        env["NO_FAKE_STAT"] = "1"
    deps = cc_wrap._deps_with_beside(source, [d for _n, d in spelled], beside)
    spelling, _run = cc_wrap.retail_compile(source, job.spelling, None, deps, prefix, spelled,
                                            root=tree, beside=beside)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.unlink(missing_ok=True)
    flags, pch, _writes = cc_wrap.precompiled_header(job.flags, out, automatic=job.automatic)
    if pch is not None:
        pch.unlink(missing_ok=True)
    command = ["wine", str(cl), *flags, f"/Fo{cc_wrap.winepath_w(out)}", spelling]
    completed = subprocess.run(command, cwd=out.parent, env=env, stdin=subprocess.DEVNULL,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               timeout=float(os.environ.get("HOMM3_CL_TIMEOUT", "300")))
    log = completed.stdout.decode("latin-1", "replace")
    moved = [name for name, path in [(job.spelling, source), *spelled, *beside]
             if not retail_source.names(prefix, name, path)]
    if moved:
        log += (f"\n[clean] {moved[0]} stopped naming {tree} during the compile: "
                "another compile uses this Wine prefix\n")
    out.with_suffix(".log").write_text(log)
    return completed.returncode == 0 and out.is_file() and not moved, log


def _verify_dir(repo: Path, requested: Path) -> Path:
    """The scratch directory: below build/ (or outside the repository),
    marked by a previous run, never the matching build's state."""
    from homm3.clean.source import validate_out_root
    root = validate_out_root(requested, repo, VERIFY_MARKER, VERIFY_MARKER_CONTENT)
    protected = [repo / "build" / name for name in ("objdiff", "gen", "delink", "exe", "pdb",
                                                     "clean")]
    if any(root == p or root.is_relative_to(p) or p.is_relative_to(root) for p in protected):
        raise CleanError(f"refusing to verify into another tool's state: {root}")
    if root.exists():
        shutil.rmtree(root)
    root.mkdir(parents=True)
    (root / VERIFY_MARKER).write_text(VERIFY_MARKER_CONTENT)
    return root


def landing_in_progress(repo: Path) -> bool:
    from homm3.core.land_queue import Queue
    try:
        return not Queue.for_checkout(repo).lock_free()
    except OSError:
        return False


def _precompiled(job: Job, kind: str) -> str | None:
    """The header a /Yc (kind "/YC") or /Yu ("/YU") flag of the job names."""
    from homm3.core import cc_wrap
    return next((cc_wrap._named_header(f) for f in job.flags
                 if f.upper().startswith(kind) and cc_wrap._named_header(f)), None)


def with_header_writers(selected: list[Job], everything: list[Job]) -> list[Job]:
    """`selected` and, for each /Yu job among them, the /Yc job of the same
    image that writes its precompiled header (for an automatic header's
    reader, the job that writes that), so `--unit` can name one source of a
    precompiled project."""
    writers = {(job.image, _precompiled(job, "/YC").lower()): job
               for job in everything if _precompiled(job, "/YC")}
    creators = {(job.image, job.unit): job for job in everything if job.automatic == job.unit}
    result = list(selected)
    for job in selected:
        header = _precompiled(job, "/YU")
        writer = writers.get((job.image, header.lower())) if header else None
        if job.automatic:
            writer = creators.get((job.image, job.automatic))
        if writer is not None and writer not in result:
            result.append(writer)
    return result


def writes_header(job: Job) -> bool:
    """Whether the job writes a precompiled header other jobs read."""
    return (any(f.upper().startswith("/YC") for f in job.flags)
            or job.automatic == job.unit)


def run(repo: Path, result: Result, verify_dir: Path, units: list[str] | None = None,
        jobs: int = 4, allow_during_landing: bool = False, control: bool = False) -> int:
    """Compile and compare. With `control`, the second side is the matching
    tree again, staged with file times a day later: whatever differs then
    is not the generator's doing (with every clock frozen, nothing should)."""
    repo = repo.resolve()
    selected = with_header_writers(jobs_for(repo, result, units),
                                   jobs_for(repo, result, None) if units else [])
    if not units and landing_in_progress(repo) and not allow_during_landing:
        print("[clean] verify: a landing holds the repository lock; a full-tree compile "
              "waits for it (`homm3 land --status`). Retry later, or pass --unit.",
              file=sys.stderr)
        return 2
    root = _verify_dir(repo, verify_dir)
    from homm3.core import cc_wrap
    cc_wrap.ensure_wineserver()
    # Both sides compile from the SAME path, one after the other, with the
    # same file times (STAGE_MTIME): two checkouts otherwise never compare
    # exactly.
    stage = root / "tree"
    still: list[tuple] = []
    second = repo if control else result.out_root
    for side, tree, stamp in (("matching", repo, STAGE_MTIME),
                              ("clean", second, STAGE_MTIME + (86400 if control else 0))):
        if stage.exists():
            shutil.rmtree(stage)
        stage.mkdir()
        for top in ("src", "include", *VERBATIM_TREES):
            shutil.copytree(tree / top, stage / top)
        if side == "clean" and not control:
            # The reproducible build's line numbers (homm3.clean.lines).
            try:
                lines.apply_tree(stage, lines.read_table(tree / lines.TABLE))
            except (OSError, lines.LinesError) as error:
                raise CleanError(f"{lines.TABLE}: {error}") from error
        for path in stage.rglob("*"):
            os.utime(path, (stamp, stamp), follow_symlinks=False)
        tasks = [(job, root / job.image / side / f"{job.unit}.obj") for job in selected]
        print(f"[clean] verify: {side}: {len(tasks)} VC6 compiles from {stage}", flush=True)
        failed = []
        done = 0
        # A /Yc object writes the precompiled header its project's /Yu
        # objects read (cc_wrap.shared_pch): the writers compile first.
        writers = [t for t in tasks if writes_header(t[0])]
        for batch in (writers, [t for t in tasks if t not in writers]):
            with ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
                futures = {pool.submit(_compile, repo, stage, job, out): (job, out)
                           for job, out in batch}
                for future in as_completed(futures):
                    done += 1
                    ok, _log = future.result()
                    if not ok:
                        failed.append(futures[future])
                    if done % 50 == 0:
                        print(f"[clean] verify: {side}: {done}/{len(tasks)} compiled",
                              flush=True)
        # VC6 under Wine fails silently under load: retry failures one at a time.
        for job, out in failed:
            ok, _log = _compile(repo, stage, job, out)
            if not ok:
                still.append((job, side, out))
    shutil.rmtree(stage)
    rows = []
    counts = {"identical": 0, "equivalent": 0, "section order": 0, "data placement": 0,
              "different": 0, "not compiled": 0}
    broken = {(job.image, job.unit) for job, _side, _out in still}
    for job in selected:
        if (job.image, job.unit) in broken:
            sides = [s for j, s, _o in still if (j.image, j.unit) == (job.image, job.unit)]
            verdict, detail = "not compiled", "failed: " + ", ".join(sides)
        else:
            verdict, detail = compare(
                (root / job.image / "matching" / f"{job.unit}.obj").read_bytes(),
                (root / job.image / "clean" / f"{job.unit}.obj").read_bytes())
        counts[verdict] += 1
        rows.append((job.image, job.unit, job.source, verdict, detail))
    if not units:
        # The game's resource script, compiled with the pinned RC and gated
        # payload for payload against the retail .rsrc (homm3.build.resources).
        from homm3.build.resources import compile_resources
        script = result.out_root / "src/Game/heroes3.rc"
        try:
            compile_resources(script, root / "game" / "heroes3.res")
            rows.append(("game", "resources", "src/Game/heroes3.rc", "identical",
                         "every payload equals retail"))
            counts["identical"] += 1
        except (ValueError, OSError) as error:
            rows.append(("game", "resources", "src/Game/heroes3.rc", "different",
                         str(error).replace("\n", " ")))
            counts["different"] += 1
    with (root / "report.tsv").open("w") as stream:
        stream.write("image\tunit\tsource\tverdict\tdetail\n")
        for row in rows:
            stream.write("\t".join(row) + "\n")
    print("[clean] verify: " + ", ".join(f"{v} {k}" for k, v in counts.items())
          + f"; report {root / 'report.tsv'}")
    for image, unit, _source, verdict, detail in rows:
        if verdict not in ("identical", "equivalent"):
            print(f"          {image}:{unit}: {verdict} {detail}", file=sys.stderr)
    # Only identical and equivalent objects link to the same image: LINK
    # lays out sections, and static data inside them, in the object's order.
    return 0 if counts["identical"] + counts["equivalent"] == len(rows) else 1


# --------------------------------------------------------------------------
# Clang parse (complement): each unit must parse from the generated tree
# whenever it parses from the matching tree, with the project's clang options.
# --------------------------------------------------------------------------

# Units whose matching source carries a `#ifdef __clang__` arm only so Clang
# accepts what VC6 does; the generated tree keeps the VC6 arm, so Clang
# rejects it there. Each entry must still fail, or the table is stale.
EXPECTED_CLANG_FAILURES = {
    "src/ResourceManager/csprite.cpp": "CSprite::ResetPalette passes a temporary TPalette16 to a "
                       "non-const reference, which VC6 accepts",
}


def _parse_unit(repo: Path, tree: Path, job: Job, exe: str, mirror: Path) -> tuple[bool, str]:
    import subprocess
    from homm3.core import clang, compiler_profile
    includes = [mirror]
    for include in job.includes:
        if include.startswith("build/"):
            if (repo / include).is_dir():
                includes.append(clang.lowercase_include(repo / include, repo))
        elif (tree / include).is_dir():
            includes.append(tree / include)
    args = [exe, *compiler_profile.arguments(job.flags, includes, root=tree),
            "/clang:-fsyntax-only", "/clang:-ferror-limit=5", "--", str(tree / job.source)]
    args = [a for a in args if a != "/c"]
    completed = subprocess.run(args, cwd=tree, stdin=subprocess.DEVNULL, capture_output=True,
                               text=True, timeout=600)
    errors = [line for line in completed.stderr.splitlines() if " error: " in line]
    return completed.returncode == 0, "; ".join(errors[:3])


def parse(repo: Path, result: Result, verify_dir: Path, units: list[str] | None = None,
          jobs: int = 4) -> int:
    """Parse every unit from both trees with clang; report clean-only failures."""
    from homm3.core import clang
    from homm3.core.project import Project
    repo = repo.resolve()
    exe = clang.clang_bin()
    mirror = clang.mirror(repo, Project(repo).toolchain)
    if exe is None or mirror is None:
        raise CleanError("clang or the VC6 header mirror is unavailable; run inside "
                         "`nix develop .#build` after `homm3 init`")
    selected = jobs_for(repo, result, units)
    print(f"[clean] parse: {len(selected)} units, {2 * len(selected)} clang runs", flush=True)
    outcome: dict[tuple, tuple[bool, str]] = {}
    with ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
        futures = {pool.submit(_parse_unit, repo, tree, job, exe, mirror): (job, side)
                   for job in selected
                   for side, tree in (("matching", repo), ("clean", result.out_root))}
        for future in as_completed(futures):
            job, side = futures[future]
            outcome[(job.image, job.unit, side)] = future.result()
    rows, counts = [], {"both parse": 0, "neither parses": 0, "clean only fails": 0,
                        "expected clean-only failure": 0, "stale expectation": 0,
                        "matching only fails": 0}
    for job in selected:
        left, _ = outcome[(job.image, job.unit, "matching")]
        right, detail = outcome[(job.image, job.unit, "clean")]
        verdict = ("both parse" if left and right else "neither parses" if not (left or right)
                   else "clean only fails" if left else "matching only fails")
        if job.source in EXPECTED_CLANG_FAILURES:
            if verdict == "clean only fails":
                verdict, detail = "expected clean-only failure", EXPECTED_CLANG_FAILURES[job.source]
            elif right:
                verdict = "stale expectation"
        counts[verdict] += 1
        rows.append((job.image, job.unit, job.source, verdict, detail if not right else ""))
    out = Path(verify_dir)
    out.mkdir(parents=True, exist_ok=True)
    with (out / "parse.tsv").open("w") as stream:
        stream.write("image\tunit\tsource\tverdict\tclean errors\n")
        for row in rows:
            stream.write("\t".join(row) + "\n")
    print("[clean] parse: " + ", ".join(f"{v} {k}" for k, v in counts.items())
          + f"; report {out / 'parse.tsv'}")
    for image, unit, _source, verdict, detail in rows:
        if verdict in ("clean only fails", "stale expectation"):
            print(f"          {image}:{unit}: {verdict} {detail}", file=sys.stderr)
    return 0 if counts["clean only fails"] == 0 and counts["stale expectation"] == 0 else 1
