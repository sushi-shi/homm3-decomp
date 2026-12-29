#!/usr/bin/env python3
"""Open the packaged scripts the way the game does.

    python3 era/tests/load.py build/runtime/libEraLuau.so build/src/Game/era.pack

One script that fails switches off all of them, and neither the type check nor
the compiler sees that. This loads each script alone, each preset of the
launcher, and all scripts together. It also looks up every text that a script
names, because most texts are asked for much later, in a game. And it reads
era/parity/accepted.tsv, since one bad row there stops every run of the harness.
"""
from pathlib import Path
import ctypes as c
import json
import re
import sys
import tempfile

from properties import Engine, records

ROOT = Path(__file__).resolve().parents[2]


def presets():
    """Use the same profile order as the launcher with a complete pack."""
    definitions = json.loads((ROOT / "launcher/presets.json").read_text(encoding="utf-8"))
    result = {}
    for preset, info in definitions.items():
        scripts = info["modules"] + info.get("companions", [])
        settings = info.get("settings", {})
        assert len(set(scripts)) == len(scripts), f"{preset} repeats a script"
        assert settings.keys() <= set(scripts), f"{preset} has a setting without its script"
        if scripts:
            result[preset] = [f"{id} {settings[id]}" if id in settings else id for id in scripts]
    return result


def dispatch_order(engine):
    """Match the launcher for ties, self-exclusions and a truncated directive."""
    source = b"--!strict\n--@number 5\n--@number 1\n--@disables first hidden\n--"
    partial = b"\n--@disables cut"
    source += b"x" * (2048 - len(source) - len(partial)) + partial + b"_off\n"
    scripts = {
        "cut": b"--!strict\n",
        "last": b"--!strict\n--@number -1\n",
        "first": source,
        "hidden": b"--!strict\n--@number 99\n",
        "second": b"--!strict\n--@number 5\n",
        "third": b"--!strict\n--@number 3\n",
    }
    package = engine.temp / "headers.pack"
    with package.open("wb") as file:
        file.write(f"ERA-LUAU-1 {engine.version}\n".encode())
        for name, body in scripts.items():
            body += b"return {onNewGame = function() end}\n"
            file.write(f"mod {name} 1 {len(body)}\n".encode() + body)
    profile = engine.temp / "headers.cfg"
    profile.write_text("\n".join(scripts), encoding="utf-8")
    loaded = []
    log = c.CFUNCTYPE(None, c.c_char_p)(loaded.append)
    handle = engine.lib.EraOpenV1(engine.version, bytes(package), bytes(profile), log, engine.error)
    if not handle:
        raise RuntimeError(engine.error.value.decode())
    engine.lib.EraCloseV1(handle)
    assert loaded == [b"first", b"second", b"third", b"cut", b"last"], loaded


def ranked_sources():
    """The same noncommuting operations for ctypes and both versions of EraSpec."""
    parts = []
    for module, number, priority, digit in (("rank_a", 5, 7, 1), ("rank_b", 5, 0, 2),
                                            ("rank_c", 3, 7, 3), ("rank_off", 9, 9, 4)):
        code = f'''--!strict
--@number {number}
--@disables rank_off
local api = require("./api")
assert(api.profile.rank_b == 0 and api.profile.rank_off == nil)
local function save(e: api.Save, r: api.SaveResult)
    r.slot ..= "{digit}"
end
local function start(e: api.NewGame, r: api.NewGameResult, setting: number)
    assert(api.profile.rank_b == 0)
    r.bonuses[0].gold = 10 * r.bonuses[0].gold + {digit} + setting
end
return {{ onSave = save, onNewGame = api.at({priority}, start) }}
'''.encode()
        parts.append(f"mod {module} 0 {len(code)}\n".encode() + code)
    return b"".join(parts)


def priorities(vm):
    """Distinguish profile ties, release numbers and event-specific priorities."""
    original = vm.package
    package = vm.temp / "ranked.pack"
    package.write_bytes(original.read_bytes() + ranked_sources())
    vm.package = package
    try:
        forward = ("rank_b 0", "rank_a", "rank_c", "rank_off")
        reverse = tuple(reversed(forward))
        for modules, saved, digits in ((forward, None, "213"), (reverse, None, "123"),
                                       ((), "\n".join(forward).encode(), "213")):
            with vm.profile(*modules, saved=saved):
                assert vm.order("Save") == [("rank_" + "abc"[int(digit)-1], 0) for digit in digits]
                assert vm.send("Save", records["Save"](weekday=1)).slot == digits.encode()
                order = [("rank_a", 7), ("rank_c", 7), ("rank_b", 0)]
                assert vm.order("NewGame") == order
                assert [m for m, event in vm.listeners() if event == "onNewGame"] == [m for m, _ in order]
                assert vm.send("NewGame").bonuses[0].gold == 132
                assert vm.send_one("rank_b", "NewGame", records["NewGame"]()).bonuses[0].gold == 2
                assert not vm.subscribed("NewGame", "rank_off")
                try:
                    vm.send_one("rank_off", "NewGame", records["NewGame"]())
                except AssertionError as error:
                    assert "not subscribed" in str(error)
                else:
                    raise AssertionError("an excluded module received an event")
                vm.lib.EraChangeSettingV1(vm.handle, b"rank_b", 6)
                assert vm.order("NewGame") == order
                assert vm.send("NewGame").bonuses[0].gold == 138
    finally:
        vm.package = original


