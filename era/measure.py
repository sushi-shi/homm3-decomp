"""Measure a built ERA checkout before or after a rules migration.

The compiled measurements are direct x86 calls and tail jumps from game
objects to the Era namespace. They exclude virtual and indirect calls,
inlined code, C++ unwind handlers, template instantiations and calls
within era*.cpp. They count sites in the Ninja link inputs,
including any eliminated by the linker. Use the same compiler both times.
"""
import argparse
from bisect import bisect_right
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
import struct
import subprocess

import archive_pack as pack
import schema

ROOT = Path(__file__).resolve().parents[1]


def label(name):
    """Readable MSVC function names. Keep the decorated name for identity."""
    path = name.split("@@", 1)[0].split("@")
    leaf = path.pop(0).lstrip("?")
    if name.startswith(("??0", "??1")):
        owner = leaf[1:]
        path.insert(0, owner)
        leaf = ("~" if name.startswith("??1") else "") + owner
    return "::".join([*reversed(path), leaf])


def era_symbol(name):
    # A template such as std::vector<Era::Picture> also contains @Era@@.
    qualified = name.partition("@@")[0]
    return name.startswith("?") and "?$" not in qualified and qualified.endswith("@Era")


def transfers(path):
    """Read i386 COFF symbols and REL32 relocations on call and jump instructions."""
    data = path.read_bytes()
    machine, count, _, symbols, total, optional, _ = struct.unpack_from("<HHIIIHH", data)
    if machine != 0x14C or optional:
        raise ValueError(f"{path} is not a Win32 object")
    strings = symbols + 18 * total
    functions = defaultdict(list)
    targets = {}
    i = 0
    while i < total:
        raw, value, section, kind, _, aux = struct.unpack_from("<8sIhHBB", data, symbols + i * 18)
        if raw[:4] == b"\0" * 4:
            start = strings + struct.unpack_from("<I", raw, 4)[0]
            raw = data[start:data.index(b"\0", start)]
        name = raw.rstrip(b"\0").decode("ascii", "replace")
        if section > 0 and kind == 0x20:
            functions[section].append((value, name))
        if era_symbol(name):
            targets[i] = name
        i += 1 + aux
    for index in range(count):
        size, start, relocs, _, n, _, flags = struct.unpack_from("<IIIIHHI", data, 20 + 40 * index + 16)
        # VC6 emits exception cleanup thunks without a function symbol here.
        if not flags & 0x20 or data[20 + 40 * index:28 + 40 * index] == b".text$x\0":
            continue
        owners = sorted(functions[index + 1])
        offsets = [offset for offset, _ in owners]
        for j in range(n):
            pos, target, kind = struct.unpack_from("<IIH", data, relocs + j * 10)
            if kind != 0x14 or target not in targets or not 1 <= pos <= size - 4:
                continue
            if data[start + pos - 1] not in (0xE8, 0xE9):
                continue
            owner = bisect_right(offsets, pos - 1) - 1
            name = owners[owner][1] if owner >= 0 else "<unknown>"
            if not era_symbol(name):
                yield name, targets[target]


