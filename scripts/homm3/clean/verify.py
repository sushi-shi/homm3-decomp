"""homm3.clean.verify - `homm3 clean --verify`: prove the generator changed no code.

Compiles every manifest unit of every pinned image twice with the pinned VC6
toolchain and that unit's own profile: once from the matching tree and once
from the generated tree, into a scratch directory of its own (never the
matching build's objects). The two compiles differ only in their source and
project include roots; MFC overlays, the toolchain, flags, working-directory
shape and Wine prefix are the same. Each object pair is then compared:

  identical    the files are equal once the COFF header timestamp is masked
  equivalent   every section's bytes and relocations are equal once
               compiler-counter symbol names ($SG1234, $L5678, ...) are
               resolved to the section offsets they name and symbol-table
               order is ignored; the external symbol sets are equal
  different    anything else; the differing sections are listed

Units compiled from vendor/ are copied verbatim into the generated tree and
are not compiled. Both sides are compiled fresh, so a stale matching object
cannot hide or invent a difference.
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

from homm3.clean.source import CleanError, Result, VERBATIM_TREES

VERIFY_MARKER = ".homm3-clean-verify"
VERIFY_MARKER_CONTENT = "Scratch objects of homm3 clean --verify; safe to replace.\n"


# --------------------------------------------------------------------------
# COFF comparison
# --------------------------------------------------------------------------

IMAGE_SCN_LNK_COMDAT = 0x1000
IMAGE_SCN_CNT_UNINITIALIZED_DATA = 0x80
_COUNTER = re.compile(r"^\$[A-Za-z]+\d+$")
# VC6 names an anonymous namespace after the absolute path of the file that
# opens it plus a number that varies with it (`?%Z:\\tree\\src\\a.cpp1234@`):
# the one legitimate symbol difference between two checkouts.
_ANONYMOUS = re.compile(r"\?%[A-Za-z]:\\(?:[^@\\]*\\)*([^@\\]+?)\d+@")


def _anonymous(name: str) -> str:
    return _ANONYMOUS.sub(lambda m: "?%<anonymous:" + m.group(1).lower() + ">@", name)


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


def canonical(data: bytes) -> tuple[dict, frozenset]:
    """Sections keyed by identity, with relocations naming their targets
    independently of symbol-table order and compiler counters."""
    sections, symbols = _parse(data)
    comdat_name: dict[int, str] = {}
    selection: dict[int, tuple[int, int]] = {}        # section -> (selection, associated)
    for symbol in symbols.values():
        if symbol.storage == 3 and symbol.value == 0 and len(symbol.aux) >= 18 \
                and 1 <= symbol.section <= len(sections) \
                and symbol.name == sections[symbol.section - 1].name:
            number, chosen = struct.unpack_from("<HB", symbol.aux, 12)
            selection[symbol.section] = (chosen, number)
    for symbol in symbols.values():
        index = symbol.section
        if 1 <= index <= len(sections) and sections[index - 1].characteristics & IMAGE_SCN_LNK_COMDAT \
                and index not in comdat_name and symbol.storage in (2, 3) \
                and not (symbol.storage == 3 and symbol.value == 0
                         and symbol.name == sections[index - 1].name):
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

    def target(symbol_index: int):
        symbol = symbols[symbol_index]
        if symbol.storage == 2 or symbol.section <= 0:
            return ("external", symbol.name)
        if _COUNTER.match(symbol.name) or symbol.storage in (3, 6):
            return ("local", key(symbol.section), symbol.value)
        return ("named", symbol.name, key(symbol.section), symbol.value)

    described = {}
    for index, section in enumerate(sections, 1):
        k = key(index)
        if k in described:
            raise ValueError(f"duplicate section identity {k}")
        described[k] = (section.characteristics, section.data,
                        tuple(sorted((offset, kind, target(sym))
                                     for offset, sym, kind in section.relocations)))
    names = frozenset(
        (symbol.name, key(symbol.section) if symbol.section > 0 else symbol.section, symbol.value)
        for symbol in symbols.values()
        if symbol.storage == 2 or (symbol.storage == 3 and not _COUNTER.match(symbol.name)
                                   and not (symbol.value == 0 and symbol.aux
                                            and 1 <= symbol.section <= len(sections)
                                            and symbol.name == sections[symbol.section - 1].name)))
    return described, names


def compare(matching: bytes, cleaned: bytes) -> tuple[str, str]:
    """(verdict, detail) for one object pair."""
    if matching[:4] + matching[8:] == cleaned[:4] + cleaned[8:]:
        return "identical", ""
    left_sections, left_names = canonical(matching)
    right_sections, right_names = canonical(cleaned)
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
    if not problems:
        return "equivalent", ""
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


def jobs_for(repo: Path, result: Result, selection: list[str] | None) -> list[Job]:
    from homm3.core import images as pinned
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
        for unit in data.get("unit", []):
            if unit["source"].split("/", 1)[0] in VERBATIM_TREES:
                continue
            if wanted is not None and (image.key, unit["unit"]) not in wanted \
                    and (None, unit["unit"]) not in wanted:
                continue
            jobs.append(Job(image.key, unit["unit"], unit["source"],
                            list(data["flags"][unit["flags"]]), includes))
    if wanted is not None:
        found = {(j.image, j.unit) for j in jobs} | {(None, j.unit) for j in jobs}
        missing = sorted(f"{i + ':' if i else ''}{u}" for i, u in wanted - found)
        if missing:
            raise CleanError("unknown or verbatim unit(s): " + ", ".join(missing))
    return jobs


def _compile(repo: Path, tree: Path, job: Job, out: Path) -> tuple[bool, str]:
    """Compile one unit of `tree` (the repository or the generated root) the
    way homm3.core.cc_wrap does, with `tree`'s project include roots."""
    from homm3.core import cc_wrap
    msvc = cc_wrap.source_msvc_dir(repo / job.source, repo)
    cl = cc_wrap.find_ci(msvc / "bin", "cl.exe")
    if cl is None:
        raise CleanError(f"CL.EXE not under {msvc}/bin; run inside `nix develop .#build`")
    roots = [msvc / "include"]
    for include in job.includes:
        base = repo if include.startswith("build/") else tree
        if (base / include).is_dir():
            roots.append(base / include)
    env = dict(os.environ)
    env.setdefault("WINEDEBUG", "fixme-all,err-kerberos")
    cc_wrap.anchor_wine_prefix(env, root=repo, require=True)
    env["INCLUDE"] = ";".join(cc_wrap.winepath_w(p) for p in roots)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.unlink(missing_ok=True)
    command = ["wine", str(cl), *job.flags, f"/Fo{cc_wrap.winepath_w(out)}",
               cc_wrap.winepath_w(tree / job.source)]
    import subprocess
    completed = subprocess.run(command, cwd=out.parent, env=env, stdin=subprocess.DEVNULL,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               timeout=float(os.environ.get("HOMM3_CL_TIMEOUT", "300")))
    log = completed.stdout.decode("latin-1", "replace")
    out.with_suffix(".log").write_text(log)
    return completed.returncode == 0 and out.is_file(), log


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


