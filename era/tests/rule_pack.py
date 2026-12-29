"""Exercise the author-facing CLI, the strict analyzer and the compiled rule linker."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ERA = Path(__file__).resolve().parents[1]
EXAMPLE = ERA / "examples/field_notes"
sys.path.insert(0, str(ERA))
import messages


def require(condition, reason):
    if not condition:
        raise AssertionError(reason)


def text_contracts():
    original = messages.compile_text("Spend {gold:int} gold to learn {spell}?")
    rewrite = messages.compile_text("{{{spell}}}\nLearn {spell} for {gold:int} gold?")
    require(original["fields"] == rewrite["fields"] == ["gold:int", "spell"],
            "a wording change altered the native signature")
    def contract(phrase):
        return messages.headers({"lesson": {"messages": {"offer": phrase}}})

    require(contract(original) == contract(rewrite), "wording change would rebuild native calls")
    require(contract(original) != contract(messages.compile_text("{cost:int} for {spell}")),
            "renamed argument kept its old contract")
    values = ["1250", "Magic Arrow"]
    rendered = "".join(values[p] if isinstance(p, int) else p or "\n" for p in rewrite["pieces"])
    require(rendered == "{Magic Arrow}\nLearn Magic Arrow for 1250 gold?", "literal braces or reordering")
    for value in ("", " ", "{0}", "{spell", "{hero.name}", "{count:float}", "{who} {who:int}", "{a!r}"):
        try:
            messages.compile_text(value)
        except ValueError:
            continue
        raise AssertionError(f"accepted invalid message {value!r}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--analyzer", default="luau-analyze")
    parser.add_argument("--linker", type=Path, default=ERA.parent / "build/runtime/EraLink")
    args = parser.parse_args()
    linker = args.linker.resolve()
    text_contracts()
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        mod = root / "notes"
        shutil.copytree(EXAMPLE, mod)
        script = mod / "study/notebook.luau"
        table = mod / "study/research.json"
        original, declaration = script.read_bytes(), table.read_bytes()
        pack, profile = root / "era.pack", root / "era.cfg"
        cli = [sys.executable, ERA / "pack.py", "--linker", linker, "--analyzer", args.analyzer,
               "--output", pack, "--profile", profile]
        checked = 0

        def run(*options, error=None):
            nonlocal checked
            before = [path.read_bytes() if path.exists() else None for path in (pack, profile)]
            process = subprocess.run([*cli, *options], cwd=root, capture_output=True, text=True, timeout=60)
            message = process.stdout + process.stderr
            if error:
                require(process.returncode and error in message, (error, message))
                require(before == [path.read_bytes() for path in (pack, profile)], "a rejected edit changed output")
            else:
                require(process.returncode == 0 and "native linking passed" in message, message)
                require("ImportUnused" not in message and "SyntaxError" not in message, message)
                require(pack.read_bytes().startswith(b"ERA-LUAU-2 "), "wrong pack version")
                result = subprocess.run([linker, pack, profile.read_text()], capture_output=True, text=True, timeout=15)
                require(not result.returncode, result.stderr)
            checked += 1

        solo = ["--source", mod]
        addon = ["--add", mod]
        run(*solo, "--preset", "Era")
        reference = pack.read_bytes()
        require(profile.read_text() == "field_notes 1\n", "standalone selection")
        run(*solo, "--enable", "field_notes")
        require(reference == pack.read_bytes(), "enabled set changed the pack")
        run(*addon, "--preset", "WoG", "--enable", "field_notes")
        combined = pack.read_bytes()
        require(reference != combined and "field_notes 1\n" in profile.read_text(), "add-on missing")
        run(*addon)
        require(pack.read_bytes() == combined and all(x.startswith("#") for x in profile.read_text().splitlines()),
                "the template must not activate anything")
        run(*solo, "--preset", "WoG", error="source has no WoG preset")
        run(*solo, "--enable", "not_installed", error="unknown feature")
        run(*solo, "--preset", "Era", "--enable", "field_notes", error="duplicate feature")
        run(*addon, *addon, error="duplicate behavior")
        run("--preset", "WoG", "--enable", "project_credit", error="conflicting lender")
        run(*solo, "--output", profile, error="separate paths")
        run(*solo, "--output", script, error="overwrite source")
        run(*solo, "--enable", "field_notes\nother", error="invalid feature name")
        for old, new, error in [
            (b"--!strict", b"--!nonstrict", "requires strict"),
            (b"--!strict", b"--!strict\n--!nocheck", "requires strict mode"),
            (b"return table.freeze(notebook)", b"return table.freeze(notebook)\0", "requires strict"),
            (b"progress.after", b"progress.doesNotExist", "doesNotExist"),
            (b'id = "knowledge"', b'id = "spelling"', "spelling"),
            (b"initial = false", b"initial = 1", "boolean"),
            (b"local point:", b"local _x = math.random()\nlocal point:", "random"),
            (b"local point:", b"local _all = pairs({1,2})\nlocal point:", "pairs"),
        ]:
            require(old in original, f"obsolete fixture {old}")
            script.write_bytes(original.replace(old, new))
            run(*solo, error=error)
        script.write_bytes(original)

        for old, new, error in [
            (b'"owner":', b'"owner":"hero","owner":', "duplicate field"),
            (b'"track": "practice"', b'"track": "knowledge"', "progression cycle"),
            (b'"advance": ["knowledge"]', b'"advance": ["level"]', "derived from experience"),
            (b'"on": "castOrder"', b'"on": "universalEvent"', "source"),
            (b'"skill": "wisdom"', b'"skill": "network"', "unknown Skill"),
            (b'"advance": ["practice"]', b'"apply": {"self":["braced"]}', "hero cast"),
            (b'"save": true', b'"save": false', "explicit grant"),
            (b'"owner": "hero"', b'"owner": "species"', "species"),
            (b'"rule": "notebook"', b'"rule": "absent"', "unknown rule"),
            (b'"state": "boolean"', b'"state": {"int":[1,2]}', "number"),
            (b'"at": [', b'"onclick": "function","at": [', "unexpected field"),
            (b'"description":', b'"media":"misc","description":', "media"),
            (b'"description":', b'"messages":{"fake":"Fake"},"description":', "owned by a built-in"),
            (b'"owner":', b'"receipt":"{gold:int}","owner":', "receipt needs a record"),
        ]:
            require(old in declaration, f"obsolete fixture {old}")
            table.write_bytes(declaration.replace(old, new))
            run(*solo, error=error)
        table.write_bytes(declaration)
        records = json.loads(declaration)
        # Each feature can be enabled in isolation. Together they would
        # create a cycle via the previous feature's practice -> knowledge.
        records["seminar"] = {"description": "Training aid", "bindings": [{
            "rule": "seminar_rule", "at": [{"on": "gain", "track": "knowledge",
                                            "allow": {"advance": ["practice"]}}]}]}
        (mod / "study/seminar_rule.luau").write_text('''--!strict
local G = require("../api/game")
local function gain(_: G.Gain): G.Step<nil, G.Advance>
    return {effects = {{op = "advance", id = "practice", amount = 1}}}
end
local rule: G.Rule = {initial = nil, gain = gain}
return rule
''')
        table.write_text(json.dumps(records))
        run(*solo, "--enable", "seminar")
        run(*solo, "--enable", "field_notes", "--enable", "seminar", error="progression cycle")
        records = {"notes": {"description": "More recovery", "bindings": [
            {"name": "rest", "term": {"op": "add", "n": 2}, "at": [{"on": "recovery"}]}]}}
        table.write_text(json.dumps(records))
        (mod / "profiles.json").unlink()
        script.unlink()
        (mod / "study/seminar_rule.luau").unlink()
        run(*solo, "--enable", "notes")
        require(b"lib notebook" not in pack.read_bytes(), "static content required a behavior")
        print(f"{checked} pack and profile checks passed")


if __name__ == "__main__":
    main()