def measure(root, build):
    objects = build / "src/Game/CMakeFiles/Heroes3.dir"
    if not (build / "src/Game/H3ERA.EXE").is_file() or not objects.is_dir():
        raise ValueError(f"Build Heroes3 in {build} first")
    calls = Counter()
    files = Counter()
    destinations = Counter()
    sites = Counter()
    # Do not count orphaned objects from a previous build.
    manifest = (build / "build.ninja").read_text()
    inputs = next(line for line in manifest.splitlines() if line.startswith("build src/Game/H3ERA.EXE:"))
    native = []
    for item in inputs.partition(" |")[0].split():
        if not item.endswith(".cpp.obj"):
            continue
        path = build / item
        name = path.relative_to(objects).as_posix().removesuffix(".obj")
        source = "src/" + name[3:] if name.startswith("__/") else "src/Game/" + name
        if path.name.startswith("era"):
            native.append(root / source)
            continue
        for caller, callee in transfers(path):
            calls[label(caller)] += 1
            files[source] += 1
            destinations[callee] += 1
            sites[source, caller, callee] += 1
    if not calls:
        raise ValueError("No direct calls into ERA in the supplied objects")
    scripts = root / "era/scripts"
    modules = []
    libraries = []
    for path in sorted(scripts.glob("*.luau")):
        if path.stem == "api":
            continue
        data = path.read_bytes()
        (libraries if b"--@library" in data.splitlines()[:3] else modules).append(path)
    fields = (root / "era/state.h").read_text()
    keys = re.search(r"enum Field\s*\{(.*?)\bLastField\s*\}", fields, re.S)[1]
    metrics = {
        "game_files_calling_era": len(files),
        "direct_calls_and_jumps": calls.total(),
        "distinct_targets": len(destinations),
        "do_combat_calls": calls["advManager::DoCombat"],
        "era_cpp_files": len(native),
        "era_cpp_lines": sum(len(p.read_bytes().splitlines()) for p in native),
        "luau_modules": len(modules),
        "luau_libraries": len(libraries),
        "luau_lines_excluding_sdk": sum(len(p.read_bytes().splitlines()) for p in modules + libraries),
        "typed_events": len(schema.events),
        "typed_records": len(schema.records),
        "handler_declarations": sum(len(pack.ENTRY.findall(p.read_bytes())) for p in modules),
        "saved_field_ids": sum(bool(item.strip()) for item in keys.split(",")),
    }
    return {"metrics": metrics, "callers": dict(calls.most_common()), "files": dict(files.most_common()),
            "targets": dict(destinations.most_common()),
            "sites": [{"file": source, "caller": caller, "target": callee, "count": count}
                      for (source, caller, callee), count in sorted(sites.items())]}


def site_changes(before, after):
    """Compare by object owner and the full two symbols, including overloads."""
    def rows(report):
        return {(r["file"], r["caller"], r["target"]): r["count"] for r in report["sites"]}

    original, candidate = rows(before), rows(after)
    for site in sorted(original.keys() | candidate.keys()):
        old, new = original.get(site, 0), candidate.get(site, 0)
        if old != new:
            yield {"file": site[0], "caller": site[1], "target": site[2], "before": old, "after": new}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / "build")
    parser.add_argument("--json", type=Path)
    parser.add_argument("--baseline", type=Path)
    options = parser.parse_args()
    cache = (options.build / "CMakeCache.txt").read_text()
    checkout = re.search(r"^CMAKE_HOME_DIRECTORY:INTERNAL=(.*)$", cache, re.M)
    if not checkout or Path(checkout[1]).resolve() != ROOT:
        parser.error("Run era/measure.py from the same checkout that built the game")
    result = measure(ROOT, options.build)
    result["revision"] = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    previous = json.loads(options.baseline.read_text()) if options.baseline else {}
    if "sites" in previous:
        result["baseline"] = previous.get("revision")
        result["changes"] = list(site_changes(previous, result))
    if options.json:
        options.json.parent.mkdir(parents=True, exist_ok=True)
        options.json.write_text(json.dumps(result, indent=2) + "\n")
    baseline = previous.get("metrics", {})
    for key, value in result["metrics"].items():
        difference = f" ({value - baseline[key]:+d})" if key in baseline else ""
        print(f"{key:32} {value:7}{difference}")
    if "changes" in result:
        removed = sum(max(0, c["before"] - c["after"]) for c in result["changes"])
        added = sum(max(0, c["after"] - c["before"]) for c in result["changes"])
        print(f"Direct calls and jumps by file, caller and target: {removed} removed, {added} added")
    print("\nMost frequent callers")
    for caller, count in list(result["callers"].items())[:12]:
        print(f"{count:7} {caller}")


if __name__ == "__main__":
    main()