def missing_texts():
    """Numbers and keys of original texts that are not in the table of the script."""
    folder = ROOT / "era/scripts"
    tables = {path.stem: set(re.findall(r'^    \["([^"]+)"\] = ', path.read_text(encoding="utf-8"), re.M))
              for path in folder.glob("text_*.luau")}
    missing, named = [], 0
    for path in sorted(folder.glob("*.luau")):
        code = re.sub(r"--[^\n]*", "", path.read_text(encoding="utf-8"))
        used = re.findall(r'require\("\./(text_\w+)"\)', code)
        if path.stem in tables or not used:
            continue
        asked = re.findall(r'require\("\./(text_\w+)"\)\.say\("([^"]+)"', code)
        for name, table in re.findall(r'local (\w+)\s*=\s*require\("\./(text_\w+)"\)\.say\b(?!\()', code):
            asked += [(table, a or b) for a, b in
                      re.findall(rf'(?<![.\w]){name}\(\s*(?:"([^"]+)"|(\d+))\s*[,)]', code)]
        known = set().union(*(tables[table] for table in used))
        numbers = [int(key) for key in known if key.isdigit()]
        # Lists of text numbers. A number with a plus sign behind it is only a base.
        for number in re.findall(r"(?<![\w.])(\d{6})(?![\w.])(?!\s*\+)", code):
            if numbers and min(numbers) - 50 <= int(number) <= max(numbers) + 50:
                named += 1
                if number not in known:
                    missing.append(f"{path.name}: no text {number}")
        named += len(asked)
        missing += [f"{path.name}: no text {key} in {table}" for table, key in asked if key not in tables[table]]
    assert named > 2000, "the scripts name their texts in another way now"
    return sorted(set(missing)), named


def bad_rows():
    """The rows of accepted.tsv that era/tests/oracle/oracle.py does not take."""
    cases = {path.stem for path in (ROOT / "era/tests/oracle/cases").rglob("*.txt")} | {"*"}
    head, *rows = (ROOT / "era/parity/accepted.tsv").read_text(encoding="utf-8").splitlines()
    if head.split("\t") != ["rule", "original", "port", "note", "seen in"]:
        yield "accepted.tsv: the columns are rule, original, port, note, seen in"
    for number, row in enumerate(rows, 2):
        cells = row.split("\t")
        if len(cells) not in (4, 5):
            yield f"accepted.tsv:{number}: {len(cells)} columns instead of 5"
        for seen in filter(None, cells[4].split(" || ") if len(cells) == 5 else ()):
            if not re.match(r"[^/]+ / .+?: .", seen):
                yield f'accepted.tsv:{number}: "{seen}" is not "file / case: difference"; explain in the column "note"'
            elif seen.split(" / ")[0] not in cases:
                yield f'accepted.tsv:{number}: there are no cases "{seen.split(" / ")[0]}"'


def main(library, package):
    if rows := list(bad_rows()):
        raise SystemExit("\n".join(rows))
    example = package.with_name("era.example").read_text(encoding="utf-8")
    scripts = re.findall(r"^# (\w+)(?: -?\d+)?$", example, re.M)
    assert len(scripts) > 100, "era.example does not list the scripts"
    profiles = {name: [name] for name in scripts} | presets() | {"all scripts": scripts}
    failed = {}
    with tempfile.TemporaryDirectory() as temp:
        engine = Engine(library, package, Path(temp))
        dispatch_order(engine)
        priorities(engine)
        for name, modules in profiles.items():
            try:
                with engine.profile(*modules):
                    pass
            except RuntimeError as error:
                failed[name] = error
    missing, named = missing_texts()
    print("\n".join([f"{name}: {error}" for name, error in failed.items()] + missing), end="\n" * bool(failed or missing))
    if failed or missing:
        raise SystemExit(f"{len(failed)} of {len(profiles)} profiles do not load, {len(missing)} texts are missing")
    print(f"All {len(profiles)} profiles load: {len(scripts)} scripts, the presets and all together. "
          f"All {named} texts named are there")


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
