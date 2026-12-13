"""Dreamcast line-table source files against each game unit's include closure.

`homm3 dreamcast includes` reads, for each Dreamcast compiland, the source
files its NB11 line table switches to: the module's own .cpp plus every
header whose inline or template code the module emitted or expanded. Those
headers were in the module's (transitive) include set, so the list is a lower
bound on the original translation unit's includes. It is compared with the
closure clang's preprocessor reports for the same game unit under its build
profile (`/showIncludes`, the VC6 header mirror and the unit's defines).

A header the Dreamcast module used that our unit never includes, directly or
transitively, is a lead: the original unit declared more ahead of its
functions (docs/vc6/handle-offsets.md), or the inline code lives elsewhere in
our tree. Our extra headers are not findings: the line table only records
headers that produced code. STLport files map to the VC6 library headers that
define the same templates; Dreamcast-only files (`DC_*`, `ResSw`, CE SDK) are
reported as platform. Retail builds decide; this is source-structure evidence
from an older RoE build.
"""
from __future__ import annotations

from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path, PureWindowsPath
import subprocess
import sys

SCHEMA = "homm3.dreamcast-includes.v1"

# STLport implementation files -> VC6 headers defining the same templates.
STLPORT = {
    "stl_vector.h": "vector", "stl_vector.c": "vector", "stl_bvector.h": "vector",
    "stl_string.h": "xstring", "stl_string.c": "xstring", "char_traits.h": "xstring",
    "stl_bitset.h": "bitset", "stl_bitset.c": "bitset",
    "stl_alloc.h": "xmemory", "stl_alloc.c": "xmemory", "stl_construct.h": "xmemory",
    "stl_uninitialized.h": "memory",
    "stl_algobase.h": "xutility", "stl_iterator_base.h": "xutility",
    "stl_iterator.h": "iterator", "stl_pair.h": "utility",
    "stl_algo.h": "algorithm", "stl_algo.c": "algorithm",
    "stl_heap.h": "algorithm", "stl_heap.c": "algorithm",
    "stl_deque.h": "deque", "stl_deque.c": "deque",
    "stl_tree.h": "xtree", "stl_tree.c": "xtree",
    "stl_set.h": "set", "stl_map.h": "map", "stl_list.h": "list", "stl_list.c": "list",
    "stl_function.h": "functional", "stl_limits.h": "limits", "stl_limits.c": "limits",
    "new": "new",
}
PLATFORM_PREFIXES = ("dc_", "ressw", "kfuncs", "stl_wince", "wavfile", "ds_")


def module_files(symbols) -> dict[str, list[str]]:
    """module stem -> line-table source files, in first-attribution order."""
    out: dict[str, list[str]] = {}
    for module, rows in symbols.source_lines.items():
        names: list[str] = []
        for source, _line, _address in rows:
            if source not in names:
                names.append(source)
        out[module.lower().removesuffix(".obj")] = names
    return out


def classify(source: str, module: str) -> tuple[str, str]:
    """(kind, comparison key) for one Dreamcast line-table file name."""
    name = PureWindowsPath(source).name.lower()
    if "stlport" in source.lower() or name in STLPORT:
        return ("library", STLPORT.get(name, name))
    if name.startswith(PLATFORM_PREFIXES) or "\\wce" in source.lower():
        return ("platform", name)
    stem, _, suffix = name.rpartition(".")
    if suffix in ("cpp", "c", "cxx"):
        return ("own" if stem == module else "source", name)
    return ("header", name)


def closure(arguments: list[str]) -> list[str]:
    """Every file clang's preprocessor opens for one compile command."""
    # Preprocess only: semantic errors elsewhere in a unit must not hide its
    # includes. Under /E clang writes the notes to stderr, the text to stdout.
    command = [a for a in arguments if a != "/c"]
    command[-1:-1] = ["/showIncludes", "/E", "--"]
    result = subprocess.run(command, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                            text=True, errors="replace")
    prefix = "Note: including file:"
    lines = result.stderr.splitlines()
    if result.returncode:
        errors = [line for line in lines if not line.startswith(prefix)]
        raise RuntimeError(errors[-1] if errors else f"clang exited {result.returncode}")
    return [line[len(prefix):].strip() for line in lines if line.startswith(prefix)]


def tree_headers(root: Path) -> dict[str, list[str]]:
    index: dict[str, list[str]] = defaultdict(list)
    for top in ("include", "src"):
        for path in sorted((root / top).rglob("*")):
            if path.suffix.lower() in (".h", ".hpp", ".inl", ".cpp", ".c") and path.is_file():
                index[path.name.lower()].append(str(path.relative_to(root)))
    return index


def compare(module: str, files: list[str], included: list[str] | None,
            headers: dict[str, list[str]]) -> dict:
    names = {Path(path).name.lower() for path in included or ()}
    rows = []
    for source in files:
        kind, key = classify(source, module)
        if kind in ("own", "platform"):
            status = kind
        elif included is None:
            status = "unchecked"
        elif key in names:
            status = "included"
        elif kind == "library":
            status = "missing-library"
        elif key in headers:
            status = "missing"
        else:
            status = "no-such-file"
        rows.append({"file": source, "kind": kind, "key": key, "status": status,
                     "tree": headers.get(key, [])})
    return {"module": module, "files": rows,
            "counts": {status: sum(r["status"] == status for r in rows)
                       for status in ("included", "missing", "missing-library",
                                      "no-such-file", "platform", "own", "unchecked")}}


