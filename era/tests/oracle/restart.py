"""Accept the language picker's restart in a temporary profile, including a private Wine registry."""
from pathlib import Path
import tempfile

import oracle
import sandbox


def main():
    menu = oracle.read_scenario(oracle.HERE / "pictures/menu-change.txt")
    program = oracle.WORK / "port"
    files = {"EraOracle.exe": program / "EraOracle.exe", "EraOracle.map": program / "EraOracle.map",
             "EraLuau.dll": oracle.ROOT / "build/src/Game/EraLuau.dll", "era.pack": menu.pack}
    oracle.same_build(files["EraOracle.exe"], files["EraLuau.dll"], menu.pack)
    with tempfile.TemporaryDirectory(prefix="restart-", dir=oracle.WORK) as scratch:
        work = Path(scratch)
        profile = work / "profile"
        profile.mkdir()
        (profile / "era.cfg").write_text("".join(
            f"{name} {value or oracle.default_setting(name)}\n" for name, value in menu.modules.items()))
        # The recorder reads numeric button IDs. Replace the second
        # answer before the regular settings writer serializes them.
        confirm = next(case for case in menu.cases if case.name == oracle.START)
        confirm.answers[:] = [str(oracle.BUTTONS["yes"])] * 2
        settings = oracle.settings_of(menu, oracle.Side(work, "the port", "start"))
        (work / "settings.txt").write_text("restart 1\n" + "\n".join(settings) + "\n")
        code = sandbox.run(work, files, exe="EraOracle.exe")
        log = work / "launches.txt"
        launches = [line.split() for line in log.read_text().splitlines()] if log.is_file() else []
        if (code or len(launches) != 2 or any(len(row) != 3 for row in launches)
                or launches[0][0] == launches[1][0] or launches[0][1] != "en"
                or launches[1][1:] != ["es", "1252"] or (profile / "playing.lock").exists()):
            records = work / "records.txt"
            last = records.read_text("cp1251", errors="replace")[-512:] if records.is_file() else ""
            raise SystemExit(f"restart failed, exit {code}, launches {launches}\n{last}")
    print("ok   the restarted game opened the same profile in Spanish and shut down cleanly")


if __name__ == "__main__":
    main()
