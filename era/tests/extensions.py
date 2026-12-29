"""Run native game checks with additional strict Luau listeners in private packs."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
INTEGRATION = ROOT / "build/integration"
GROUPS = ("reward_order", "visit_order", "landmark_order", "turn_order", "weekly_muster", "strike_order", "hero_order",
          "generation_order", "commander_order", "screen_order", "march_reserve")


def stage(work):
    for name in ("EraIntegration.exe", "EraIntegration.map", "EraLuau.dll"):
        source = INTEGRATION / name
        with source.open("rb") as file:
            header = file.read(8192)
        if source.suffix == ".map":
            valid = re.search(rb"(?im)^\s*[a-f0-9]{4}:[a-f0-9]{8}\s", header)
        else:
            valid = header.startswith(b"MZ")
        if not valid:
            raise ValueError(f"invalid build artifact {source}")
        shutil.copy2(source, work / name)

    # Like the normal driver, children read ..\..\Tables from groups\NAME.
    tables = (INTEGRATION / "Tables").resolve(strict=True)
    for name in ("crtraits.txt", "objnames.txt", "sptraits.txt", "walls.txt"):
        source = tables / name
        if not source.is_file() or not source.stat().st_size:
            raise ValueError(f"missing or empty {source}, stage the tables with era/tests/traits.py")
    try:
        (work / "Tables").symlink_to(tables, target_is_directory=True)
    except (OSError, NotImplementedError):
        shutil.copytree(tables, work / "Tables")


def run(group, args, work):
    stage(work)
    pack = work / "era.pack"
    examples = {"weekly_muster": "muster", "march_reserve": "screens"}
    folder = ROOT / ("era/examples/" + examples[group] if group in examples else "era/tests/extensions/" + group)
    command = [sys.executable, "-B", ROOT / "era/archive_pack.py", "--analyzer", args.analyzer,
               "--add", folder, "--output", pack]
    if args.exports:
        command.extend(["--exports", args.exports])
    subprocess.run(command, check=True, timeout=600)
    with pack.open("rb") as file:
        if not re.fullmatch(rb"ERA-LUAU-1 [0-9]+\n", file.readline(64)):
            raise ValueError(f"invalid package header in {pack}")

    # prepare() loads the creature tables before testProfile selects the
    # group's modules. A missing era.cfg means Complete, with no Commander
    # rows in CRTRAITS, even when the extension later requests them.
    (work / "era.cfg").touch()
    env = os.environ.copy()
    env.pop("H3ERA_PROFILE", None)
    resources = env.get("H3ERA_RESOURCES", "")
    if args.wine and resources.startswith("/"):
        env["H3ERA_RESOURCES"] = "Z:" + resources.replace("/", "\\")
    command = (["wine"] if args.wine else []) + [work / "EraIntegration.exe", group]
    result = subprocess.run(command, cwd=work, env=env, timeout=180, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    print(result.stdout, end="")
    log = work / "groups" / group / "run.log"
    child = log.read_text(encoding="cp1252", errors="replace") if log.is_file() else ""
    # Match the child's own result against the driver's shared counts. Setup
    # and profile checks alone cannot prove the extension was exercised.
    total = re.findall(r"^([1-9]\d*)/\1 game checks passed in 1 groups$", result.stdout, re.M)
    actual = re.findall(r"^([1-9]\d*) extension checks$", child, re.M)
    if (result.returncode or len(total) != 1 or len(actual) != 1 or int(actual[0]) > int(total[0])
            or f"{total[0]}/{total[0]} checks of {group} passed" not in child.splitlines()):
        raise ValueError(f"{group} failed or returned invalid counts (exit {result.returncode})\n"
                         + (child or f"missing or empty {log}"))
    print(f"{group} passed {actual[0]} extension checks")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--only", choices=GROUPS, help="run just this extension group")
    parser.add_argument("--analyzer", default="luau-analyze")
    parser.add_argument("--exports", help="native EraExports, discovered by archive_pack.py when omitted")
    parser.add_argument("--wine", action="store_true", help="use Wine for the copied Windows executable")
    args = parser.parse_args()
    for group in ([args.only] if args.only else GROUPS):
        print(f"Testing {group}", flush=True)
        try:
            with tempfile.TemporaryDirectory(dir=INTEGRATION, prefix="ext-") as temp:
                run(group, args, Path(temp))
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            raise SystemExit(f"{group}: {error}") from error


if __name__ == "__main__":
    main()
