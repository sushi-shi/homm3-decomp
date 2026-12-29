"""Exercise both ERA battle bars with the game's input manager and DirectDraw surface.

Build EraOracle and prepare the oracle sandbox first. This tests the port without
changing the 800 x 600 original recordings. The screen is left as 1280 x 720 RGB565
in build/oracle/wide/NAME/wide.raw for inspection.
"""
from pathlib import Path
import tempfile

import oracle
import sandbox


def main():
    directory = oracle.WORK / "wide"
    directory.mkdir(exist_ok=True, parents=True)
    work = Path(tempfile.mkdtemp(dir=directory))
    print(f"Wide battle results in {work}", flush=True)
    program = oracle.WORK / "port"
    game = oracle.ROOT / "build/src/Game"
    files = {"Maps/Case.h3m": oracle.find_map("field"),
             "EraOracle.exe": program / "EraOracle.exe", "EraOracle.map": program / "EraOracle.map",
             "EraLuau.dll": game / "EraLuau.dll", "era.pack": game / "era.pack", "era.cfg": work / "era.cfg"}
    (work / "era.cfg").write_text("gem_settings 1\ngem_fixes 1\n")
    (work / "settings.txt").write_text(
        "scenario Case.h3m\nhuman 0\ndifficulty 1\nseed 2306\nrandom 0\n"
        # Manual start, then the oracle's autoCombatOn must finish both armies.
        "preferences 3 3 0 1 0 0 0 0 1 0 1 1 1 1 1 1 2\n")
    (work / "commands.txt").write_text(
        "pictures wide 1\ncase wide\nbegin\nwidecheck 1\nbattle 0 10\n"
        "widecheck 2\nbattle 0 10\nwidecheck 3\nbattle 0 10\n"
        "widecheck 4\nbattle 0 10\nwidecheck 0\nfinish\n")
    status = sandbox.run(work, files, exe="EraOracle.exe", wide=True)
    lines = (work / "records.txt").read_text("cp1251", errors="replace").splitlines()
    errors = [line for line in lines if line.startswith(("fail\t", "failed\t"))]
    for line in lines:
        if line.startswith(("fail\t", "failed\t", "wide\t")):
            print(line)
    outcomes = [line for line in lines if line.startswith("wide\t")]
    if status or errors or outcomes != [
            "wide\tqueue and spells", "wide\trematch", "wide\tqueue off", "wide\tno spellbook",
            "wide\ttactics", "wide\tguild", "wide\tclosed"]:
        raise SystemExit("Wide battle checks failed")
    if (work / "wide.raw").stat().st_size != 2 * 1280 * 720:
        raise SystemExit("The captured battle does not cover the wide display")


if __name__ == "__main__":
    main()
