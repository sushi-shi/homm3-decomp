"""Does the game refuse to start when its scripts cannot run, and start otherwise?

It must tell of files that do not fit in a message box and end with exit code 2. Needs a
build of EraOracle and what era/tests/oracle/README.md lists."""
import re
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE / "oracle"))
import oracle
import sandbox

GAME = ROOT / "build/src/Game"
WORK = ROOT / "build/startup"


def replaced(data, old, new):
    if old not in data:
        raise SystemExit(f"the schema {old!r} is not where this test changes it")
    return data.replace(old, new)


def main():
    exe, dll, pack = GAME / "H3ERA.EXE", GAME / "EraLuau.dll", GAME / "era.pack"
    oracle.same_build(exe, dll, pack)
    shutil.rmtree(WORK, ignore_errors=True)
    WORK.mkdir(parents=True)
    watch = WORK / "watch.exe"
    gcc, *libraries = oracle.compiler()
    subprocess.run([gcc, "-O1", "-Wall", "-static-libgcc", "-o", str(watch), str(HERE / "startup.c"),
                    *libraries], check=True)

    scenario = oracle.read_scenario(HERE / "oracle/pictures/screens-released.txt")
    modules = "".join(f"{name} {value}".strip() + "\n" for name, value in scenario.modules.items()).encode()
    schema = int(re.search(rb"H3ERA-SCHEMA:(\d+)", exe.read_bytes())[1])
    dll, pack = dll.read_bytes(), pack.read_bytes()
    other_dll = replaced(dll, schema.to_bytes(4, "little"), (schema ^ 1).to_bytes(4, "little"))
    other_pack = replaced(pack, b"ERA-LUAU-1 %d\n" % schema, b"ERA-LUAU-1 %d\n" % (schema ^ 1))
    good = True
    for number, (title, starts, cfg, engine, scripts) in enumerate((
            ("all of one build", True, modules, dll, pack),
            ("a pack of another build", False, modules, dll, other_pack),
            ("an engine of another build", False, modules, other_dll, pack),
            ("no engine", False, modules, None, pack),
            ("no pack", False, modules, dll, None),
            ("no module in era.cfg", True, b"", dll, pack),
            ("no module in era.cfg, a pack of another build", False, b"", dll, other_pack),
            ("no era.cfg", True, None, dll, pack))):
        out = WORK / str(number)
        out.mkdir()
        files = {"H3ERA.EXE": exe, "watch.exe": watch}
        for name, data in ("EraLuau.dll", engine), ("era.pack", scripts), ("era.cfg", cfg):
            if data is not None:
                (out / name).write_bytes(data)
                files[name] = out / name
        sandbox.run(out, files, exe="watch.exe", arguments=("H3ERA.EXE", "120"))
        said = (out / "stdout.txt").read_text("cp1252", "replace").strip()
        fits = ("started: " in said and "message box" not in said if starts else
                'message box "ERA startup error"' in said and said.endswith("exit code 2") and "started: " not in said)
        good = good and fits
        print(f"{'ok  ' if fits else 'FAIL'} {title}: {'starts' if starts else 'refuses to start'}"
              + ("" if fits else f"\n{said}"), flush=True)
    raise SystemExit(0 if good else 1)


if __name__ == "__main__":
    main()
