"""Seeded comparisons of the compiled runtime with the 2.306 source release.

These exercise the actual Luau modules without launching the GUI. Simple
facts come directly from the reference files. Compound rules have separate
Python expectations. No reference executable, ERM VM or patch memory is used.
"""
import argparse
from contextlib import contextmanager
import csv
import ctypes as c
import hashlib
import itertools
import json
from pathlib import Path
import random
import re
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import schema


def ctype(t):
    if isinstance(t, schema.Array):
        return ctype(t.item) * t.length
    if isinstance(t, schema.Text):
        return c.c_char * t.capacity
    if isinstance(t, str):
        return records[t]
    return c.c_int32


records = {}
for key, fields in schema.records.items():
    records[key] = type(key, (c.Structure,), {
        "_pack_": 4,
        "_fields_": [(name, ctype(t)) for name, t in fields.items()],
    })


class Reference:
    def __init__(self, path):
        self.root = path
        with (ROOT / "ports.tsv").open(encoding="utf-8") as file:
            self.files = list(csv.DictReader(file, delimiter="\t"))
        for row in self.files:
            content = (path / row["source"]).read_bytes()
            blob = b"blob %d\0" % len(content) + content
            if hashlib.sha1(blob).hexdigest() != row["git_blob"]:
                raise ValueError(f'not the pinned 2.306 source: {row["source"]}')

    def sources(self, name):
        return [self.root / r["source"] for r in self.files if r["implementation"] == name]

    def script(self, name):
        path, = self.sources(name)
        return path.read_bytes().decode("latin1")


class Engine:
    def __init__(self, lib, package, temp):
        self.lib = c.CDLL(str(lib.resolve()))
        self.lib.EraOpenV1.argtypes = [c.c_uint, c.c_char_p, c.c_char_p, c.c_void_p, c.c_void_p]
        self.lib.EraOpenV1.restype = c.c_void_p
        self.lib.EraCloseV1.argtypes = [c.c_void_p]
        self.lib.EraCloseV1.restype = None
        self.lib.EraEmitV1.argtypes = [c.c_void_p, c.c_int, c.c_void_p, c.c_uint,
                                       c.c_void_p, c.c_uint, c.c_void_p]
        self.lib.EraEmitV1.restype = c.c_int
        self.package = package
        self.temp = temp
        self.error = c.create_string_buffer(512)
        self.calls = 0
        self.handle = None

    @contextmanager
    def profile(self, *modules):
        assert self.handle is None
        cfg = self.temp / "mods.cfg"
        cfg.write_text("\n".join(modules), encoding="utf-8")
        v = int(re.search(r"schemaId = 0x([0-9a-f]+)", schema.generate()["era_events.h"])[1], 16)
        self.handle = self.lib.EraOpenV1(v, bytes(self.package), bytes(cfg), None, self.error)
        if not self.handle:
            raise RuntimeError(self.error.value.decode())
        try:
            yield
        finally:
            self.lib.EraCloseV1(self.handle)
            self.handle = None

    def send(self, name, event=None, result=None, **defaults):
        if event is None:
            event = records[name]()
        if result is None:
            result = records[name + "Result"](**defaults)
        before = bytes(event)
        ok = self.lib.EraEmitV1(self.handle, list(schema.events).index(name),
                                c.byref(event), c.sizeof(event), c.byref(result),
                                c.sizeof(result), self.error)
        if not ok:
            raise AssertionError(f"{name} #{self.calls}: {self.error.value.decode()}")
        assert bytes(event) == before
        self.calls += 1
        return result


