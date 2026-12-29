"""Measure native Luau record conversion and probe snapshot isolation.

    python3 -B era/tests/views.py build/runtime/libEraLuau.so --iterations 200

Uses a temporary package of synthetic listeners. The sizes, table counts and
stack slots come from the schema. Timings include the ctypes call and a no-op
handler, after VM startup and warmup. Compare like builds on the same host.
"""
import argparse
import ctypes as c
from functools import cache
from pathlib import Path
import tempfile
from time import perf_counter_ns

from properties import Engine, records, schema


@cache
def shape(t):
    """Count tables, scalar fields and the deepest table path."""
    if isinstance(t, schema.Array):
        tables, fields, depth = shape(t.item)
        return 1 + t.length * tables, t.length * fields, 1 + depth
    if isinstance(t, str):
        children = [shape(item) for item in schema.records[t].values()]
        tables, fields, depths = zip(*children)
        return 1 + sum(tables), sum(fields), 1 + max(depths)
    return 0, 1, 0


def dimensions(name):
    view, result = schema.events[name]
    it, iv, idepth = shape(view)
    ot, ov, odepth = shape(result)
    slots = max(5, idepth + 3, odepth + 2)
    return c.sizeof(records[view]), c.sizeof(records[result]), it + ot, iv + ov, slots


def sample(name):
    """Seed each enum with its last label and each number as close to zero as allowed."""
    row = records[name]()
    for key, t in schema.records[name].items():
        item = t.item if isinstance(t, schema.Array) else t
        if isinstance(item, str):
            value = sample(item)
        elif isinstance(item, schema.Range):
            value = min(item.high, max(0, item.low))
        elif isinstance(item, schema.Choice):
            value = len(item.names.split()) - 1
        else:
            continue
        if isinstance(t, schema.Array):
            getattr(row, key)[:] = [value] * t.length
        else:
            setattr(row, key, value)
    return row


def packet(vm, name, event, result, aggregate=False):
    """Give each active delivery its own error buffer, including nested calls."""
    head = (vm.handle, list(schema.events).index(name))
    tail = (c.byref(event), c.sizeof(event), c.byref(result), c.sizeof(result), c.create_string_buffer(512))
    if aggregate:
        return vm.lib.EraEmitV1, head + tail
    return vm.lib.EraEmitOneV1, head + (0,) + tail


def measure(vm, names, count):
    print(f"{count} calls each, bytes in/out, tables, scalar fields, stack slots and mean time")
    for name in names:
        event, result = map(sample, schema.events[name])
        original = bytes(event), bytes(result)
        emit, args = packet(vm, name, event, result)
        for _ in range(3):
            assert emit(*args) and not args[-1].value, (name, args[-1].value)
        start = perf_counter_ns()
        for _ in range(count):
            if not emit(*args) or args[-1].value:
                raise AssertionError((name, args[-1].value))
        elapsed = perf_counter_ns() - start
        assert original == (bytes(event), bytes(result)), name
        print(f"{name:24}", *dimensions(name), f"{elapsed / count / 1000:.2f} us")


PROBE = """
local view, edits
return {
    onTurn = function(e, r)
        assert(e.army[0].role == "mine" and e.army[6] ~= nil and e.army[7] == nil)
        if e.day == 11 then
            view, edits = e, r
            r.memory[15].value = e.day
        elseif e.day == 22 then
            assert(view ~= e and view.candidates.heroes[0].primary ~= e.candidates.heroes[0].primary)
            assert(view.candidates.heroes[0].primary[0] == 11 and e.candidates.heroes[0].primary[0] == 22)
            assert(edits ~= r and edits.memory[15].value == 11)
            edits.memory[15].value = 777
            assert(r.memory[15].value == 0)
            r.memory[15].value = e.day
        elseif e.day == 33 then
            e.candidates.heroes[19].primary[3] = 9
        elseif e.day == 44 then
            r.memory[15].value = 888
            r.objects.rows[15].extra = true
        elseif e.day == 55 then
            r.memory[15].value = 888
            r.objects.rows[15].together = nil
            r.objects.rows[15].extra = true
        elseif e.day == 66 then
            r.walk = "unknown"
        else
            r.memory[15].value = e.day
        end
    end,
    onAdventureUse = function(e, r)
        assert(e.offer.visit.army[0].role == "mine")
        r.options[1].change.memory[15].value += 17
    end,
    onBattleStage = function(e, r)
        assert(e.leaders[1].worn[170] == false and e.leaders[1].worn[171] == nil)
        assert(r.casts[15].scope == "troops")
        r.casts[15].scope = "army"
    end,
    onNewGame = function(e, r) r.bonuses[0].gold += 7 end,
}
"""


