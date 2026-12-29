"""Run or verify all four scenario sets for one build of the ERA port.

    python3 era/tests/oracle/baseline.py build/reference --run
    python3 era/tests/oracle/baseline.py build/candidate --run --compare ../reference/build/reference
"""
import argparse
from collections import Counter
import json
import os
import re
from pathlib import Path
import subprocess
import sys

import oracle
import outcomes


HERE = Path(__file__).resolve().parent
SUITES = {
    "cases": (HERE / "oracle.py", HERE / "cases"),
    "pictures": (HERE / "oracle.py", HERE / "pictures"),
    "banks": (HERE / "oracle.py", HERE / "banks"),
    "hotseat": (HERE.parent / "hotseat/hotseat.py", HERE.parent / "hotseat/cases"),
}


def scenarios(paths):
    """Include inherited cases. A file can itself be the source of a 'like' directive."""
    return {f"{path.stem} / {line.partition(' ')[2].strip()}"
            for path in paths for _, line in oracle.lines_of(path) if line.startswith("case ")}


def recordings(build):
    """The two observers store separate originals, even for the same map name."""
    if not build:
        return dict.fromkeys(SUITES)
    paths = {}
    for kind in ("oracle", "hotseat"):
        runs = build.resolve() / kind / "runs"
        if not runs.is_dir():
            raise ValueError(f"{runs}: missing original recordings directory")
        paths[kind] = str(runs)
    return {name: dict(os.environ, ERA_ORACLE_RECORDINGS=paths["hotseat" if name == "hotseat" else "oracle"])
            for name in SUITES}


def binaries(suite):
    build = oracle.ROOT / "build"
    kind = "hotseat" if suite == "hotseat" else "oracle"
    return {p.name: oracle.file_hash(p) for p in (build / kind / "port/EraOracle.exe",
                                                 build / "src/Game/EraLuau.dll",
                                                 build / "src/Game/era.pack")}


def check_frames(title, row, data):
    """The per-frame evidence belongs to the same ordered pictures as the stored outcome."""
    counts = row["pictures"]
    if counts.get("invalid") or counts.get("empty"):
        raise ValueError(f"{title}: damaged or empty picture")
    frames = row.get("frames", [])
    if Counter(frame["verdict"] for frame in frames) != counts:
        raise ValueError(f"{title}: picture counts disagree with frame details")
    shown = json.loads(data)["pictures"]
    if len(shown) != len(frames):
        raise ValueError(f"{title}: frame count differs from outcome")
    for frame, (name, value) in zip(frames, shown):
        verdict = frame["verdict"]
        if verdict in ("accepted", "alike", "undefined") and not frame["details"].strip():
            raise ValueError(f"{title}: missing reason for {name} ({verdict})")
        expected = "shown" if verdict in ("equal", "accepted", "alike", "undefined") else verdict
        # A differing image in the port includes the digest of its pixels.
        if expected in ("differs", "only in the port"):
            matches = re.fullmatch(expected + " [0-9a-f]{64}", value)
        else:
            matches = expected == value
        if frame["name"] != name or not matches:
            raise ValueError(f"{title}: picture evidence differs from outcome for {name}")


def check(directory, paths, report, identity, *, candidate=False):
    """Reject partial, stale or mixed evidence even if every reported case passed."""
    if report.get("sha256") != identity or report["stored"]:
        raise ValueError("the recordings are not from this build")
    if report["filter"] or report["files"] != len(paths) or report["files_checked"] != len(paths):
        raise ValueError("incomplete or filtered scenario set")
    if report.get("inputs") != oracle.case_inputs(paths):
        raise ValueError("the scenario commands have changed since this run")
    if report["other_checks"]:
        raise ValueError(f"failed setup or script checks: {list(report['other_checks'])[:5]}")
    cases = report["cases"]
    changed = scenarios(paths) ^ cases.keys()
    if not cases or changed:
        raise ValueError(f"empty or different case list: {sorted(changed)[:5]}")
    counts = Counter()
    pictures = Counter()
    for title, row in cases.items():
        if row.get("errors"):
            raise ValueError(f"{title}: {row['errors'][0]}")
        if row["result"] != "agree" and not (candidate and row["result"] == "differ"):
            raise ValueError(f"{title}: {row.get('first', row['result'])}")
        if not row.get("outcome"):
            raise ValueError(f"{title}: missing outcome, rerun with --outcomes")
        data = outcomes.load(directory / "outcomes", row["outcome"]["result"])
        check_frames(title, row, data)
        pictures.update(row["pictures"])
        counts["cases"] += 1
        counts["agreement_with_era"] += row["result"] == "agree"
        for key in ("draws", "dialogs", "actions", "values_changed"):
            counts[key] += row[key]
        for key in ("known", "accepted"):
            counts[key] += sum(row[key].values())
    if not candidate and not report["success"]:
        raise ValueError("the reference did not pass")
    return {"files": len(paths), **counts, "pictures": dict(pictures), "sha256": identity}