def game_commands(root: Path, image: str | None = None):
    """unit -> compile command under the unit's profile, for one image."""
    import os
    from homm3.core import clang, compiler_profile, images
    from homm3.core.project import Project
    previous = os.environ.get(images.IMAGE_ENV)
    os.environ[images.IMAGE_ENV] = image or images.DEFAULT_IMAGE
    try:
        profiles = compiler_profile.Profiles(Project(root))
        if profiles.mirror is None:
            raise RuntimeError("VC6 header mirror unavailable; run `homm3 configure` first")
        compiler = clang.clang_bin() or "clang"
        rows = {}
        for unit in profiles.data.get("unit", []):
            source = root / unit["source"]
            if source.exists():
                rows[Path(unit["source"]).stem.lower()] = {
                    "file": str(source),
                    "arguments": [compiler, *profiles.for_source(source), "/c", str(source)]}
        return rows
    finally:
        if previous is None:
            os.environ.pop(images.IMAGE_ENV, None)
        else:
            os.environ[images.IMAGE_ENV] = previous


def includers(root: Path, headers: list[str], images: list[str], jobs: int) -> int:
    """Units of each image whose include closure reaches any of *headers*."""
    # A repository path names that file; a bare name matches any file of
    # that name (the editors have their own Army.h, Hero.h ...).
    paths = {str((root / h).resolve()) for h in headers if (root / h).is_file()}
    wanted = {Path(h).name.lower() for h in headers if not (root / h).is_file()}
    failed = 0
    for image in images:
        commands = game_commands(root, None if image == "game" else image)

        def one(item):
            unit, row = item
            try:
                return unit, closure(row["arguments"]), None
            except RuntimeError as exc:
                return unit, None, str(exc)

        with ThreadPoolExecutor(max_workers=max(1, min(jobs, 16))) as pool:
            results = list(pool.map(one, sorted(commands.items())))
        hits = [unit for unit, files, _error in results
                if files and (wanted & {Path(f).name.lower() for f in files}
                              or paths & {str(Path(f).resolve()) for f in files})]
        errors = [(unit, error) for unit, _files, error in results if error]
        failed += len(errors)
        print(f"{image}: {len(hits)} of {len(results)} units: {' '.join(hits)}")
        for unit, error in errors:
            print(f"{image}: {unit}: closure unavailable: {error}", file=sys.stderr)
    return 2 if failed else 0


def run(args) -> int:
    from homm3.core import common, inputs
    root = common.HOMM3_DIR
    if args.includers:
        return includers(root, args.includers, args.image or ["game", "h3maped", "h3ccmped"],
                         args.jobs)
    files = module_files(inputs.dreamcast_symbols())
    commands = game_commands(root)
    wanted = sorted(files)
    if args.unit:
        wanted = [u.lower() for u in args.unit]
        unknown = [u for u in wanted if u not in files]
        if unknown:
            print(f"homm3 dreamcast includes: no Dreamcast module {', '.join(unknown)}",
                  file=sys.stderr)
            return 2
    headers = tree_headers(root)
    errors = {}

    def one(module):
        row = commands.get(module)
        if row is None:
            return module, None
        try:
            return module, closure(row["arguments"])
        except RuntimeError as exc:
            errors[module] = str(exc)
            return module, None

    with ThreadPoolExecutor(max_workers=max(1, min(args.jobs, 16))) as pool:
        closures = dict(pool.map(one, wanted))
    reports = []
    for module in wanted:
        report = compare(module, files[module], closures[module], headers)
        report["unit"] = module if module in commands else None
        if module in errors:
            report["error"] = errors[module]
        reports.append(report)
    totals = defaultdict(int)
    for report in reports:
        for status, count in report["counts"].items():
            totals[status] += count
    payload = {"schema": SCHEMA, "summary": {
        "modules": len(reports), "units_checked": sum(r["unit"] is not None and "error" not in r
                                                       for r in reports),
        "files": dict(totals)}, "modules": reports}
    if args.json:
        json.dump(payload, sys.stdout, indent=2, sort_keys=True)
        print()
        return 0
    print("Dreamcast line-table files against our include closures "
          "(lower bound: headers that produced code)")
    print("  " + ", ".join(f"{k} {v}" for k, v in sorted(totals.items())))
    for report in reports:
        interesting = [r for r in report["files"]
                       if r["status"] in ("missing", "missing-library", "no-such-file", "unchecked")
                       or (args.verbose and r["status"] != "own")]
        if not interesting and not report.get("error") and report["unit"] is not None:
            continue
        unit = report["unit"] or "(no game unit)"
        print(f"{report['module']}.obj -> {unit}" + (f"  ERROR {report['error']}"
                                                    if report.get("error") else ""))
        for r in interesting:
            where = f"  [{', '.join(r['tree'])}]" if r["tree"] and r["status"] == "missing" else ""
            print(f"    {r['status']:<15} {r['file']}{where}")
    return 0


def add_parser(sub) -> None:
    parser = sub.add_parser(
        "includes", help="Dreamcast line-table headers against each unit's include closure")
    parser.add_argument("unit", nargs="*", help="game unit / Dreamcast module (default all)")
    parser.add_argument("--jobs", type=int, default=8, help="parallel preprocessor runs")
    parser.add_argument("--verbose", action="store_true", help="list included files too")
    parser.add_argument("--includers", action="append", metavar="HEADER",
                        help="instead list each image's units whose closure reaches HEADER (a "
                             "repository path, or a bare name for any file of that name) "
                             "(repeatable): the units a header edit must rebuild")
    parser.add_argument("--image", action="append", choices=("game", "h3maped", "h3ccmped"),
                        help="with --includers: images to scan (default all three)")
    parser.add_argument("--json", action="store_true", help="machine-readable output")