def isolation(vm):
    event = sample("Turn")
    event.day = event.candidates.heroes[0].primary[0] = 11
    first = vm.send_one("probe", "Turn", event, sample("TurnResult"))
    event.day = event.candidates.heroes[0].primary[0] = 22
    second = vm.send_one("probe", "Turn", event, sample("TurnResult"))
    assert first.memory[15].value == 11 and second.memory[15].value == 22

    emit, args = packet(vm, "Turn", event, second)
    for day, message in ((33, b"readonly table"), (44, b"invalid fields in result"),
                         (55, b"expected together boolean"), (66, b"unknown walk"), (77, b"invalid role")):
        event.day = day
        if day == 77:
            event.army[6].role = -1
        before = bytes(event), bytes(second)
        assert not emit(*args) and message in args[-1].value, (day, args[-1].value)
        assert before == (bytes(event), bytes(second))
    event = sample("Turn")
    event.day = 88
    assert vm.send_one("probe", "Turn", event, second).memory[15].value == 88
    result = vm.send_one("probe", "BattleStage", sample("BattleStage"), sample("BattleStageResult"))
    assert result.casts[15].scope == 2


def reentrant(vm):
    """Re-enter from both a committed proposal's trace and a later validation failure."""
    outer, result = sample("NewGame"), sample("NewGameResult")
    child, nested = sample("AdventureUse"), sample("AdventureUseResult")
    emit, args = packet(vm, "NewGame", outer, result, aggregate=True)
    again, inner = packet(vm, "AdventureUse", child, nested)
    calls = []
    log = c.CFUNCTYPE(None, c.c_char_p)

    @log
    def callback(line):
        if line == b"changed onNewGame probe" or line.startswith(b"broken onNewGame:"):
            calls.append((line, again(*inner), inner[-1].value))

    hooks = vm.lib.EraTraceV1, vm.lib.EraFailuresV1
    for hook in hooks:
        hook.argtypes = [c.c_void_p, log]
        hook.restype = None
        hook(vm.handle, callback)
    try:
        assert emit(*args) and b"invalid gold integer" in args[-1].value, args[-1].value
    finally:
        for hook in hooks:
            hook(vm.handle, log())
    assert [line for line, _, _ in calls] == [b"changed onNewGame probe", args[-1].value], calls
    assert all(ok and not error for _, ok, error in calls), calls
    assert result.bonuses[0].gold == 21 and nested.options[1].change.memory[15].value == 34


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--iterations", type=int, default=200)
    args = parser.parse_args()
    if not __debug__:
        parser.error("this probe requires Python assertions")
    if args.iterations < 1:
        parser.error("--iterations must be positive")
    sizes = {name: dimensions(name) for name in schema.events}
    # Include the extremes even as the schema changes.
    names = ["Turn", "BattleAction", "BattleStage", "AdventureUse", "AdventureQuery", "AdventureQuote"]
    names.extend(max(sizes, key=lambda n: sizes[n][column]) for column in range(5))
    names = list(dict.fromkeys(names))
    scripts = {
        "empty": "return {" + ", ".join(f"on{name} = function() end" for name in names) + "}",
        "probe": PROBE,
        "broken": "return {onNewGame = function(e,r) r.bonuses[0].gold = 999 r.bonuses[7].gold = -1 end}",
        "last": "return {onNewGame = function(e,r) r.bonuses[0].gold *= 3 end}",
    }
    with tempfile.TemporaryDirectory() as directory:
        temp = Path(directory)
        vm = Engine(args.runtime, temp / "views.pack", temp)
        with vm.package.open("wb") as file:
            file.write(f"ERA-LUAU-1 {vm.version}\n".encode())
            for name, script in scripts.items():
                source = f"--!strict\n{script}\n".encode()
                file.write(f"mod {name} 1 {len(source)}\n".encode() + source)
        with vm.profile("probe", "broken", "last"):
            isolation(vm)
            reentrant(vm)
        print("Retained snapshots, validation rollback and nested delivery passed")
        with vm.profile("empty"):
            measure(vm, names, args.iterations)


if __name__ == "__main__":
    main()