def scenarios(vm, ref, rng, cases):
    for path in ref.sources("chronicles"):
        s = path.read_text()
        rows = re.findall(r"!#HE(\d+):?L([12])\^([^\^]+)\^;", s)
        assert "!#UN:P5/2;" in s and len(rows) == 2 and rows[0][0] == rows[1][0]
        scenario = int(path.parts[-4])
        campaign = path.parts[-5] + ".h3c"
        for loading in (0, 1):
            name = campaign.swapcase() if loading else campaign
            event = records["Scenario"](name.encode(), scenario, loading)
            result = vm.send("Scenario", event, portrait=-1, maxHeroes=8, maxSkills=8)
            assert result.portrait == int(rows[0][0]) and result.portraitSmall == rows[0][2].encode()
            assert result.portraitLarge == rows[1][2].encode()
    for _ in range(cases):
        index = rng.randint(-1, 25)
        event = records["Scenario"](b"not a Chronicle.h3c", index, rng.randrange(2))
        result = vm.send("Scenario", event, portrait=-1, maxHeroes=8, maxSkills=8)
        assert result.portrait == -1 and result.allowTownless
        assert (result.maxHeroes, result.maxSkills) == (5, 12)


def awards(vm, ref, rng, cases):
    resources = re.findall(r"!!OW:Ri/\(RES_(\w+)\)/d(\d+);", ref.script("wog_first_money"))
    assert len(resources) == 7
    for _ in range(cases):
        e, r = records["NewGame"](), records["NewGameResult"]()
        expected = {}
        for i, seat in enumerate(e.players):
            seat.occupied, seat.human, seat.color = rng.randrange(2), rng.randrange(2), i
            for key, amount in resources:
                attr = key.lower()
                base = rng.randrange(500000)
                setattr(r.bonuses[i], attr, base)
                expected[i, attr] = base + int(amount) * seat.occupied
        vm.send("NewGame", e, r)
        for (i, attr), value in expected.items():
            assert getattr(r.bonuses[i], attr) == value, (i, attr, value)
    script = ref.script("es_advanced_stones")
    increment = int(re.search(r"S\(lvl\)\s+-1\s+\*(\d+)\s+\+e1;", script)[1])
    for _ in range(cases):
        level, base = rng.randint(1, 255), rng.randint(1, 100000)
        r = vm.send("LearningStone", records["LearningStone"](level), experience=base)
        assert r.experience == base + (level - 1) * increment


def saving(vm, ref):
    source, = (ref.root / "Mods/Quick Savings/Lang").glob("*.json")
    text = json.loads(source.read_text(encoding="utf-8-sig"))["eqs"]
    names = [text["end_turn_autosave_name"], text["this_day_savegame_name"], text["quicksave_name"]]
    notices = ["", text["saved_msg"], text["quicksaved_msg"]]
    for key, day, color in itertools.product(range(3), range(1, 8), range(8)):
        r = vm.send("Save", records["Save"](key, day, color))
        assert r.slot == names[key].replace("@day@", str(day)).encode()
        assert r.notice == notices[key].encode()


def limits(vm):
    for limit in [-2147483648, -1, 0, *range(1, 31), 2147483647]:
        with vm.profile(f"es_hero_limit {limit}", f"es_secondary_skills {limit}"):
            for existing in (8, 10, 28):
                r = vm.send("Scenario", portrait=-1, maxHeroes=8, maxSkills=existing)
                assert r.maxHeroes == (limit if 1 <= limit <= 8 else 8)
                assert r.maxSkills == max(existing, min(limit, 28))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("package", type=Path)
    parser.add_argument("release", type=Path)
    parser.add_argument("--seed", type=int, default=2306)
    parser.add_argument("--cases", type=int, default=256)
    args = parser.parse_args()
    if not __debug__ or args.cases < 1:
        parser.error("run with assertions enabled and a positive case count")
    ref = Reference(args.release)
    rng = random.Random(args.seed)
    print(f"Reference verified for {len(ref.files)} files, seed {args.seed}")
    with tempfile.TemporaryDirectory() as work:
        vm = Engine(args.runtime, args.package, Path(work))
        with vm.profile(*(ROOT / "tests/core.cfg").read_text().splitlines()):
            scenarios(vm, ref, rng, args.cases)
            awards(vm, ref, rng, args.cases)
            saving(vm, ref)
        limits(vm)
        print(f"{vm.calls} event comparisons passed")


if __name__ == "__main__":
    main()
