"""Produce an objdiff report. Reading it is a separate, side-effect-free step."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def missing_objects(directory: Path, config: dict) -> list[str]:
    """Units of the objdiff project whose base or target object does not exist
    (a unit new to the manifest before its first compile or delink)."""
    missing = []
    for unit in config.get("units", []):
        paths = [unit.get(key) for key in ("base_path", "target_path")]
        if any(p and not (directory / p).is_file() for p in paths):
            missing.append(unit.get("name", "?"))
    return missing


def generate(directory: Path, *, run=subprocess.run) -> Path:
    """objdiff-cli's report of the project in `directory` (report.json there).

    A unit without its objects would fail the whole report, and with it every
    named-unit fast build; such units are left out of this report and named
    on stderr as not compared."""
    config_path = directory / "objdiff.json"
    config = json.loads(config_path.read_text()) if config_path.is_file() else {}
    missing = missing_objects(directory, config)
    if not missing:
        result = run(['objdiff-cli', 'report', 'generate', '-o', 'report.json'],
                     cwd=directory, capture_output=True, text=True)
    else:
        from homm3.match.status import fast_build_advice
        print(f"[report] {len(missing)} unit(s) have no comparison object yet and are "
              f"not compared: {', '.join(missing)} (compile them: "
              f"{fast_build_advice(missing)})", file=sys.stderr)
        absent = set(missing)
        units = []
        for unit in config["units"]:
            if unit.get("name") in absent:
                continue
            unit = dict(unit)
            for key in ("base_path", "target_path"):
                if unit.get(key):
                    unit[key] = str((directory / unit[key]).resolve())
            units.append(unit)
        with tempfile.TemporaryDirectory(dir=directory) as tmp:
            (Path(tmp) / "objdiff.json").write_text(json.dumps({**config, "units": units}))
            result = run(['objdiff-cli', 'report', 'generate', '-p', tmp,
                          '-o', str((directory / 'report.json').resolve())],
                         cwd=directory, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError('objdiff-cli report generate failed:\n' + result.stdout + result.stderr)
    return directory / 'report.json'
