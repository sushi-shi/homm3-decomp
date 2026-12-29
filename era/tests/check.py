"""Exercise the packaged scripts and deliberately invalid runtime inputs."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from handlers import modules
from load import ranked_sources
from properties import records, schema

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("spec", type=Path)
parser.add_argument("package", type=Path)
parser.add_argument("--wine", action="store_true")
args = parser.parse_args()
spec = args.spec.resolve()
command = (["wine"] if args.wine else []) + [spec]
original = args.package.read_bytes()
total = 0


def check(mode, config, package=original, *, reason=None):
    global total
    (temp / "test.cfg").write_bytes(config.encode())
    (temp / "test.pack").write_bytes(package)
    arguments = command + ["test.pack", "test.cfg", mode]
    if reason:
        arguments.append(reason)
    result = subprocess.run(arguments, cwd=temp, timeout=45, capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(f"{mode} {config} failed ({result.returncode})\n{result.stdout}{result.stderr}")
    total += 1
    print(result.stdout.strip())


def extra(name, code, kind="mod"):
    source = ("--!strict\n" + code + "\n").encode()
    return f"{kind} {name} 1 {len(source)}\n".encode() + source


def sdk_only(package):
    """Keep these fixtures independent of the installed engine rules."""
    header = package[:package.index(b"\n") + 1]
    pos = len(header)
    while pos < len(package):
        end = package.index(b"\n", pos)
        kind, name, _, size = package[pos:end].split()
        next_pos = end + 1 + int(size)
        if kind == b"lib" and name == b"api":
            return header + package[pos:next_pos]
        pos = next_pos
    raise AssertionError("package lacks the SDK")


def neutral(name):
    """Build a legal zero snapshot, including fields with positive minima."""
    def fill(row, typename):
        for key, field in schema.records[typename].items():
            if isinstance(field, str):
                fill(getattr(row, key), field)
            elif isinstance(field, schema.Range):
                setattr(row, key, min(field.high, max(0, field.low)))
            elif isinstance(field, schema.Array):
                entries = getattr(row, key)
                if isinstance(field.item, str):
                    for entry in entries:
                        fill(entry, field.item)
                elif isinstance(field.item, schema.Range):
                    entries[:] = [min(field.item.high, max(0, field.item.low))] * field.length
    value = records[name]()
    fill(value, name)
    return value


def proposal(mode, names, base):
    """Use a real event layout shared with the host and the ABI under test."""
    if not names:
        print(f"No {mode} events declared by this schema")
        return
    for name in sorted(names):
        inputs, outputs = schema.events[name]
        for field, kind in schema.records[outputs].items():
            if kind is bool:
                edit, value = "true", 1
            elif isinstance(kind, schema.Choice) and len(kind.names.split()) > 1:
                edit, value = f'"{kind.names.split()[1]}"', 1
            elif isinstance(kind, schema.Range) and kind.low <= 0 < kind.high:
                edit, value = "1", 1
            else:
                continue
            break
        else:
            continue
        break
    else:
        raise AssertionError(f"no editable {mode} result in {names}")
    event = neutral(inputs)
    result = neutral(outputs)
    initial = bytes(result)
    setattr(result, field, value)
    mutation = f"r.{field} = {edit}"
    index = list(schema.events).index(name)
    sizes = f"{index} {len(bytes(event))} {len(initial)}\n".encode()
    (temp / "records.bin").write_bytes(sizes + bytes(event) + initial + bytes(result))
    package = base + extra("late", '--@library\nlocal api = require("./api")\n'
                                   'return { value = api.draw(3, 5) }', "lib")
    if mode == "query":
        # The first subscriber reaches the RNG through a late library
        # import. Both must still be able to draw on the next ordinary call.
        bodies = [
            (mutation + ' local x = require("./late").value', 'assert(require("./late").value == 3)'),
            (mutation + ' api.drawApart(3, 5)', 'assert(api.drawApart(3, 5) == 5)'),
            (mutation, ''),
        ]
    else:
        bodies = [(mutation + ' assert(api.draw(3, 5) == 3) error("refused")', ''),
                  ('assert(api.draw(3, 5) == 5) ' + mutation, '')]
    for i, (body, ordinary) in enumerate(bodies):
        package += extra(f"producer{i}", f'''local api = require("./api")
return {{
    on{name} = api.at({10-i}, function(e, r) {body} end),
    onNewGame = api.at({10-i}, function() {ordinary} end),
}}''')
    print(f"Testing {mode} delivery through on{name}")
    check(mode, "\n".join(f"producer{i}" for i in reversed(range(len(bodies)))), package)


with tempfile.TemporaryDirectory() as work:
    temp = Path(work)
    check("core", (ROOT / "tests/core.cfg").read_text())
    # Load every module simultaneously, even combinations with conflicting
    # gameplay policies. This stresses allocator overhead, not rule ordering.
    check("load", "\n".join(modules(original)))
    check("disabled", "# No modules enabled\r\n")
    check("reject", "wog_first_money\nwog_first_money\n", reason="duplicate mod: wog_first_money")
    check("reject", "", original + extra("wog_first_money", "return {}"),
          reason="duplicate package module: wog_first_money")
    check("reject", "es_hero_limit 5extra")
    check("reject", "nonexistent\n", reason="unknown mod: nonexistent")
    check("reject", "api\n")
    check("reject", "", original[:-1])
    check("reject", "", b"wrong schema\n")
    check("reject", "bad", original + extra("bad", "return {onMystery = function() end}"),
          reason="bad: unknown event onMystery")
    # The return table itself is legal so initialization has to exercise the loader.
    for path in ("../bad", "./missing_library", "./wog_first_money"):
        code = f'require("{path}")\nreturn {{onNewGame = function() end}}'
        check("reject", "bad", original + extra("bad", code),
              reason="expected a local library" if path == "../bad" else f"unknown library {path}")
    cycle = extra("circular_a", '--@library\nreturn require("./circular_b")', "lib")
    cycle += extra("circular_b", '--@library\nreturn require("./circular_a")', "lib")
    check("reject", "bad", original + cycle + extra("bad",
          'require("./circular_a")\nreturn {onNewGame = function() end}'),
          reason="cyclic library reference to circular_a")
    # The VM receives source, so invalid exports must also fail without the packer.
    check("reject", "bad", original + extra("bad", "return {onNewGame = nil, onNewGame = function() end}"),
          reason="bad: duplicate event onNewGame")
    for source in (
        "return {onNewGame = function() end, onMystery = nil}",
        "return {['onNewGame'] = function() end}",
        "local k='onNewGame' return {[k] = function() end}",
        "local h={onNewGame = function() end} return h",
        "if true then return {onNewGame = function() end} end return {}",
        "return {onNewGame = function() end}, {}",
        "return {onNewGame = nil}",
        "--!nocheck\nreturn {onNewGame = function() end}",
        "return {onNewGame = {priority=0,handler=function() end,extra=1}}",
        "return {onNewGame = {handler=function() end}}",
        "return {onNewGame = {priority=2,handler=true}}",
        "return {onNewGame = {priority=2,unknown=function() end}}",
    ):
        check("reject", "bad", original + extra("bad", source), reason="bad:")
    for value in ("2147483648", "-2147483649", "1.5", "1/0", "0/0", "'1'", "false"):
        source = "return {onNewGame = {priority=" + value + ",handler=function() end}}"
        check("reject", "bad", original + extra("bad", source), reason="invalid priority for onNewGame")
    check("load", "valid", original + extra("valid", """
        -- return { onNewGame = ... }
        local text = "onUnknown = --!nonstrict"
        local function nested() return {onNewGame = text} end
        return {onNewGame = function() nested() end}
    """))
    check("load", "norandomreset", original + extra("norandomreset",
          'assert(require("./api").seed == nil) return {onNewGame = function() end}'))
    # Original texts: both placeholder styles, and no silent blanks.
    table = 'local say = require("./text").bind({["7"]="%Z1 has %Y-2%% of @a@, %Z1Win", k="@a@ x@y"})\n'
    empty = "\nreturn {onNewGame = function() end}"
    check("load", "words", original + extra("words", table
          + 'assert(say(7, {Z1="@a@ %Y1", ["Y-2"]=5, a=9}) == "@a@ %Y1 has 5% of 9, @a@ %Y1Win")\n'
          + 'assert(say("k", {a=1}) == "1 x@y")' + empty))
    check("translated", "words", original + extra("words", """
        local say = require("./text").bind({
            ["es.795.events.9.end"]="Hoarder", ["gem_plugin.town_upgrade.confirmation"]="English", ["7"]="seven"
        })
        return {
            onAdventureUse = function(e,r)
                assert(say(7) == "seven")
                r.cards.done = say("es.795.events.9.end")
            end,
            onScreenCommand = function(e,r)
                r.action, r.prompt.kind = "prompt", "question"
                r.prompt.text = say("gem_plugin.town_upgrade.confirmation")
                if e.down then r.prompt.text = string.rep("x", 1600) end
            end
        }
    """))
    # Color tags become the bytes font.cpp reads: one, or three more for a color of the mods.
    # A runtime without the game names a picture instead of drawing it.
    tags = 'local tags = require("./text").tags\n'
    check("load", "tags", original + extra("tags", tags
          + 'assert(tags("{~r}a {~Blue}b{~} {c}{~}") == "\\x03\\x07\\x07\\x07a \\x1eb\\x1f {c}\\x1f")\n'
          + 'assert(tags("{~Gold}2{~} {~>SMALRES.def:0}") == "\\x0f2\\x1f [SMALRES.def:0:0]")\n'
          # ERA's changelog, lines 1852 to 1860: a tag for the side of the lines. It is the rare color
          # that no name has, and two more digits for left, center and right.
          + 'assert(tags("{~text align=left}{~Gold}2{~}{~}") == "\\x03\\x08\\x08\\x08\\x07\\x07\\x0f2\\x1f\\x1f")\n'
          + 'assert(tags("{~text align=center}a{~}") == "\\x03\\x08\\x08\\x08\\x07\\x08a\\x1f")\n'
          + 'assert(tags("{~text align=right}a{~}") == "\\x03\\x08\\x08\\x08\\x08\\x07a\\x1f")' + empty))
    check("reject", "tags", original + extra("tags", tags + 'tags("{~text align=top}a{~}")' + empty))
    check("reject", "tags", original + extra("tags", tags + 'tags("{~mauve}")' + empty))
    for call in ['say("absent")', "say(7)", 'say("k", {b=1})']:
        check("reject", "words", original + extra("words", table + call + empty))
    # The per-VM and aggregate budgets apply during startup as well.
    memory = "local s = string.rep('x', %d)\nreturn {onNewGame = function() return #s end}"
    check("reject", "big", original + extra("big", memory % (9 * 1024**2)))
    names = [f"heap{i}" for i in range(24)]
    heaps = b"".join(extra(name, memory % (6 * 1024**2)) for name in names)
    # Keep these independent of the installed file count. A full-size
    # package plus 24 test modules can fail at the index before startup.
    header = original[:original.index(b"\n") + 1]
    check("load", names[0], header + heaps)
    check("reject", "\n".join(names), header + heaps)
    full = header + b"".join(extra(f"module{i}", empty) for i in range(512))
    libraries = b"".join(extra(f"lib{i}", "--@library\nreturn {}", "lib") for i in range(512))
    check("load", "module511", full + libraries)
    check("reject", "module511", full + libraries + extra("overflow", "return {}", "lib"),
          reason="more than 1024 files")
    check("reject", "module511", full + extra("overflow", empty), reason="more than 512 selectable modules")
    # Reverse the order of the library rows. Engine priority ties use the schema.
    base = sdk_only(original)
    check("ties", "rank_b 0\nrank_a\nrank_c\nrank_off", base + ranked_sources())
    proposal("query", schema.query_events, base)
    proposal("action", schema.action_events, base)
    helper = extra("helper", "--@library\nreturn {digit=1}", "lib")
    visits = """--@builtin
