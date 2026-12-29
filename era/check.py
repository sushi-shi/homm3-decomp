"""Run only explicitly selected ERA checks whose inputs have no prior success."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

import check_store
import pack
import rule_groups

HERE = Path(__file__).resolve().parent
BUILD = HERE.parent / "build"
GROUPS = {**rule_groups.GAME, **rule_groups.EXAMPLES}


TARGETS = {
    "pack": "strict Luau and native linking of the pack and its presets",
    "runtime": "pack plus native compiled rule tests",
    "windows": "pack plus the Windows runtime tests in Wine",
    "terms": "exact arithmetic comparisons",
    "contracts": "pack and authoring CLI cases",
    "store": "check reuse and invalidation with isolated test data",
    "bundle": "launcher packaging tests with synthetic files",
}


def python_case(store, args, name):
    tests = {
        "store": HERE / "tests/test_check_store.py",
        "contracts": HERE / "tests/rule_pack.py",
        "bundle": HERE.parent / "launcher/tests/test_bundle.py",
    }
    script = tests[name]
    inputs = {"test": script, "python": check_store.tool(sys.executable), "version": sys.version}
    command = [sys.executable, "-B", script]
    if name == "bundle":
        inputs["bundler"] = HERE.parent / "launcher/bundle.py"
    else:
        inputs.update({"store": HERE / "check_store.py", "packer": HERE / "pack.py",
                       "messages": HERE / "messages.py", "schema": HERE / "schema.py"})
    if name == "contracts":
        analyzer = executable(args.analyzer)
        linker = executable(args.runtime / "EraLink")
        inputs.update(check_store.runtime(linker))
        inputs.update({"examples": HERE / "examples/field_notes", "rules": pack.ROOT,
                       "bridge": HERE / "bridge.h", "api": HERE / "rule_api.h", "analyzer": check_store.tool(analyzer)})
        command.extend(["--analyzer", analyzer, "--linker", linker])
    store.check(name, ["python", "-B", script.name], inputs, lambda: execute(command))


def windows_runtime(store, args, package):
    wine = executable(args.wine)
    binary = args.dll.parent / "EraRuleTests.exe"
    inputs = {"wine": check_store.tool(wine), "runtime": args.dll, "test": binary, "pack": package}

    def run():
        with tempfile.TemporaryDirectory(prefix="era-vm-") as work:
            root = Path(work).resolve()
            (root / "era.pack").write_bytes(package)
            shutil.copyfile(binary, root / binary.name)
            shutil.copyfile(args.dll, root / "EraLuau.dll")
            execute([wine, binary.name, "era.pack"], cwd=root, env=windows(os.environ, args.prefix, root),
                    summary=r"[1-9]\d* compiled rule checks passed")
    store.check("windows", ["wine", "EraRuleTests.exe", "era.pack", "isolated-v1"], inputs, run)


def executable(name):
    command = shutil.which(name)
    if not command:
        raise ValueError(f"missing executable {name}")
    return Path(command).resolve()


def execute(argv, *, env=None, cwd=None, summary=None):
    action = subprocess.run(argv, cwd=cwd, env=env, text=True, errors="replace",
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
    print(action.stdout.rstrip(), flush=True)
    if action.returncode:
        raise ValueError(f"{Path(argv[0]).name} exited with {action.returncode}")
    if summary and not re.search(summary, action.stdout):
        raise ValueError(f"{Path(argv[0]).name} did not report completed checks")


def native(store, args, targets):
    env = dict(os.environ, LD_LIBRARY_PATH=str(args.runtime))
    if "terms" in targets:
        comparison = HERE / "tests/rule_terms.py"
        binary = args.runtime / "EraRuleTerms"
        inputs = {**check_store.runtime(binary), "comparison": comparison,
                  "python": check_store.tool(sys.executable), "version": sys.version}
        store.check("terms", ["python", "rule_terms.py", "EraRuleTerms"], inputs,
                    lambda: execute([sys.executable, comparison, binary], env=env,
                                    summary=r"[1-9]\d* exact arithmetic comparisons passed"))
    if not targets & {"pack", "runtime", "windows"}:
        return
    analyzer = executable(args.analyzer)
    linker = executable(args.runtime / "EraLink")
    with tempfile.TemporaryDirectory() as work:
        staging = Path(work)
        package, _ = pack.stage(staging, analyzer=analyzer, linker=linker, store=store)
        if "windows" in targets:
            windows_runtime(store, args, package)
        if "runtime" not in targets:
            return
        binary = args.runtime / "EraRuleTests"
        inputs = {**check_store.runtime(binary), "pack": package}
        store.check("runtime", ["EraRuleTests", "era.pack"], inputs,
                    lambda: execute([binary, staging / "era.pack"], env=env,
                                    summary=r"[1-9]\d* compiled rule checks passed"))


def windows(env, prefix, directory):
    # The game must never discover the user's real profile or optional
    # installation by accident. The scratch directory is on Wine's Z drive.
    env = dict(env)
    for name in list(env):
        if name.startswith(("H3ERA_", "ERA_", "WINE")):
            del env[name]
    env.update(WINEPREFIX=str(prefix), WINEDEBUG="-all",
               WINEDLLOVERRIDES="mscoree,mshtml=;winepulse.drv,winealsa.drv,wineoss.drv=d",
               H3ERA_RESOURCES="Z:" + str(directory / "resources").replace("/", "\\"),
               LC_ALL="C", TZ="UTC", ERA_JOBS="1")
    return env


def run_group(wine, args, group, package, tables, wog):
    with tempfile.TemporaryDirectory(prefix="era-group-") as work:
        root = Path(work).resolve()
        (root / "Tables").mkdir()
        for table in tables:
            (root / "Tables" / table.name).symlink_to(table)
        media = root / "resources/Mods/WoG/Data"
        media.mkdir(parents=True)
        if wog:
            (media / "hmm35wog.pac").symlink_to(wog)
            (root / "Tables/hmm35wog.pac").symlink_to(wog)
        # A symlink to the executable would find the pack beside the
        # original binary. Stage only the exact files in this group's key.
        shutil.copyfile(args.game / "EraIntegration.exe", root / "EraIntegration.exe")
        symbols = args.game / "EraIntegration.map"
        if symbols.is_file():
            (root / symbols.name).symlink_to(symbols)
        shutil.copyfile(args.dll, root / "EraLuau.dll")
        (root / "era.pack").write_bytes(package)
        execute([wine, "EraIntegration.exe", group], cwd=root,
                env=windows(os.environ, args.prefix, root),
                summary=r"([1-9]\d*)/\1 game checks passed in 1 groups?\s*$")


def games(store, args, names):
    wine = executable(args.wine)
    shared = {"wine": check_store.tool(wine), "game": args.game / "EraIntegration.exe",
              "dll": args.dll}
    if not (args.tables / "crtraits.txt").is_file():
        raise ValueError("stage the English game tables with era/tests/traits.py first")
    wog = args.tables / "hmm35wog.pac"
    if not wog.is_file():
        wog = None
    if wog:
        shared["WoG"] = wog
    tables = [p for p in sorted(args.tables.iterdir()) if p.is_file() and p != wog]
    base = pack.collect([pack.ROOT])
    examples = None
    for name in names:
        if name in rule_groups.EXAMPLES and examples is None:
            examples = pack.collect([pack.ROOT, HERE / "examples/field_notes", HERE / "examples/short_map"])
        method, features = GROUPS[name]
        sources = examples if name in rule_groups.EXAMPLES else base
        programs, modules, encounters = pack.focused(*sources, features.split())
        if not wog and any(m.get("media") == "wog" for m in modules.values()):
            raise ValueError(f"{name} needs hmm35wog.pac in {args.tables}")
        package = pack.bundle(programs, modules, encounters, {})
        sprites = name in ("rule_placement", "rule_camp_ai")
        visible = [p for p in tables if sprites or p.suffix.lower() != ".lod"]
        inputs = {**shared, "pack": package, "features": features, "method": method,
                  **{"Tables/" + file.name: file for file in visible}}
        store.check(name, ["wine", "EraIntegration.exe", name, "isolated-v1"], inputs,
                    lambda: run_group(wine, args, name, package, visible, wog))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("targets", nargs="*", metavar="TARGET",
                        help="one or more checks from --list, or the sets games and examples")
    parser.add_argument("--list", action="store_true", help="show checks and the features used by each group")
    parser.add_argument("--plan", action="store_true", help="show keys without running commands or writing receipts")
    parser.add_argument("--runtime", type=Path, default=BUILD / "runtime")
    parser.add_argument("--analyzer", default=BUILD / "checker/luau-analyze"
                        if (BUILD / "checker/luau-analyze").is_file() else "luau-analyze")
    parser.add_argument("--game", type=Path, default=BUILD / "integration", help="folder with EraIntegration.exe")
    parser.add_argument("--dll", type=Path, default=BUILD / "win32/EraLuau.dll")
    parser.add_argument("--tables", type=Path, default=BUILD / "integration/Tables")
    parser.add_argument("--prefix", type=Path, default=BUILD / "check-wine", help="dedicated Wine test prefix")
    parser.add_argument("--wine", default="wine")
    args = parser.parse_args()
    if args.list:
        for name, purpose in TARGETS.items():
            print(f"{name:22} {purpose}")
        for group, (_, names) in GROUPS.items():
            print(f"{group:22} {names}")
        return
    if not args.targets:
        parser.error("choose a target, or use --list")
    unknown = set(args.targets) - {"games", "examples"} - TARGETS.keys() - GROUPS.keys()
    if unknown:
        parser.error("unknown targets " + ", ".join(sorted(unknown)))
    for attr in ("game", "runtime", "dll", "tables", "prefix"):
        setattr(args, attr, getattr(args, attr).resolve())
    store = check_store.Store(plan=args.plan, report=check_store.report)
    try:
        for name in ("store", "bundle", "contracts"):
            if name in args.targets:
                python_case(store, args, name)
        native(store, args, set(args.targets))
        groups = [n for n in GROUPS if n in args.targets or
                  ("games" if n in rule_groups.GAME else "examples") in args.targets]
        if groups:
            games(store, args, groups)
    except (ValueError, KeyError, TypeError, OSError, subprocess.TimeoutExpired) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
