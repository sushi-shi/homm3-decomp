"""Check the staged strict contracts with the same parser and analyzer as archive_pack.py."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def subscriber(view="NewGame", result="NewGameResult", setting="number", *, ranked=False, builtin=False):
    """The handler body must type-check even when the exported signature is wrong."""
    declaration = "--@builtin" if builtin else "--@setting 0"
    third = f", _setting: {setting}" if setting else ""
    target = "api.at(7, handler)" if ranked else "handler"
    return f'''--!strict
{declaration}
local api = require("./api")
-- return {{ onUnknown = never }}
local function handler(_e: api.{view}, _r: api.{result}{third})
    local _text = "onUnknown = nil"
    return
end
return {{ onNewGame = {target} }}
'''


def verify(analyzer, exports, work):
    source = work / "source"
    source.mkdir()
    shutil.copyfile(ROOT / "scripts/api.luau", source / "api.luau")
    candidate = source / "candidate.luau"
    builtin = source / "engine_visits.luau"
    builtin.write_text(subscriber(builtin=True), encoding="utf-8")
    (source / "support.luau").write_text("--!strict\n--@library\nreturn {value=1}\n", encoding="utf-8")
    package, profile = work / "era.pack", work / "era.cfg"
    command = [sys.executable, ROOT / "archive_pack.py", "--source", source,
               "--analyzer", analyzer, "--exports", exports, "--output", package, "--profile", profile]

    def run(reason=None):
        previous = (package.read_bytes(), profile.read_bytes()) if reason else None
        check = subprocess.run(command, capture_output=True, timeout=90, text=True, errors="replace")
        output = check.stdout + check.stderr
        if reason:
            assert check.returncode and reason in output, (reason, output)
            assert previous == (package.read_bytes(), profile.read_bytes()), "published a rejected pack"
        else:
            assert check.returncode == 0, output
            data = package.read_bytes()
            assert b"\nmod candidate 0 " in data and b"\nlib engine_visits 1 " in data
            assert b"\nlib support 1 " in data and b"\nmod engine_visits " not in data
            assert profile.read_text(encoding="utf-8").splitlines()[1:] == ["# candidate"]

    for ranked in (False, True):
        for setting in (None, "number"):
            candidate.write_text(subscriber(setting=setting, ranked=ranked), encoding="utf-8")
            run()
        for bad in (dict(view="Save"), dict(result="SaveResult"), dict(setting="string")):
            candidate.write_text(subscriber(**bad, ranked=ranked), encoding="utf-8")
            run("TypeError")

    candidate.write_text(subscriber(), encoding="utf-8")
    builtin.write_text(subscriber(view="Save", ranked=True, builtin=True), encoding="utf-8")
    run("TypeError")
    builtin.write_text(subscriber(builtin=True), encoding="utf-8")
    for body, reason in (
        ("return {onNewGame=nil, onNewGame=function() end}", "duplicate event onNewGame"),
        ("return {onNewGame=function() end, onUnknown=nil}", "unknown event onUnknown"),
        ("return {['onNewGame']=function() end}", "literal names"),
        ("if true then return {} end return {onNewGame=function() end}", "conditional module return"),
        ("--!nocheck\nreturn {onNewGame=function() end}", "requires strict mode"),
        ("--@builtin\nreturn {onNewGame=function() end}", "invalid builtin metadata"),
    ):
        candidate.write_text("--!strict\n" + body + "\n", encoding="utf-8")
        run(reason)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--analyzer", default="luau-analyze")
    parser.add_argument("--exports", required=True, help="path to native EraExports")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        verify(args.analyzer, args.exports, Path(directory))
    print("Strict bare, ranked and builtin exports checked, rejected packs preserved")