local api = require("./api")
local helper = require("./helper")
assert(api.profile.engine_visits == nil and api.profile.engine_turns == nil)
return {onNewGame = api.at(0, function(e, r, value)
    assert(value == 1)
    r.bonuses[0].gold = 10 * r.bonuses[0].gold + helper.digit
end)}
"""
    turns = """--@builtin
return {onNewGame = function(e, r)
    r.bonuses[0].gold = 10 * r.bonuses[0].gold + 2
end}
"""
    selected = """--@number -99
--@disables engine_visits
local api = require("./api")
assert(api.profile.ordinary == 0)
return {onNewGame = function(e, r) r.bonuses[0].gold = 5 end}
"""
    builtin = (base + helper + extra("engine_turns", turns, "lib") + extra("ordinary", selected)
               + extra("engine_visits", visits, "lib"))
    check("builtin", "# empty profile", builtin)
    check("builtin-selected", "ordinary 0", builtin)
    check("reject", "engine_visits", builtin, reason="unknown mod: engine_visits")
    check("reject", "imports", builtin + extra("imports", 'require("./engine_visits")' + empty))
    check("reject", "", base + extra("forged", turns, "lib"))
    check("reject", "", base + extra("engine_visits", turns), reason="engine_visits: invalid builtin registration")
    check("reject", "", base + extra("engine_visits", empty, "lib"))
    check("reject", "", base + extra("engine_visits", "--@builtin\n--@setting 2" + empty, "lib"))
    check("reject", "", base + extra("engine_visits", "--@builtin\nreturn {onFake = nil}", "lib"))
    for body in [
        "r.bonuses[0].gold = -1",
        "r.bonuses[0].gold = 0/0",
        "r.bonuses[0].gold = 1.25",
        "r.bonuses[0].gold = 1000001",
        'r.bonuses[0].gold = "1"',
        "r.bonuses[0].wood = nil",
        "r.bonuses[0].foo = true",
        "r.bonuses[0] = nil",
        "r.bonuses[8] = {}",
        "e.players[0].human = false",
        'require("./api").profile.wog_first_money = 0',
        'require("./api").profile = {}',
        "while true do end",
        "local s = string.rep('0123456789', 1000000)",
        "local r = math.random()",
        'local f = io.open("game.exe")',
    ]:
        code = "return {onNewGame = function(e,r) " + body + " end}"
        check("invalid", "wog_first_money\nbad", original + extra("bad", code))
    # A failed proposal cannot leak an edit to the next handler.
    stop = "return {onNewGame = function(e,r) r.bonuses[0].gold = 1; error('stop') end}"
    check("unfinished", "bad\nwog_first_money", original + extra("bad", stop))
    ranked = extra("first", """
        local api = require("./api")
        return {onNewGame = api.at(2147483647, function(e, r, setting)
            r.bonuses[0].gold += setting
        end)}
    """) + extra("middle", """
        local api = require("./api")
        local calls = 0
        return {
            onNewGame = function(e, r)
                calls += 1
                assert(api.draw(3, 5) == 3)
                if calls == 1 then
                    r.bonuses[0].gold = 999
                    error("unfinished")
                end
                r.bonuses[0].gold += 1
            end,
            onSave = function(e, r) r.slot = "Lost" error("aborted") end,
        }
    """) + extra("invalid", """
        local api = require("./api")
        return {
            onNewGame = api.at(-1, function(e, r)
                r.bonuses[0].gold = 123
                r.bonuses[7].gold = -1
            end),
            onSave = function(e, r) r.slot = "Lost" r.notice = string.rep("x", 80) end,
        }
    """) + extra("last", """
        local api = require("./api")
        return {onNewGame = api.at(-2147483648, function(e, r)
            r.bonuses[0].gold = r.bonuses[0].gold * 10 + api.draw(3, 5)
        end)}
    """)
    check("ordered", "last\ninvalid\nmiddle\nfirst 5", base + ranked)
    # Load only the shipped author fixture here. The launcher test exercises
    # discovery, type checking, repackaging and its duplicate-profile path.
    study = (ROOT / "examples/stones/field_study.luau").read_bytes()
    extended = original + f"mod field_study 50 {len(study)}\n".encode() + study
    check("study-default", "field_study\n", extended)
    check("study-25", "field_study 25\n", extended)
    check("study-zero", "field_study 0\n", extended)
    check("study-off", "# field_study 50\n", extended)
    replaced = extended + extra("replacement", "--@disables field_study\nreturn { onNewGame = function() end }")
    check("study-off", "field_study 1001\nreplacement\n", replaced)
    check("study-pair", "es_advanced_stones 1\nfield_study 25\n", extended)
    for value in (-1, 1001):
        check("reject", f"field_study {value}\n", extended, reason="expected a setting from 0 through 1000")
    for bounds in ("1 5\n--@range 0 1", "0 +10", "0 1 2", "0 0", "2 4", "1 2147483648", "-2147483649 1"):
        check("reject", "", base + extra("bounded", f"--@range {bounds}\nreturn {{}}"),
              reason="bounded: invalid setting range")
    check("reject", "", base + extra("library", "--@range 0 1\nreturn {}", kind="lib"),
          reason="library: invalid setting range")
    check("reject", "field_study 25\n")
    print(f"{total} package and runtime cases passed")
