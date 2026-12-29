"""Build a separate typed rule and verify failed edits keep both outputs."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ERA = Path(__file__).resolve().parents[1]
EXAMPLE = ERA / "examples/stones/field_study.luau"


def verify(temp, args):
    source, rules, common = (temp / name for name in ("source", "my rules", "helpers"))
    for folder in (source, rules, common):
        folder.mkdir()
    shutil.copyfile(ERA / "scripts/api.luau", source / "api.luau")
    shutil.copyfile(ERA / "scripts/es_advanced_stones.luau", source / "es_advanced_stones.luau")
    shutil.copyfile(ERA / "scripts/ids.luau", source / "ids.luau")
    example = rules / EXAMPLE.name
    shutil.copyfile(EXAMPLE, example)
    original = example.read_text(encoding="utf-8")
    (rules / "data.txt").write_text("ignored", encoding="utf-8")
    nested = rules / "nested"
    nested.mkdir()
    (nested / "ignored.luau").write_text("not a rule", encoding="utf-8")
    helper = common / "study_math.luau"
    helper.write_text("--!strict\n--@library\nreturn {base = 1}\n", encoding="utf-8")

    package = temp / "game/era.pack"
    profile = temp / "settings/era.example"
    command = [sys.executable, ERA / "archive_pack.py", "--source", source,
               "--analyzer", args.analyzer, "--exports", args.exports,
               "--output", package, "--profile", profile]

    def run(*folders, failure="", file=None, single=False):
        before = (package.read_bytes(), profile.read_bytes()) if failure else None
        check = subprocess.run(command + [word for path in folders for word in ("--add", path)],
                               capture_output=True, timeout=90, text=True, errors="replace")
        output = check.stdout + check.stderr
        if failure:
            assert check.returncode and failure in output, (failure, output)
            if file:
                assert str(file) in output, (file, output)
                if single:
                    headers = [line for line in output.splitlines() if file.name + "(" in line]
                    assert len(headers) == 1 and str(file) in headers[0], output
            assert before == (package.read_bytes(), profile.read_bytes()), "published a rejected edit"
        else:
            assert check.returncode == 0, output
        return package.read_bytes()

    base = run()
    first = run(rules, common)
    assert b"\nmod field_study 50 " in first and b"\nlib study_math " in first
    assert b"field_study" not in base and b"ignored" not in first
    assert profile.read_text(encoding="utf-8").splitlines()[1:] == ["# es_advanced_stones", "# field_study"]
    assert run(common, rules) == first
    example.write_text(original.replace("--@setting 50\n", ""), encoding="utf-8")
    assert b"\nmod field_study 1 " in run(rules)
    # Test the parser with literal text, a comment and an actual nested import.
    nested_import = original.replace("    local bonus", '    -- require("./missing")\n'
                                      '    local _sample = \'require("./absent")\'\n'
                                      '    local base = require("./study_math").base\n'
                                      '    local bonus').replace("visit.level - 1", "visit.level - base")
    example.write_text(nested_import, encoding="utf-8")
    assert run(rules, common) != first
    # An error in a source imported by the generated contracts should be
    # reported once, at the editable file in the user's directory.
    example.write_text(original.replace("    local bonus", "    local _error: string = 42\n    local bonus"),
                       encoding="utf-8")
    run(rules, common, failure="TypeError", file=example, single=True)
    wrong_type = original[:original.index("local function award")] + """\
local function award(event: api.Save, result: api.AdventureQueryResult)
    result.value = event.weekday
end
return { onAdventureQuery = award }
"""
    for bad, reason in (
        (original.replace("50", "oops"), "signed integer"),
        (original.replace("50", "50\n--@setting 20"), "signed integer"),
        (original.replace("50", "2147483648"), "setting out of range"),
        (original.replace("50", "1001"), "outside --@range"),
        (original.replace("--@range 0 1000", "--@range 5 1"), "increasing signed"),
        (original.replace("--@range 0 1000", "--@range 0 2147483648"), "increasing signed"),
        (original.replace("--@range 0 1000", "--@range 0 +1000"), "single --@range"),
        (original.replace("--@range 0 1000", "--@range 0 1000\n--@range 0 1000"), "single --@range"),
        (original.replace("--@setting 50", "--@library"), "single --@range"),
        (original.replace("--@setting 50", "--@builtin"), "invalid builtin metadata"),
        (original.replace("onAdventureQuery", "onUnmapped"), "unknown event onUnmapped"),
        (wrong_type, "TypeError"),
        (original.replace("local bonus =", "local bonus = )"), "line "),
        (original.replace('"./api"', '"../outside"'), "packed library"),
        (original.replace('"./api"', '"./es_advanced_stones"'), "packed library"),
        (original.replace('"./api"', '"./engine_turns"'), "packed library"),
        (original.replace('"./api"', '"./" .. "api"'), "literal library"),
        (original.replace("local api =", "local alias = require\nlocal api ="), "call require directly"),
        (nested_import.replace("./study_math", "./absent"), "packed library"),
    ):
        example.write_text(bad, encoding="utf-8")
        run(rules, common, failure=reason, file=example)
    example.write_text(original, encoding="utf-8")
    empty = temp / "empty"
    empty.mkdir()
    run(rules, empty, failure="no .luau files")
    run(rules, temp / "missing", failure="regular source directory")
    for stem, reason in (("bad-name", "valid module name"), ("api", "reserved module name"),
                         ("engine_turns", "reserved module name"), ("contracts", "valid module name"),
                         ("field_study", "duplicates"), ("es_advanced_stones", "duplicates")):
        copy = common / (stem + ".luau")
        copy.write_text(original, encoding="utf-8")
        run(rules, common, failure=reason, file=copy)
        copy.unlink()
    if sys.platform != "win32":
        link = rules / "link.luau"
        link.symlink_to(helper)
        run(rules, failure="regular source file", file=link)
        link.unlink()
        linked = temp / "linked"
        linked.symlink_to(rules, target_is_directory=True)
        run(linked, failure="regular source directory")
    assert run(rules, common) == first
    assert run() == base


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--analyzer", default="luau-analyze")
    parser.add_argument("--exports", required=True, help="path to native EraExports")
    with tempfile.TemporaryDirectory() as work:
        verify(Path(work), parser.parse_args())
    print("External rules, imports, diagnostics and atomic pack updates checked")