def reference(folder):
    """Check all four reports before playing a single candidate case."""
    summary = json.loads((folder / "summary.json").read_text(encoding="utf-8"))
    suites = summary["suites"]
    if not summary["success"] or set(suites) != set(SUITES) or "reference" in summary:
        raise ValueError(f"{folder}: expected a complete passing reference")
    shared = {}
    for name, (_, inputs) in SUITES.items():
        directory = folder / name
        file = directory / "results.json"
        saved = suites[name]
        if oracle.file_hash(file) != saved["report"]:
            raise ValueError(f"{file}: the reference report changed")
        record = check(directory, sorted(inputs.glob("*.txt")),
                       json.loads(file.read_text(encoding="utf-8")), saved["sha256"])
        if {**record, "report": saved["report"]} != saved:
            raise ValueError(f"{file}: inconsistent reference counts")
        for binary in ("EraLuau.dll", "era.pack", "EraOracle.exe"):
            value = record["sha256"][binary]
            # The hot seat executable changes the human players on the map.
            if name == "hotseat" and binary == "EraOracle.exe":
                continue
            if shared.setdefault(binary, value) != value:
                raise ValueError(f"{file}: mixed versions of {binary}")
    return oracle.file_hash(folder / "summary.json")


def verify(args):
    passed = True
    evidence = {}
    if args.changes:
        if not args.compare or not args.changes.is_dir():
            raise ValueError("--changes needs a directory and --compare")
        unused = {p.stem for p in args.changes.glob("*.json")} - SUITES.keys()
        if unused:
            raise ValueError(f"unknown change sets: {sorted(unused)}")
    if args.compare and args.compare.resolve() == args.directory.resolve():
        raise ValueError("the candidate and the reference must be separate")
    if args.recordings_from and not args.run:
        raise ValueError("--recordings-from requires --run")
    environments = recordings(args.recordings_from)
    frozen = reference(args.compare) if args.compare else None
    if frozen and args.summary and args.compare.resolve() in args.summary.resolve().parents:
        raise ValueError("the candidate summary would overwrite reference data")
    for name, (runner, folder) in SUITES.items():
        directory = args.directory / name
        paths = sorted(folder.glob("*.txt"))
        file = directory / "results.json"
        if args.run:
            previous = file.stat() if file.exists() else None
            directory.mkdir(parents=True, exist_ok=True)
            print(f"Playing {name} in sequence, log in {directory / 'run.log'}", flush=True)
            # Each suite may finish with differences. Still check all the others.
            with (directory / "run.log").open("w") as log:
                done = subprocess.run([sys.executable, "-u", str(runner), "--jobs", str(args.jobs),
                                       "--outcomes", "--report", str(directory), *map(str, paths)],
                                      stdout=log, stderr=subprocess.STDOUT, env=environments[name])
        try:
            if args.run and previous and previous == file.stat():
                raise ValueError("no new report, see run.log")
            report = json.loads(file.read_text(encoding="utf-8"))
            if args.run and done.returncode != (0 if report["success"] else 1):
                raise ValueError(f"runner returned {done.returncode}, see {directory / 'run.log'}")
            record = check(directory, paths, report, binaries(name), candidate=args.compare is not None)
            print(f"{name}: {record['cases']} complete, {record['agreement_with_era']} agree with ERA, "
                  f"{record['known']} known and {record['accepted']} accepted differences", flush=True)
            if args.compare:
                changes = args.changes / (name + ".json") if args.changes else None
                with (directory / "outcome-audit.jsonl").open("w", encoding="utf-8") as audit:
                    if not outcomes.compare(args.compare / name, directory,
                                            changes if changes and changes.is_file() else None, audit=audit):
                        passed = False
            evidence[name] = {**record, "report": oracle.file_hash(file)}
        except (OSError, KeyError, ValueError, EOFError) as error:
            print(f"{name}: {error}", file=sys.stderr)
            passed = False
    if passed:
        print(f"{sum(s['cases'] for s in evidence.values())} verified outcomes across {len(evidence)} suites")
    if args.summary:
        result = {"success": passed, "suites": evidence}
        if frozen:
            result["reference"] = frozen
        args.summary.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    return passed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--run", action="store_true", help="run both games first")
    parser.add_argument("--jobs", type=int, default=1, help="scenario files to play concurrently within each suite")
    parser.add_argument("--recordings-from", type=Path, metavar="BUILD",
                        help="read matching originals from BUILD/oracle/runs and BUILD/hotseat/runs")
    parser.add_argument("--compare", type=Path, help="directory with the frozen reference reports")
    parser.add_argument("--summary", type=Path, help="write the verdict and the identities of the checked reports")
    parser.add_argument("--changes", type=Path, help="per-suite outcomes.py changes, e.g. cases.json")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    if args.jobs != 1 and not args.run:
        parser.error("--jobs requires --run")
    try:
        if not verify(args):
            raise SystemExit(1)
    except (ValueError, KeyError, OSError, EOFError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