def run(repo: Path, result: Result, verify_dir: Path, units: list[str] | None = None,
        jobs: int = 4, allow_during_landing: bool = False) -> int:
    repo = repo.resolve()
    selected = jobs_for(repo, result, units)
    if not units and landing_in_progress(repo) and not allow_during_landing:
        print("[clean] verify: a landing holds the repository lock; a full-tree compile "
              "waits for it (`homm3 land --status`). Retry later, or pass --unit.",
              file=sys.stderr)
        return 2
    root = _verify_dir(repo, verify_dir)
    from homm3.core import cc_wrap
    cc_wrap.ensure_wineserver()
    tasks = []
    for job in selected:
        for side, tree in (("matching", repo), ("clean", result.out_root)):
            tasks.append((job, side, tree, root / job.image / side / f"{job.unit}.obj"))
    print(f"[clean] verify: {len(selected)} units, {len(tasks)} VC6 compiles into {root}",
          flush=True)
    failed: list[tuple] = []
    done = 0
    with ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
        futures = {pool.submit(_compile, repo, tree, job, out): (job, side, tree, out)
                   for job, side, tree, out in tasks}
        for future in as_completed(futures):
            done += 1
            ok, _log = future.result()
            if not ok:
                failed.append(futures[future])
            if done % 50 == 0:
                print(f"[clean] verify: {done}/{len(tasks)} compiled", flush=True)
    # VC6 under Wine fails silently under load: retry failures one at a time.
    still: list[tuple] = []
    for job, side, tree, out in failed:
        ok, _log = _compile(repo, tree, job, out)
        if not ok:
            still.append((job, side, out))
    rows = []
    counts = {"identical": 0, "equivalent": 0, "different": 0, "not compiled": 0}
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
        script = result.out_root / "src/heroes3.rc"
        try:
            compile_resources(script, root / "game" / "heroes3.res")
            rows.append(("game", "resources", "src/heroes3.rc", "identical",
                         "every payload equals retail"))
            counts["identical"] += 1
        except (ValueError, OSError) as error:
            rows.append(("game", "resources", "src/heroes3.rc", "different",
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
    return 0 if counts["different"] == 0 and counts["not compiled"] == 0 else 1


# --------------------------------------------------------------------------
# Clang parse (complement): each unit must parse from the generated tree
# whenever it parses from the matching tree, with the project's clang options.
# --------------------------------------------------------------------------

# Units whose matching source carries a `#ifdef __clang__` arm only so Clang
# accepts what VC6 does; the generated tree keeps the VC6 arm, so Clang
# rejects it there. Each entry must still fail, or the table is stale.
EXPECTED_CLANG_FAILURES = {
    "src/csprite.cpp": "CSprite::ResetPalette passes a temporary TPalette16 to a "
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
            "/clang:-fsyntax-only", "/clang:-ferror-limit=5", str(tree / job.source)]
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
