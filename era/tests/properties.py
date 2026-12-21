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
import math
import json
from pathlib import Path
import random
import re
import sys
import tempfile
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import schema
import handlers
import event_cases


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
        # Reject misspelled test fields instead of leaving the game input at zero.
        "__slots__": (),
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
    def __init__(self, lib, package, temp, observations=None, before_event=None):
        self.lib = c.CDLL(str(lib.resolve()))
        self.lib.EraOpenV1.argtypes = [c.c_uint, c.c_char_p, c.c_char_p, c.c_void_p, c.c_void_p]
        self.lib.EraOpenV1.restype = c.c_void_p
        self.lib.EraCloseV1.argtypes = [c.c_void_p]
        self.lib.EraCloseV1.restype = None
        self.lib.EraEmitV1.argtypes = [c.c_void_p, c.c_int, c.c_void_p, c.c_uint,
                                       c.c_void_p, c.c_uint, c.c_void_p]
        self.lib.EraEmitV1.restype = c.c_int
        self.lib.EraHandlesV1.argtypes = [c.c_void_p, c.c_int]
        self.lib.EraHandlesV1.restype = c.c_int
        self.log = None
        if observations is not None:
            callback = c.CFUNCTYPE(None, c.c_char_p)
            self.log = callback(observations.add)
            self.lib.EraTraceV1.argtypes = [c.c_void_p, callback]
            self.lib.EraTraceV1.restype = None
        self.version = int(re.search(r"schemaId = 0x([0-9a-f]+)", schema.generate()["era_events.h"])[1], 16)
        self.package = package
        self.temp = temp
        self.error = c.create_string_buffer(512)
        self.calls = 0
        self.handle = None
        self.before_event = before_event

    @contextmanager
    def profile(self, *modules):
        assert self.handle is None
        cfg = self.temp / "mods.cfg"
        cfg.write_text("\n".join(modules), encoding="utf-8")
        self.handle = self.lib.EraOpenV1(self.version, bytes(self.package), bytes(cfg), None, self.error)
        if not self.handle:
            raise RuntimeError(self.error.value.decode())
        try:
            if self.log is not None:
                self.lib.EraTraceV1(self.handle, self.log)
            yield
        finally:
            self.lib.EraCloseV1(self.handle)
            self.handle = None

    def handlers(self):
        for i, name in enumerate(schema.events):
            if self.lib.EraHandlesV1(self.handle, i):
                yield "on" + name

    def send(self, name, event=None, result=None, **defaults):
        if event is None:
            event = records[name]()
        if result is None:
            result = records[name + "Result"](**defaults)
        before = bytes(event)
        if self.before_event is not None:
            self.before_event(name, before, result)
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


def creature_rules(vm, ref, rng, cases):
    constants = {key: int(value) for key, value in
                 re.findall(r"!#DC\((\w+)\)\s*=\s*(-?\d+);", ref.script("ids"))}

    def pairs(module, command):
        return {constants[a]: constants[b] for a, b in re.findall(
            command + r"\((MON_\w+)\)/\(((?:MON|TOWN)_\w+)\)", ref.script(module))}

    upgrades = pairs("es_additional_upgrades", "U")
    factions = pairs("es_non_neutrals", "O")
    assert len(upgrades) == 20 and len(factions) >= 12
    for i in range(constants["MON_SUPREME_ARCHANGEL"], constants["MON_SACRED_PHOENIX"] + 1):
        factions[i] = i - constants["MON_SUPREME_ARCHANGEL"]
    for i in range(constants["MON_FIRE_MESSENGER"], constants["MON_WATER_MESSENGER"] + 1):
        factions[i] = constants["TOWN_CONFLUX"]
    source = ref.script("es_conflux_balance")
    adjustments = dict(re.findall(r"!!VR\((\w+Growth)\):([+\-]\d+)", source))
    changes = {constants[key]: int(adjustments[name]) for key, name in
               re.findall(r"G\((MON_\w+)\)/\?\((\w+Growth):y\)", source)}
    birds = {constants[m] for m in re.findall(r"P\((MON_\w+)\)", source)}
    assert len(changes) == 8 and len(birds) == 3
    with vm.profile("es_non_neutrals", "es_conflux_balance", "es_additional_upgrades", "es_demonic_rage"):
        for i in range(constants["MON_LAST_WOG"] + 1):
            target = vm.send("HillFort", records["HillFort"](i), upgrade=-1)
            assert target.upgrade == upgrades.get(i, -1), i
            for growth in [1, rng.randint(2, 60)]:
                fight = rng.randrange(100000)
                r = vm.send("Creature", records["Creature"](i, 1), growth=growth, town=-1,
                            fight=fight, alive=True, morale=True)
                assert r.town == factions.get(i, -1), i
                assert r.growth == max(1, growth + changes.get(i, 0))
                assert r.alive == r.morale == (i not in birds)
                assert r.fight == (fight * 110 // 100 if i == constants["MON_HORNED_DEMON"] else fight)
        for _ in range(cases):
            creature = rng.choice([constants["MON_HORNED_DEMON"], rng.randrange(145)])
            power, armor = rng.randint(0, 100), rng.randint(0, 100)
            r = vm.send("MeleeAction", records["MeleeAction"](creature, 7), attack=power, defense=armor)
            times = int(creature == constants["MON_HORNED_DEMON"] and armor > 0)
            assert (r.frenzy, r.attack, r.defense) == (times, power + 3 * times, armor - times)


def combat(vm, ref, rng, cases):
    necro = [0] + [int(v) for v in re.findall(r"!!VRe[1-3]:S(\d+) :100;", ref.script("es_necromancy"))]
    assert len(necro) == 4
    with vm.profile("es_necromancy", "es_creature_specialists", "es_siege_mastery"):
        for rank, kind in itertools.product(range(4), range(2)):
            assert vm.send("Necromancy", records["Necromancy"](rank)).percent == necro[rank]
            for damage in (0, 1, 9, 10, 99, 100, rng.randint(0, 500000)):
                r = vm.send("FortificationDamage", records["FortificationDamage"](kind, rank), damage=damage)
                assert r.damage == damage + rank * damage // 10
        for level in range(1, 101):
            r = vm.send("CreatureSpecialty", records["CreatureSpecialty"](level, 5, False))
            assert r.attack + r.defense == level and r.attack - r.defense == level % 2
            assert r.replace and r.speed == 1
    for modules in itertools.permutations(["es_medicine", "es_health_artifacts"]):
        with vm.profile(*modules):
            for rank, specialist in itertools.product(range(4), range(2)):
                mastery = rank + int(bool(rank and specialist))
                for count in (1, 3, 10):
                    r = vm.send("FirstAid", records["FirstAid"](rank, specialist, count))
                    assert r.minHeal == count * (25 * mastery + 1) and r.maxHeal == r.minHeal + 24 * count
                for alive, a, b, v, elixir in itertools.product(range(2), repeat=5):
                    hp = rng.randrange(1, 1001)
                    e = records["Health"](alive, hp, rank, specialist, a, b, v, elixir)
                    r = vm.send("Health", e, extra=a + b + v * 2)
                    assert r.extra == 0 and r.medicine == mastery * alive
                    assert r.percent == alive * (25 if elixir else 5 * (a + b + v * 2))


def alliances(vm, rng, cases):
    with vm.profile("es_team_ai"):
        for _ in range(cases):
            e = records["EndTurn"](player=rng.randrange(8))
            for ally in e.players:
                ally.alive, ally.human, ally.team = rng.randrange(2), rng.randrange(2), rng.randint(-1, 2)
            result = vm.send("EndTurn", e, sendResourcesTo=-1)
            eligible = [i for i, p in enumerate(e.players) if p.alive and not p.human
                        and p.team == e.players[e.player].team and p.team >= 0]
            target = -1
            if len(eligible) > 1 and e.player in eligible:
                target = eligible[(eligible.index(e.player) + 1) % len(eligible)]
            assert result.sendResourcesTo == target


def hero_windows(vm, ref, rng, cases):
    assert "sss_SetUpSSArray" in ref.script("secondary_skills_scrolling")
    with vm.profile("secondary_skills_scrolling", "wog_rename_town", "wog_rename_hero"):
        for count in range(max(29, cases)):
            e = records["HeroSkills"]()
            learned = sorted(rng.sample(range(28), count % 29))
            for skill in learned:
                e.mastery[skill] = rng.randrange(1, 4)
            pages = max(1, (len(learned) + 7) // 8)
            e.requested = rng.randint(-1, pages)
            page = pages - 1 if e.requested < 0 else (0 if e.requested >= pages else e.requested)
            r = vm.send("HeroSkills", e, pages=1)
            assert r.page == page and r.pages == pages
            expected = learned[page * 8:page * 8 + 8]
            assert list(r.skills) == expected + [-1] * (8 - len(expected))
        for kind, player, owner in itertools.product(range(2), range(8), range(-1, 8)):
            e = records["Rename"](kind, b"First", owner, player)
            r = vm.send("Rename", e)
            assert bool(r.prompt) == bool(r.title) == (player == owner)
            assert bool(r.hint) == (kind == 1 and player == owner)
            if owner == player:
                subject = b"town" if kind else b"hero"
                assert subject in r.prompt and b"First" in r.title


def map_rules(vm, ref, rng, cases):
    amounts = dict((int(level) - 87, int(mana)) for level, mana in re.findall(
        r"!\$OB(\d+);.*?!!FU7978.*?/v1000/(\d+);", ref.script("es_mana_shrines"), re.S))
    assert amounts == {1: 5, 2: 10, 3: 15}
    rules = re.findall(r"\(random\)([<>])(\d+):B(\d+);", ref.script("wog_treasure_chests"))
    assert len(rules) == 2
    with vm.profile("es_mana_shrines", "wog_monolith_toll", "wog_treasure_chests",
                    "es_artifact_market", "wog_no_forts"):
        for roll in range(100):
            expected = 0
            for sign, value, units in rules:
                if (roll < int(value)) if sign == "<" else (roll > int(value)):
                    expected = 500 * int(units)
            assert vm.send("Treasure", records["Treasure"](roll)).gold == expected
        for roll, black in itertools.product(range(5), range(2)):
            r = vm.send("Market", records["Market"](roll, black))
            assert 1 << r.quality == roll // 4 * 2 + 2
        for _ in range(cases):
            level, day = rng.randint(1, 3), rng.randint(1, 6000)
            last, maximum = rng.choice([day, day - 1, 0]), rng.randint(0, 1000)
            mana = rng.randint(0, maximum * 2)
            e = records["Shrine"](level, day, last, mana, maximum)
            r = vm.send("Shrine", e)
            reward = 0 if last == day or mana >= maximum else min(amounts[level], maximum - mana)
            assert r.markVisited and r.restore == reward
            week, ai = (day + 6) // 7, rng.randrange(2)
            cost = (100 - 50 * ai) * week
            gold = rng.choice([0, cost - 1, cost, rng.randrange(100000)])
            r = vm.send("Monolith", records["Monolith"](week, gold, 1 - ai), allow=1)
            assert r.allow == (ai or gold >= cost)
            assert r.toll == (min(gold, cost) if ai else cost)
            assert bool(r.prompt) != bool(ai)
            assert vm.send("StartingTown", records["StartingTown"](ai, 1 - ai, 0)).removeForts
    with vm.profile("wog_no_forts 1"):
        for owner in range(-1, 8):
            for human in range(2):
                r = vm.send("StartingTown", records["StartingTown"](owner, human, 0))
                assert r.removeForts == (owner == -1 or human)

    constants = {key: int(value) for key, value in
                 re.findall(r"!#DC\((\w+)\)\s*=\s*(-?\d+);", ref.script("ids"))}
    with vm.profile("es_neutral_neighborhood", "wog_upgraded_dwellings"):
        rows = re.findall(r"\(type\)=\((MON_\w+)\):C([^;]+);", ref.script("es_neutral_neighborhood"))
        assert len(rows) == 16
        for key, data in rows:
            expected = [constants[s[1:-1]] if s.startswith("(") else int(s) for s in data.split("/")]
            e = records["Dwelling"](constants[key], -1, 0, -1, 0, 3)
            r = records["DwellingResult"]()
            r.creatures[0] = constants[key]
            vm.send("Dwelling", e, r)
            for i in range(3):
                assert r.stock[i + 1] == expected[i + 3] and r.counts[i + 1] == expected[i + 6]
                if expected[i + 3]:
                    assert r.creatures[i + 1] == expected[i]
                if expected[i + 6]:
                    assert r.guards[i + 1] == expected[i]
        for roll, level, target in itertools.product(range(4), range(7), range(7)):
            r = records["DwellingResult"]()
            r.counts[0] = 15
            vm.send("Dwelling", records["Dwelling"](0, 1, level, target, 100, roll), r)
            upgrade = roll == 0 and level == target
            assert r.creatures[0] == upgrade and r.guards[0] == (upgrade and level >= 4)
        for fight in (11999, 12000, 12001):
            r = vm.send("Dwelling", records["Dwelling"](0, 1, 6, 6, fight, 0))
            assert r.creatures[0] == (fight < 12000)


def interactions(vm, ref, rng, cases):
    with vm.profile("es_study_scrolls", "es_disable_necromancy", "es_divest_dwellings",
                    "wog_universal_upgrades", "wog_list_reordering"):
        for level, guild, known in itertools.product(range(1, 6), range(6), range(2)):
            cost = rng.randrange(1, 60)
            e = records["Study"](1, 1, 1, guild, 12, known, level, cost)
            r = vm.send("Study", e)
            assert bool(r.ask) == (not known and level <= guild)
            if r.ask:
                assert r.price == cost * cost * 5 and str(r.price).encode() in r.ask
        for skill, rank, disabled in itertools.product(range(28), range(4), range(2)):
            r = vm.send("SkillClick", records["SkillClick"](skill, rank, disabled))
            assert bool(r.prompt) == (skill == 12 and rank > 0)
            if r.prompt:
                assert r.disable != disabled
        for target, candidate, built in itertools.product((-1, 7), (-1, 8), range(2)):
            e = records["TownUpgrade"](2, candidate, 1, built)
            r = vm.send("TownUpgrade", e, target=target)
            assert r.target == (candidate if built and target < 0 else target)
        for _ in range(cases):
            kind, shift, alt = rng.randrange(2), rng.randrange(2), rng.randrange(2)
            first = rng.randrange(68 if kind else 4)
            selected = rng.randint(first, first + 4)
            r = vm.send("Reorder", records["Reorder"](kind, selected, first, shift, alt), swapWith=-1)
            assert r.swapWith == (-1 if first == selected else 0 if alt else first if shift else -1)
            e = records["Divest"](rng.randrange(100), rng.randrange(2))
            r = records["DivestResult"]()
            for i in range(4):
                e.creatures[i] = rng.randrange(-1, 196)
                r.guards[i] = rng.choice([-1, e.creatures[i], rng.randrange(197)])
                r.counts[i] = rng.randrange(1000) if r.guards[i] >= 0 else 0
                r.stock[i] = rng.randrange(32768)
            old = records["DivestResult"].from_buffer_copy(r)
            vm.send("Divest", e, r)
            assert bool(r.prompt) == (e.multiple or not 80 <= e.subtype <= 88)
            for i in range(4):
                assert r.counts[i] + r.stock[i] == old.counts[i] + old.stock[i]
                swapped = r.prompt and e.creatures[i] >= 0 and old.guards[i] in (-1, e.creatures[i])
                assert r.stock[i] == (0 if swapped else old.stock[i])

    constants = {key: int(value) for key, value in
                 re.findall(r"!#DC\((\w+)\)\s*=\s*(-?\d+);", ref.script("ids"))}
    source = ref.script("wog_battle_extender")
    changed = set()
    for lo, hi, step in re.findall(r"!!DO\(WOG_41_SetCreaturesParams\)/(\d+)/([^/]+)/(\d+):P;", source):
        changed.update(range(int(lo), 1 + (int(hi) if hi.isdigit() else 196), int(step)))
    assert len(changed) == 170
    prices = {constants[c]: (constants[t], int(n)) for c, t, n in re.findall(
        r"!!MA:C\((MON_\w+)\)/\((RES_\w+)\)/(\d+);", source)}
    assert len(prices) == 9
    with vm.profile("wog_battle_extender"):
        for i in range(197):
            level = rng.randrange(8)
            e = records["Creature"](i, level)
            stats = [rng.randrange(1, 500) for _ in range(4)]
            hp, shots, defense, speed = stats
            r = vm.send("Creature", e, hitPoints=hp, shots=shots, defense=defense, speed=speed)
            if i in changed:
                stats = [hp * (16 - level) // 10, shots * 3 // 4, defense * 13 // 10 + 1,
                         speed * 7 // 10 + 1]
            assert [r.hitPoints, r.shots, r.defense, r.speed] == stats
            if i in prices:
                resource, value = prices[i]
                assert r.cost[resource] == sum(r.cost) == value
            else:
                assert not any(r.cost)


def strikes(vm, ref, rng, cases):
    constants = {key: int(value) for key, value in
                 re.findall(r"!#DC\((\w+)\)\s*=\s*(-?\d+);", ref.script("ids"))}
    def mon(key):
        return constants["MON_" + key]
    with vm.profile("es_stunning_boars", "es_cutthroats", "es_battle_dwarves",
                    "es_gnoll_marauders", "es_lizard_warriors", "es_ghost_block",
                    "es_leadership", "es_military_duty", "es_flesheaters"):
        for i in range(cases):
            e = records["AfterHit"]()
            e.attacker, e.defender = mon("BOAR"), mon("BATTLE_DWARF")
            e.defenderHp = rng.randint(1, 150000)
            e.attackerHp = rng.randrange(2 * e.defenderHp)
            e.active, e.ranged = rng.randrange(2), rng.randrange(2)
            e.acted, e.living = rng.randrange(2), rng.randrange(2)
            e.reinforced = rng.randrange(2)
            e.retaliations = rng.randrange(3)
            r = vm.send("AfterHit", e)
            assert r.defense == (2 if e.active and not e.reinforced else 0)
            amount = e.attackerHp * 100 // e.defenderHp
            eligible = e.active and not e.ranged and e.living and (not e.acted or e.retaliations)
            for roll in (0, 99, rng.randrange(100)):
                assert (roll < r.stunChance) == bool(eligible and amount >= roll)
            e.attacker, e.defenderHp = mon("ZOMBIE"), 0
            e.devoured, e.previousHp = rng.randrange(2), rng.randrange(500000)
            e.initialHp = e.attackerHp + rng.randrange(500000)
            r = vm.send("AfterHit", e)
            expected = min(e.initialHp, e.attackerHp + e.previousHp) - e.attackerHp
            assert r.restore == (expected if e.attackerHp and e.devoured else 0)
            dmg = rng.randrange(1, 40000)
            enemy = rng.choice(["WIGHT", "WRAITH", "ARCTIC_SHARPSHOOTER", "LAVA_SHARPSHOOTER", "PIKEMAN"])
            event = records["Damage"](mon("ZOMBIE"), mon(enemy), dmg, rng.randint(1, 35000),
                                      rng.randrange(2), rng.randrange(2), e.ranged, rng.randrange(2))
            r = vm.send("Damage", event, damage=dmg)
            reduction = {"ARCTIC_SHARPSHOOTER": 15, "LAVA_SHARPSHOOTER": 20}.get(enemy, 0)
            assert r.damage == dmg - dmg * reduction // 100
            assert r.blockChance == (30 if not event.simulated and enemy in ("WIGHT", "WRAITH") else 0)
            assert r.devour == (not event.simulated and not event.ranged and event.living
                                and not event.clone and r.damage >= event.targetHp)
            rank, week, count = rng.randrange(4), rng.randint(1, 20), rng.randrange(1, 32768)
            r = vm.send("WeekArmy", records["WeekArmy"](rank, 1, e.living, count, week))
            assert r.growth == (count * rank * 2 // 100 if week > 1 and e.living else 0)

        for flags in itertools.product(range(2), repeat=8):
            ranged, blocked, machine, hero, disabled, count, alive, target = flags
            unit = mon("LIZARD_WARRIOR" if ranged else "GNOLL_MARAUDER")
            e = records["Counter"](0, unit, *flags)
            r = vm.send("Counter", e)
            ok = alive and target and count and not disabled
            assert r.shoot == (ok and ranged and (not blocked or hero))
            assert r.strikeFirst == (ok and not ranged and not blocked and not machine)
        for flags in itertools.product(range(2), repeat=5):
            upgraded, original, faction, base, better = flags
            for value in (11999, 12000):
                e = records["MilitaryDuty"](faction, 0, value, upgraded, original, 1, base, better)
                r = vm.send("MilitaryDuty", e)
                assert r.move == (original and faction and value < 12000 and (better or base and not upgraded))
                assert r.upgrade == (r.move and better)


def magic(vm, ref, rng, cases):
    # Component tooltips in 2.306 differ from the actual commands.
    chances = list(map(int, re.findall(r"!!VRy9&y1[1-4]>0:\+(\d+);",
                                       ref.script("es_critical_sorcery"))))
    assert chances == [5, 10, 15, 50]
    with vm.profile("es_mana_arrow", "es_critical_sorcery",
                    "es_enhanced_resistance", "es_elemental_suppression"):
        for i in range(cases):
            e = records["ManaArrow"](rng.randrange(500), rng.randrange(100), i % 4,
                                     rng.randrange(1000), rng.randint(1, 74), rng.randrange(2))
            r = vm.send("ManaArrow", e)
            proposed = (e.power * e.mana) // 2 + max(e.mastery, 1) * e.mana
            standard = e.standard
            if e.specialist:
                proposed += (proposed * e.level) // 20
                standard = standard * 3 // 2
            assert r.damage == (proposed if proposed > standard else 0)
            assert not r.prompt if r.damage == 0 else str(proposed).encode() in r.prompt

            e = records["MagicDamage"]()
            e.spell, e.base = rng.randrange(70), rng.randrange(12000)
            e.sorcery, e.resistance, e.roll = rng.randrange(4), rng.randrange(4), rng.randrange(100)
            for name, kind in schema.records["MagicDamage"].items():
                if kind is bool:
                    setattr(e, name, rng.randrange(2))
            hit = rng.randrange(1 + e.base * 2)
            result = vm.send("MagicDamage", e, damage=hit)
            chance = (e.sorcery + e.sorcerer) * 10 + sum(
                c * worn for c, worn in zip(chances, (e.collar, e.ring, e.cape, e.magi)))
            critical = bool(hit and e.caster and e.roll < chance)
            raw = (hit * 3 // 2) if critical else hit
            if e.target:
                rank = e.resistance + e.resistant + e.garniture + 2 * e.surcoat + 3 * e.boots
                raw = max(0, raw - rank * e.base // 20)
            assert (result.damage, result.critical) == (raw, critical)
        for args in itertools.product(range(4), *([range(2)] * 4)):
            e = records["Suppression"](*args)
            assert vm.send("Suppression", e).power == sum(args) + e.emblem


def training(vm, ref, rng, cases):
    # Parse all 108 weighted primary skill outcomes from the 2.306 script.
    names = ("Atk", "Def", "Pwr", "Knl")
    gains = {}
    for line in ref.script("es_trained_ai").splitlines():
        if m := re.search(r"&\(class\)=(\d+);", line):
            index = int(m[1])
        if m := re.match(r"\s*!!VR\(bonus(\w+)\)\|(.*):S1;", line):
            for draw in re.findall(r"\(random\)=(\d+)", m[2]):
                gains[index, int(draw)] = names.index(m[1])
    assert len(gains) == 108
    with vm.profile("es_trained_ai", "es_custom_primary",
                    "es_mana_recovery", "es_self_education"):
        for (index, draw), stat in gains.items():
            for difficulty, gate in itertools.product(range(5), range(4)):
                e = records["LevelUp"](0, index, 10, 0, 0, difficulty, gate, draw)
                result = vm.send("LevelUp", e, extra=-1)
                assert result.extra == (stat if gate < difficulty else -1)
                assert result.credit == 0
        for n in range(4):
            e = records["LevelUp"](1, 0, 10, 0, n, 4, 0, 0)
            result = vm.send("LevelUp", e, extra=-1)
            assert result.extra == -1 and result.credit == (100, 125, 150, 200)[n]
        for i in range(cases):
            e = records["StudyMovement"](rng.randrange(5000), rng.randrange(4),
                                          rng.randrange(2), rng.randrange(1, 9),
                                          rng.randrange(1, 30), rng.randrange(20))
            allow = (e.survivors > 1 and (not e.limit or e.level < e.limit)
                     and e.movement > 0 and (e.learning > 0 or bool(e.inTown)))
            award = 10 * e.learning + (5 + e.learning) * e.inTown
            r = vm.send("StudyMovement", e)
            assert (r.consume, r.experience) == (allow, (e.movement // 100) * award if allow else 0)

            e = records["ManaRecovery"](rng.randint(1, 420) * 5, rng.randrange(4),
                                        *(rng.randrange(2) for _ in range(4)), i % 23 == 0,
                                        rng.randrange(5), rng.randrange(6), rng.randrange(2))
            coeff = 1 + e.mysticism + e.charm + 2 * e.talisman + 3 * e.orb + e.difficulty
            if e.mysticism and e.specialist:
                coeff += 1
            base, percent = coeff, 3 * coeff
            if e.visit or e.guild:
                base = percent = 20 * (coeff if e.visit else coeff + e.guild - 1)
            rate = int(c.c_float(c.c_float(e.maximum / 100).value * percent).value)
            expected = e.maximum if e.well else min(e.maximum, max(base, rate))
            assert vm.send("ManaRecovery", e).rate == expected


def movement(vm, ref, rng, cases):
    patches = sorted((int(slot), int(cost)) for slot, cost in
                     re.findall(r"!!UN:C(\d+)/\(UNC_INT\)/(\d+);", ref.script("es_pathfinding")))
    assert len(patches) == 52
    with vm.profile("es_pathfinding", "es_land_navigation"):
        for surface in range(13):
            r = vm.send("TerrainCost", records["TerrainCost"](surface))
            assert list(r.cost) == [cost for _, cost in patches[4 * surface:4 * surface + 4]]
        for rank, specialist in itertools.product(range(4), range(2)):
            r = vm.send("Navigation", records["Navigation"](rank, specialist))
            assert r.board == 600 - 100 * (rank + specialist) and r.seaPercent == 20
        for width in [36, 72, 108, 144, 252]:
            n = width ** 2
            threshold = (n * 15 + 99) // 100
            for count in [0, threshold - 1, threshold, threshold + 1, n]:
                r = vm.send("MapRules", records["MapRules"](n, count))
                assert r.land == (count < threshold)
                assert [i for i, mask in enumerate(r.disableSpells) if mask] == ([0, 1, 7] if r.land else [])
                assert [i for i, mask in enumerate(r.disableArtifacts) if mask] == (
                    [71, 90, 123, 136] if r.land else [])
        for i in range(cases):
            e = records["SailingSkill"]()
            e.university = i % 2
            for skill in rng.sample(range(28), 3):
                e.known[skill] = 1
            r = vm.send("SailingSkill", e)
            assert r.replace == next(k for k in (2, 0, 3, 21) if not e.university or not e.known[k])


def equipment(vm, ref):
    ids = {k: int(v) for k, v in re.findall(
        r"!#DC\((ART_\w+)\)\s*=\s*(\d+);", ref.script("ids"))}
    assembly = re.search(r"!!UN:A15/([^;]+);", ref.script("es_buckler"))[1]
    expected = [ids[k] for k in re.findall(r"\((ART_\w+)\)", assembly)]
    with vm.profile("es_backpack", "es_buckler"):
        r = vm.send("Combination", records["Combination"](0), product=-1)
        assert [r.product, *r.parts[:r.count]] == expected
        for item in range(171):
            r = vm.send("Artifact", records["Artifact"](item), spell=-1)
            assert r.backpackIncome == (109 <= item <= 117 or item == 140)
            if item == 163:
                assert list(r.stats) == [2] * 4 and r.freeAttack and r.spell == 8
            else:
                assert list(r.stats) == [0] * 4 and not r.freeAttack and r.spell == -1
        for flags in itertools.product(range(2), repeat=6):
            e = records["Backpack"](*flags)
            sea = 1500 if e.admiral else 500 * e.captain + 1000 * e.necklace
            land = e.gloves * 300 + e.boots * 600
            assert vm.send("Backpack", e).movement == (sea if e.water else land)


def economy(vm, ref, rng, cases):
    source, = ref.sources("es_treasuries")
    ratios = list(map(int, re.findall(r"^\d+=(\d+)", source.with_suffix(".ini").read_text(
        encoding="latin1"), re.M)))
    assert ratios == [100, 80, 60, 40, 20]
    with vm.profile("es_peons", "es_economy", "es_treasuries", "es_exhaustion"):
        for i in range(cases):
            e = records["Treasury"](rng.randint(1, 4), rng.randint(4, 192),
                                    rng.randrange(2), rng.randrange(5))
            for j in range(8):
                e.assets[j] = rng.randrange(1 << 31)
            r = vm.send("Treasury", e)
            portion = (100 * e.shares) // e.total
            if e.human:
                portion = portion * ratios[e.difficulty] // 100
            assert list(r.take) == [n * portion // 100 for n in e.assets]
            assert all(0 <= n <= have for n, have in zip(r.take, e.assets))

            unit = 139 if i % 2 else rng.randrange(139)
            e = records["Workers"](unit, rng.randrange(5000), rng.randrange(1000), 0)
            workers = vm.send("Workers", e)
            assert workers.gold == e.fight * (5 if unit == 139 else 1) * e.count // 50
            e = records["TownIncome"](rng.randint(1, 4), rng.randrange(2), workers.gold,
                                      rng.randrange(36), 0)
            r = vm.send("TownIncome", e, percent=100)
            assert (r.extra, r.percent) == (e.workers, 100 + 5 * e.estates)
        for width, underground in itertools.product(range(36, 253, 36), range(2)):
            r = vm.send("MineReserve", records["MineReserve"](width, underground))
            base = (width // 36 + underground) * 10
            assert (r.minimum, r.maximum) == (base, 2 * base)
        for resource, rate in enumerate([2, 1, 2, 1, 1, 1, 1000]):
            details = vm.send("MineInfo", records["MineInfo"](resource, 29)).details
            assert str(29 * rate).encode() in details


def cities(vm, ref, rng, cases):
    data = ref.script("es_city_limits")
    horde = {(int(faction), int(level)-1): int(bonus)
             for level, faction, bonus in re.findall(
                 r"!!VRy5(\d)&y1=(\d)/y2=1:\+(\d+);", data)}
    assert len(horde) == 11
    with vm.profile("es_city_limits", "es_hostile_ai", "es_unarmed"):
        rules = vm.send("Scenario", maxHeroes=8, maxSkills=8)
        assert rules.searchDistance == 64000 and rules.unarmedSpeed == 3
        for level in range(5):
            r = vm.send("AIStart", records["AIStart"](level, 1))
            assert r.experience == level**2 * 1000
        for neutral, human, allied in [(1, 0, 0), (0, 1, 0), (0, 0, 0), (0, 1, 1)]:
            r = vm.send("AITown", records["AITown"](neutral, human, allied))
            value = (500000 if neutral else 5000000 if human and not allied else 0)
            assert (r.value, r.radius) == (value, 3 if value else 0)
        for i in range(cases):
            e = records["CityCapacity"](rng.randrange(7), rng.randrange(9), rng.randint(1, 90),
                                        *(rng.randrange(2) for _ in range(4)), rng.randrange(2000),
                                        rng.randrange(2000), rng.randrange(5000), rng.randrange(2),
                                        rng.randrange(5), rng.randrange(2))
            factor = 4 if e.castle else 3 if e.citadel else 2
            limit = (e.growth * factor // 2) * 3
            secondary = (e.town, e.tier) in {(1, 4), (3, 2)}
            if e.secondHorde if secondary else e.horde:
                limit += horde.get((e.town, e.tier), 0)
            result = vm.send("CityCapacity", e, limit=32767)
            assert result.limit == limit
            excess = max(e.basic, e.upgraded, limit) - limit
            assert result.income == (excess * e.fight // 50 // (5 - e.difficulty)
                                     if e.ai and e.workers else 0)


def monsters(vm, ref, rng, cases):
    # Read the exceptional Fortress/Conflux paths separately from the port.
    source = ref.script("es_high_level_monsters")
    rules = [(int(a), int(b), int(c)) for a, b, c in re.findall(
        r"VR\(newMon\)&\(mon\)=(\d+)/\(newMon\)=(\d+):S(\d+);", source)]
    assert len(rules) >= 40
    with vm.profile("es_high_level_monsters", "es_monster_artifacts"):
        for i in range(cases):
            mon, tier = rng.randrange(145), rng.randrange(7)
            roll = i % 100
            e = records["MonsterSeed"](mon, rng.randint(1, 4095), tier, rng.randint(1, 5000),
                                       i % 11, i % 4 == 0, i % 13 == 0, i % 7 == 0,
                                       roll, rng.randrange(12), (i * 13) % 100)
            r = vm.send("MonsterSeed", e, replace=-1)
            offset = 2 * (e.steps % (1 + min(6 - tier, 3)))
            target = -1
            if (roll < 25 and offset and not e.custom and not (e.fixed and e.count == 1)
                    and 0 < e.disposition < 10 and mon <= 129 and mon not in (116, 117)):
                target = mon + offset
                for creature, old, new in rules:
                    if creature == mon and target == old:
                        target = new
            assert r.replace == target, (mon, offset, target, r.replace)
            quality = sum(e.count * e.gold >= n for n in (1000, 3000, 12000, 40000))
            assert r.quality == (quality if e.loot < 25 and e.disposition and not e.artifact else 0)
            n, fv, bigger = rng.randint(1, 4095), rng.randint(1, 30000), rng.randint(1, 60000)
            scaled = vm.send("MonsterCount", records["MonsterCount"](mon, n, fv, target, bigger))
            assert scaled.count == max(1, min(4095, (3 * n * fv + 2 * bigger) // (3 * bigger)))
        for land, art in itertools.product((0, 1), range(144)):
            r = vm.send("DropCandidate", records["DropCandidate"](art, land), accept=True)
            assert r.accept == (art >= 7 and art not in (70, 72, 90, 98)
                                and not (land and art in (71, 123, 136)))
    ini, = ref.sources("es_letting_go")
    percentages = dict((int(k), int(v)) for k, v in re.findall(
        r"^(\d+)=(\d+)", ini.with_suffix(".ini").read_text(), re.M))
    with vm.profile("es_letting_go", "es_monster_resources", "es_monster_artifacts"):
        for i in range(cases):
            e = records["Encounter"](outcome=i % 3, creature=rng.randrange(145),
                count=rng.randint(1, 400), hp=rng.randint(1, 1000), price=rng.randint(1, 7000),
                heroId=0, hero=b"Hero%1", monster=b"Golem", movement=i, artifact=7 if i % 7 == 0 else -1,
                difficulty=i % 5, human=i % 4 != 0, level=rng.randint(1, 45), learning=i % 4,
                specialist=i % 2, mithril=i % 2, phrase=i % 27, group=i % 60, rare=i % 20, favor=1)
            r = vm.send("Encounter", e)
            xp = 0
            if e.outcome == 1 and e.human:
                base = e.count * e.hp * percentages[1 + e.difficulty] // 100
                scale = 100 + 5 * e.learning * (100 + 5 * e.specialist * e.level) // 100
                xp = base * scale // 100
            assert r.experience == xp and r.award == (e.artifact == 7)
            if r.award or e.outcome == 2:
                assert not any(r.resources) and not r.cost
            else:
                value = e.price * e.count // (1 + e.outcome)
                if value >= 24:
                    assert r.cost == 500 and r.resources[6] > 0 and r.collect == (i < 500)
                    if e.human:
                        assert b"Hero%1" in r.result
                    if e.creature == 116:
                        assert sum(r.resources) == value // 10
    with vm.profile("es_neutral_exchange", "es_bargaining"):
        for i in range(cases):
            e = records["DwellingExchange"](subtype=78)
            for slot in range(7):
                e.creatures[slot] = rng.choice((139, 138, 12, 144, -1))
                e.counts[slot] = rng.randrange(1, 250)
            r = vm.send("DwellingExchange", e, slot=-1, creature=-1)
            totals = [sum(n for mon, n in zip(e.creatures, e.counts) if mon == x)
                      for x in (139, 138)]
            assert r.count == (3 * totals[0] + 5 * totals[1]) // 15
            if r.count:
                assert r.creature == 143 and r.remove[r.slot]
                assert list(r.remove) == [m in (139, 138) for m in e.creatures]
        for rank, artifacts in itertools.product(range(4), repeat=2):
            r = vm.send("Bargain", records["Bargain"](rank, artifacts))
            assert r.hostile and r.discount == 10 * (rank + artifacts)


def hero_meetings(vm, ref, rng, cases):
    exchange, upgrades, army = "es_experience_exchange", "es_external_upgrades", "es_balanced_army"
    multiplier = int(re.search(r"VRy2:\*(\d+) \*y1;", ref.script(exchange))[1])
    budget = int(re.search(r"VRy10:S(\d+);", ref.script(army))[1])
    assert "VR(coef:y):S(diff) -1;" in ref.script(upgrades)
    assert "UN:P764/(FALSE)" in ref.script("es")
    with vm.profile(exchange, upgrades, army):
        assert not vm.send("StartingArmy", records["StartingArmy"]()).budget
        for i in range(cases):
            e = records["LevelUp"](scholar=i % 4, level=rng.randint(1, 74))
            bank = vm.send("LevelUp", e, extra=-1).lessons
            assert bank == multiplier * e.level * e.scholar
            e = records["ShareExperience"](credit=bank, mastery=rng.randrange(4),
                movement=rng.randrange(2500), available=rng.randrange(2500), human=i % 2)
            result = vm.send("ShareExperience", e)
            factor = (2 - e.human) * e.mastery
            value = min(bank, factor * min(e.movement, e.available))
            assert result.experience == value and result.cost == value // max(1, factor)
            e = records["ExternalUpgrade"](creature=0, upgrade=1, discount=i % 7 * 10,
                                          human=i % 2, difficulty=rng.randrange(5))
            e.offers[:] = rng.choices(range(-1, 6), k=4)
            r = vm.send("ExternalUpgrade", e, upgrade=-1)
            assert r.upgrade == (1 if 1 in e.offers else -1)
            if r.upgrade >= 0:
                assert r.percent == (90 + e.difficulty * 10 - e.discount if e.human else 0)
            e = records["StartingArmy"](ability=1, subject=8, tier=4, generated=1,
                                       aid=i % 2, artillery=i // 2 % 2, siege=i // 4 % 2)
            defaults = records["StartingArmyResult"]()
            defaults.creatures[:] = (0, 2, 4)
            roster = vm.send("StartingArmy", e, defaults)
            assert list(roster.creatures) == [0, 0, 9]
            assert roster.budget == budget - 750 * e.aid - 1500 * e.artillery - 500 * e.siege
            draw = records["ArmyBudget"](budget=roster.budget, second=rng.randrange(32768),
                                          third=rng.randrange(32768))
            draw.fight[:] = [rng.randint(1, 2000) for _ in range(3)]
            result = vm.send("ArmyBudget", draw)
            remaining = draw.budget
            for index in (2, 1):
                limit = remaining * (3 if index == 2 else 4) // 5 // draw.fight[index] - (index == 1)
                assert max(1, limit // 2) <= result.counts[index] <= max(1, limit)
                remaining = max(1, remaining - result.counts[index] * draw.fight[index])
            assert result.counts[0] == max(1, remaining // draw.fight[0])


def stack_actions(vm, ref, rng, cases):
    death, devils = "es_death_stare", "es_devils_sacrifice"
    ratios = list(map(int, re.search(r"VRv600:C([0-9/]+);", ref.script(death))[1].split("/")))
    assert "VR(percent:y):S(num) *100 :(startNum);" in ref.script(devils)
    with vm.profile(death, devils, "es_interceptors", "es_halflings",
                    "es_grand_maneuver", "es_field_repairs"):
        for i in range(cases):
            e = records["StackAction"](creature=103, count=rng.randint(1, 200),
                distance=rng.randint(1, 16), speed=rng.randint(2, 14), enemy=True, living=i % 11 != 0,
                alternate=True, tier=i % 7, targetHp=rng.randint(1, 500), number=rng.randint(1, 999))
            e.remaining = e.number * e.targetHp - rng.randrange(e.targetHp)
            r = vm.send("StackAction", e)
            if e.distance <= e.speed + 1 and e.living:
                damage = ratios[e.tier] * e.count * e.targetHp // 10
                left, fraction = divmod(max(0, e.remaining - damage), e.targetHp)
                kills = e.number - left - bool(fraction)
                assert r.action == 1 and r.damage == damage and str(kills).encode() in r.hover
            else:
                assert r.action == 0
            e = records["StackAction"](creature=55, count=rng.randrange(1, 101),
                initial=100, hp=200, casts=i % 2, living=True, targetHp=rng.randint(1, 500),
                remaining=rng.randint(1, 20000), computer=i % 5 != 0, tier=i % 7, fight=rng.randrange(15000))
            e.health = 200 * e.count - rng.randrange(200)
            loss = 20000 - e.health
            valid = e.casts and e.count < 100 and (not e.computer or
                (e.count <= 70 and 200 <= e.remaining < loss * 11 // 10 and e.tier < 6))
            r = vm.send("StackAction", e)
            assert r.action == (2 if valid else 0)
            assert r.heal == (min(loss, e.remaining) if valid else 0)
            if e.computer and valid:
                assert r.rank == e.fight // e.targetHp
            e = records["Intercept"](target=169 if i % 7 == 0 else 0, candidate=169,
                count=rng.randint(1, 150), mirror=i % 4 != 0, chance=rng.randint(1, 100),
                roll=rng.randrange(100), reflect=rng.randrange(100))
            r = vm.send("Intercept", e)
            assert r.take == (e.target != 169 and e.mirror and e.roll + 1 <= e.count)
            assert r.redirect == (r.take and e.reflect + 1 <= e.chance)
            e = records["Repair"](siege=i % 4, artillery=i // 4 % 4, aid=i // 16 % 4,
                                  subject=20, ability=i % 2, cost=rng.randint(1, 4000), gold=rng.randrange(8000))
            points = e.siege + e.artillery + e.aid + (e.ability == 0)
            rate = 220 - 20 * points
            r = vm.send("Repair", e)
            assert r.repair == (points > 0 and e.gold >= e.cost * rate // 100)
            if r.repair:
                assert r.time == 2 * rate and r.gold == e.cost * rate // 100
        for direct, disabled in itertools.product(range(2), repeat=2):
            assert vm.send("AvoidSpell", records["AvoidSpell"](138, 1-direct, disabled)).evade == 1-direct
        for distance, human, prior in itertools.product(range(3), range(2), range(2)):
            e = records["Maneuver"](19, True, True, human, distance, prior)
            assert vm.send("Maneuver", e).extra == (distance == 1 and human and not prior)


def sites(vm, ref, rng, cases):
    skeleton = "es_skeleton_artifacts"
    scholar = "es_scholars"
    source = ref.script(skeleton)
    base = list(map(int, re.search(r"VRy10:C([0-9/]+);", source)[1].split("/")))
    assert "VRy2&y1<50:" in source and "VRy2&y1>=85:" in source
    assert "VRy9:Sy4 +1 *500 *y15 :10" in ref.script(scholar)
    with vm.profile(skeleton, scholar, "es_mills_and_gardens"):
        for i in range(100):
            assert vm.send("Corpse", records["Corpse"](i)).quality == 1 + (i >= 50) + (i >= 85)
        for land, roll in itertools.product(range(2), range(32)):
            assert vm.send("Obelisk", records["Obelisk"](land, roll)).lesson == (
                6 if land and roll == 9 else roll)
        for i in range(cases):
            e = records["Guardian"](1 + i % 3, i % 5, rng.randrange(1, 1501))
            r = vm.send("Guardian", e)
            stats = [v * (100 + e.day * e.difficulty) // 100 for v in base]
            stats[6] = min(stats[6], 5)
            assert [r.attack, r.defense, r.speed, r.hp, r.minimum, r.maximum, r.spells, r.counters] == stats
            assert r.monster == 57 and r.free and r.twice == (e.quality > 1) and r.around == (e.quality > 2)
            hp = rng.randint(1, r.hp)
            summoned = vm.send("Reinforce", records["Reinforce"](hp, r.spells))
            assert summoned.count == hp // 5 and summoned.creature == 56
            e = records["Scholar"](kind=i % 3, topic=0, level=rng.randrange(1, 6), mastery=i % 4,
                full=i % 7 == 0, book=i % 5 != 0, wisdom=rng.randrange(4),
                known=i % 11 == 0, gold=rng.randrange(5001), discount=10 * rng.randrange(7))
            r = vm.send("Scholar", e)
            price = (250, (e.mastery + 1) * 500, e.level ** 2 * 200)[e.kind] * (10 - e.discount // 10) // 10
            eligible = (True, e.mastery < 3 and (e.mastery != 0 or not e.full),
                        e.book and e.wisdom >= e.level - 2 and not e.known)[e.kind]
            assert r.price == price and r.learn == (eligible and e.gold >= price)
            e = records["Harvest"](i % 3, rng.randrange(-1, 8), rng.randrange(-1, 8),
                                   i % 5 == 0, i % 2, 6, 500 if i % 4 else 0)
            r = vm.send("Harvest", e)
            owner = -1 if e.defeated else e.owner
            if e.visitor != -1 and (owner == -1 or not e.allied):
                owner = e.visitor
            assert r.owner == owner
            assert r.deliver == (owner >= 0 and e.amount > 0 and e.visitor in (-1, owner))


def new_factions(vm, ref, rng, cases):
    kingdom = "es_tyrant"
    hidden = "es_hidden_enemies"
    cover = "es_cover_of_darkness"
    assert "VR(gold:y):S(coef) *10000" in ref.script(kingdom)
    assert "VRy4:+1 *5;" in ref.script(hidden) and "VRx4&y2=0:*2" in ref.script(hidden)
    with vm.profile(kingdom, hidden, cover):
        for used, remaining, known, seen in itertools.product(range(2), range(3), range(2), range(2)):
            e = records["Cover"](used, seen, known, remaining, False)
            r = vm.send("Cover", e)
            assert r.days == (2 if not used and remaining < 2 else 0)
            assert (b"(Visited)" in r.hint) == bool(used and seen)
            assert (b"once per week" in r.hint) == bool(known)
        for towns, diff, limit in itertools.product((0, 1, 7, 72), range(5), (1, 2, 5, 8)):
            e = records["Tyrant"](diff, towns, limit, b"Blue")
            r = vm.send("Tyrant", e)
            assert r.take == bool(towns)
            if r.take:
                assert r.heroes == min(limit, diff + 2)
                assert r.resources.gold == (diff + towns) * 10000 and b"Blue" in r.message
                assert r.resources.wood == r.resources.ore == (diff + towns) * 5
                assert r.resources.sulfur == r.resources.crystal == (diff + towns) * 3
        for diff, human, fort in itertools.product(range(5), range(2), range(2)):
            e = records["Raid"](29, human, fort, diff)
            frequency = 0
            for roll in range(100):
                e.roll = roll
                r = vm.send("Raid", e)
                frequency += r.invade
                if r.invade:
                    assert r.experience == 7250 and r.weeks == r.tier == 5
            assert frequency == (5 * (1 + diff) if human else 10) * (2 - fort)
        for i in range(cases):
            e = records["Raid"](day=rng.randrange(1, 1600))
            raid = vm.send("Raid", e)
            assert raid.invade == (e.day >= 29 and e.day % 7 == 1)
            if not raid.invade:
                continue
            army = records["RaiderArmy"](raid.weeks, raid.tier)
            army.base[:] = range(0, 14, 2)
            army.upgrades[:] = range(1, 15, 2)
            army.growth[:] = [12, 9, 7, 6, 4, 2, 1]
            army.upgraded[:] = [rng.randrange(2) for _ in range(7)]
            army.rolls[:] = [rng.randrange(32768) for _ in range(7)]
            result = vm.send("RaiderArmy", army)
            for slot in range(7):
                if slot <= raid.tier:
                    assert result.creatures[slot] == 2 * slot + army.upgraded[slot]
                    assert 0 <= result.counts[slot] <= army.growth[slot] * raid.weeks
                else:
                    assert result.counts[slot] == 0


def random_rules(vm, ref, rng, cases):
    randomizer = "es_randomizer"
    sacrifice = "es_sacrifice"
    ini, = ref.sources(randomizer)
    defaults = {int(k): int(v) for k, v in re.findall(
        r"^(\d+)=(\d+)", ini.with_suffix(".ini").read_text(encoding="latin1"), re.M)}
    assert defaults == {100: 1, 1: 300, 2: 300, 3: 300, 4: 300, 5: 300, 6: 400, 7: 1}
    rates = list(map(int, re.findall(r"VRy11&y11=\d:S(\d+);", ref.script(sacrifice))))
    assert rates == [80, 100, 130, 160, 200]
    amounts = {int(k): int(v) for k, v in re.findall(r"VRy2&y4=(\d+):S(\d+);", ref.script(sacrifice))}
    assert len(amounts) == 4
    with vm.profile(sacrifice, randomizer):
        for i in range(cases):
            e = records["Sacrifice"](phase=i % 3, difficulty=i % 5, playerLevel=i % 25,
                opponentLevel=rng.randrange(1, 40), mana=rng.randrange(101), capacity=100,
                learning=i % 4, item=1, spell=19, level=1 + i % 5, passId=i // 3 % 3)
            r = vm.send("Sacrifice", e)
            valid = (True, e.passId == 0 and e.mana < 20,
                     e.playerLevel <= e.opponentLevel + 10 - e.passId * 5 and
                     e.mana < (40 + 20 * e.passId))[e.phase]
            factor = rates[e.difficulty] if e.phase else 100
            assert r.consume == valid and r.mana == (15 * e.level * factor // 100 if valid else 0)
            e.item, e.spell, e.level = 156, -1, 0
            r = vm.send("Sacrifice", e)
            assert r.consume == (e.phase == 0 or (e.phase == 1 and e.passId == 1))
            if r.consume:
                assert r.move == factor * 5 and r.days == 3 * factor // 100
            e.item, e.quality, e.component = 35, 2 << (i % 4), i % 7 == 0
            r = vm.send("Sacrifice", e)
            assert r.consume == (e.phase == 0 or (e.phase == 1 and e.passId == 2 and
                e.playerLevel < 15 and not e.component and e.quality <= 4))
            if r.consume:
                xp = amounts[e.quality] * (100 + 5 * e.learning) // 100
                assert r.experience == xp * factor // 100
            size = rng.randint(1, 90)
            roll = rng.randrange(32768)
            spread = defaults[6]
            r = vm.send("VaryGrowth", records["VaryGrowth"](0, size, roll), growth=size)
            offset = int(size * (roll * (2 * spread + 1) // 32768 - spread) / 1000)
            assert r.paired and r.growth == size + (offset if size * spread >= 1000 else 0)
            e = records["TownBan"](i % 2, i % 5, i % 9, rng.randrange(1000), i // 9 % 9)
            r = vm.send("TownBan", e, building=-1)
            chance = defaults[3] * rates[e.difficulty] // 100 if e.human else defaults[4]
            assert (r.building >= 0) == (e.roll < chance)
            if r.building >= 0:
                assert r.building in (2, 3, 4, 15, 22, *range(37, 44))
            e = records["MineGuard"](i % 7, rng.randrange(1000), 36 * (1 + i % 4), 1 + i % 2, i % 2)
            e.draws[:] = [rng.randrange(32768) for _ in range(3)]
            r = vm.send("MineGuard", e)
            assert any(r.counts) == (e.resource not in (0, 2) and e.roll < defaults[5])
            if any(r.counts):
                small = 2 * (e.width * e.layers // 32)
                for j, count in enumerate(sorted(r.counts)):
                    assert small << j <= count <= small << (j + 1)
        for ability, pick in itertools.product(range(28), range(9)):
            e = records["StartSkills"](ability=0, subject=ability, faction=4, second=pick)
            r = vm.send("StartSkills", e)
            assert r.first == ability and r.second not in (4, 6, 7)
            assert r.book == (18 in (r.first, r.second))


def dragon_towns(vm, ref, rng, cases):
    module = "es_dragon_towns"
    prices = [list(map(int, row.split("/"))) for row in re.findall(
        r"SN:V\(requiredResourcesList\)/0/([0-9/]+);", ref.script(module))]
    assert len(prices) == 4
    with vm.profile(module):
        used, names = 0, set()
        for i in range(max(144, cases)):
            e = records["DragonTown"](i % 9, rng.randrange(48), True, used=used, roll=rng.randrange(32768))
            cost = prices[[3, 2, 3, 0, 0, 1, 2, 1, 0][e.faction]]
            e.stock[:] = cost
            r = vm.send("DragonTown", e)
            assert r.build and list(r.price) == cost and r.fort == r.guild == 3
            if len(names) == 16:
                names.clear()
                assert used == 65535
            assert r.name and r.name not in names
            names.add(r.name)
            used = r.names
            assert used.bit_count() == len(names)
            if i % 3 == 0:
                e.towns = rng.randint(48, 72)
            elif i % 3 == 1:
                e.clear = False
            else:
                e.stock[rng.randrange(7)] -= 1
            r = vm.send("DragonTown", e)
            assert not r.build and r.message


def bank(vm, ref, rng, cases):
    script = ref.script("es_leprechaun_bank")
    assert "VRy3:*-1 +6;" in script and "VRx6:Sx7 :10;" in script
    assert "VR(debt:y):S(amount) *30 :100 +(amount);" in ref.script("wog_bank")
    with vm.profile("es_leprechaun_bank", "wog_bank"):
        for _ in range(cases):
            day, difficulty = rng.randint(1, 2000), rng.randrange(5)
            e = records["CreditLimit"](day, difficulty)
            for arr in (e.halls, e.mines, e.silos, e.items, e.producers):
                arr[:] = [rng.randrange(10) for _ in arr]
            e.grails, e.estates = rng.randrange(4), rng.randrange(25)
            c = vm.send("CreditLimit", e, divisor=1)
            assert c.divisor == 6 - difficulty
            gold = 8 - difficulty + day // 14 + (e.mines[6] + e.producers[6]) * 2
            gold += sum(a*b for a, b in zip(e.halls, (2, 2, 4, 8))) + e.estates + 20*e.grails
            assert c.limit[6] == 500*(gold + sum(a*b for a, b in zip(e.items[6:], (8, 6, 4))))
            kind, resource, offer = rng.randrange(4), rng.randrange(7), rng.randrange(7)
            limit, rate = c.limit[resource], rng.randint(1, 9)
            debt, stock, cost = (rng.randrange(2*limit+1) for _ in range(3))
            loan = records["Loan"](kind, resource, offer, limit, stock, debt, cost, rate)
            r = vm.send("Loan", loan, divisor=rate)
            if kind == 3:
                assert r.repay == (debt if stock >= debt else 0)
                assert r.divisor == rate + int(r.repay*2 >= limit)
            elif kind == 2:
                assert r.receive == ((2*limit-debt)//500*500 if resource == 6 else 0)
            elif kind == 1:
                assert r.receive == (cost-stock if 0 < cost-stock <= limit-debt else 0)
            else:
                assert 0 <= r.receive <= max(0, limit-debt)
                if resource == 6:
                    assert r.receive % 500 == 0
            assert r.owe == r.receive + (r.receive*(1+(kind == 2)) + rate-1)//rate
            assert r.daily == (r.owe + 9)//10
            cash = stock if resource == 6 else rng.randrange(5000)
            due = rng.randrange(limit+1)
            payment = records["Installment"](resource, debt, due, rate, stock, cash)
            r = vm.send("Installment", payment, divisor=rate)
            assert r.pay == min(stock, debt, due)
            fine = (min(debt, due)-r.pay) * (50 if resource in (0, 2) else 100)
            assert r.penalty == min(fine, cash-r.pay*(resource == 6))
            assert r.divisor == max(1, rate-int(fine > r.penalty))
            cap = (day+49)*100 if resource == 6 else 5 + day//14
            amount = rng.randint(1, cap+2)
            r = vm.send("Lending", records["Lending"](0, day, resource, stock, 0, amount))
            assert r.maximum == cap and r.receive == (amount if amount <= cap else 0)
            assert r.debt == 13*r.receive//10
            r = vm.send("Lending", records["Lending"](1, day, resource, stock, debt))
            assert r.pay == min(stock//2, debt) and r.debt + r.pay == debt


def stack_experience(vm, ref, rng, cases):
    script = ref.script("es_battle_experience")
    assert "VRy3:-v1 *20;" in script and "VRy3::y18 :y4;" in script
    assert "M500;" in ref.script("wog_seventh_experience")
    assert "/4/?" in ref.script("wog_banner_orders")
    with vm.profile("es_battle_experience", "wog_seventh_experience", "wog_basic_ranks", "wog_banner_orders"):
        setup = vm.send("Scenario", portrait=-1, maxHeroes=8, maxSkills=8)
        assert setup.halfSeventh and setup.basicRanks
        for _ in range(cases):
            unit = rng.choice([56, 57, 132, 150, 196, rng.randrange(145)])
            tier, count, value = rng.randint(1, 7), rng.randint(1, 900), rng.randint(0, 250000)
            human, difficulty, elite, half = rng.randrange(2), rng.randrange(5), rng.randrange(2), rng.randrange(2)
            start, standard = rng.randint(0, 17500), rng.choice([5, rng.randrange(-1, 9)])
            e = records["BattleExperience"](unit, tier, count, value, human, difficulty, elite,
                                            half, start, standard)
            r = vm.send("BattleExperience", e)
            advanced = unit in {*range(132, 136), *range(150, 159), *range(160, 164), 196}
            limit = 147000 if advanced else tier*17500
            reserve = 14700 if advanced else (12250, 21000, 26250, 28000, 26250, 21000, 12250)[tier-1]
            assert r.maximum == limit + reserve
            factor = 500 if unit in (56, 57) or (tier == 7 and half) else 1000
            raw = value * (30 if standard == 5 else 20) * (1 if human else difficulty+1)
            gained = raw*factor//(1000*count*(8 if elite else tier))
            assert r.experience == min(r.maximum, start+gained)
            thresholds = [x*limit//17500 for x in itertools.accumulate(
                [1000, 1000, 1200, 1400, 1600, 1800, 2000, 2200, 2500, 2800])] + [r.maximum]
            assert r.rank == sum(step <= r.experience for step in thresholds)
            assert r.nextRank == thresholds[min(r.rank, 10)]
            order = records["BannerOrders"](rng.randrange(11))
            order.saved[:] = [rng.randrange(9) for i in range(7)]
            order.equipped[:] = [rng.randrange(-1, 9) for i in range(7)]
            b = vm.send("BannerOrders", order)
            assert b.remember == (order.action == 9)
            choices = [order.action]*7 if order.action < 9 else (
                order.saved if order.action == 10 else order.equipped)
            for i, current in enumerate(order.equipped):
                assert b.options[i] == (-1 if current == -1 else choices[i])


def remagic(vm, ref, rng, cases):
    script = ref.script("es_remagic")
    initial = {int(row[0]): list(map(int, row[1:])) for row in
               re.findall(r"!!HE(\d+):F(\d+)/(\d+)/(\d+)/(\d+) I(\d+);", script)}
    assert len(initial) == 28 and "VR(totalHp:y):S(spellPwr) *(spellEffect) +(skillLevelEffect);" in script
    with vm.profile("es_remagic"):
        for i in range(156):
            h = vm.send("HeroSetup", records["HeroSetup"](i, 0))
            assert [*h.primary, h.mana] == initial.get(i, [0]*5)
        for i in range(81):
            t = vm.send("Spell", records["Spell"](i))
            assert 0 <= t.level <= 5 and t.damage == (i in (11, 13))
            if i == 9:
                assert list(t.effect) == [100, 80, 60, 40] and list(t.cost) == [40, 35, 30, 25]
            elif i == 55:
                assert list(t.effect) == [20, 30, 40, 50]
        for _ in range(cases):
            school, power, level = rng.randrange(66, 70), rng.randrange(100), rng.randrange(4)
            factor, effect, hp, orb = 120, 120*(level+2), rng.randint(1, 200), rng.randrange(2)
            e = records["CastEffect"](school, power, level, factor, effect, orb, 164, hp)
            r = vm.send("CastEffect", e, creature=114)
            total = power*factor + effect
            if orb:
                total += total//2
            assert r.quantity == (total+hp-1)//hp and r.creature == 164
            count = rng.randrange(1, 120)
            health, damage = hp*count-rng.randrange(hp), rng.randrange(count*hp+10)
            skill, specialist = rng.choice([20, 30, 40, 50]), rng.randrange(2)
            d = records["Damage"](0, 1, damage, health, unitHp=hp, slayer=skill,
                                  slayerSpecialist=specialist, indirect=rng.randrange(2))
            r = vm.send("Damage", d, damage=damage)
            left = max(health-damage, 0) % hp
            extra = left if not d.indirect and left*100//hp <= skill+10*specialist else 0
            assert r.damage == damage+extra


def third_class(vm, ref, rng, cases):
    script, = ref.sources("es_third_class")
    groups = {}
    for raw in script.with_suffix(".ini").read_text(encoding="latin1").splitlines():
        line = raw.partition(";")[0].strip()
        if line.startswith("["):
            data = groups[line.strip("[]")] = {}
        elif "=" in line:
            key, value = line.split("=")
            data[int(key)] = int(value)
    with vm.profile("es_third_class"):
        for i in range(28):
            r = vm.send("ClassIdentity", records["ClassIdentity"](0, 0, i))
            assert r.path == groups["ss types"][i] and r.removeBook == (i == 27)
        for _ in range(cases):
            faction, path = rng.randrange(9), rng.randrange(3)
            key = (faction+1)*10 + path
            area = [int(c) for c in str(groups["rates"][faction])]
            rate = [a+int(b) for a,b in zip(area, str(groups["rates"][9+path]))]
            e = records["SkillChoices"](faction, path, rng.randrange(2), rng.randrange(2), rng.randrange(2))
            e.limit = rng.randint(8, 28)
            for i in rng.sample(range(28), rng.randint(0, e.limit)):
                e.mastery[i] = rng.randrange(1, 4)
            e.rolls[:] = [rng.randrange(100) for i in e.rolls]
            e.picks[:] = [rng.randrange(32768) for i in e.picks]
            e.ai = rng.randrange(3)
            r = vm.send("SkillChoices", e)
            draw = e.rolls[0] % 19
            assert r.primary == sum(draw >= p for p in itertools.accumulate(rate[:3]))
            choices = [s for s in r.options if s != -1]
            assert len(set(choices)) == len(choices)
            assert choices == r.options[:len(choices)]
            if e.warfare:
                assert len({10, 20, 27}.intersection(choices)) <= 1
            full = sum(m > 0 for m in e.mastery) == e.limit
            for s in choices:
                assert 0 <= e.mastery[s] <= 2
                if e.mastery[s] == 0:
                    assert not full and s != groups["forbidden skills"][key]
                    assert s != (6 if faction == 4 else 12) and (not e.land or s != 5)
            if e.human or e.ai >= len(choices):
                assert r.selected == 0
            else:
                assert r.selected == e.ai
            fav = groups["class skills"][key]
            if e.rolls[4] < groups["class skills"][1] and e.mastery[fav] in (1, 2):
                assert choices[0] == fav


def rebirth(vm, ref, rng, cases):
    script = ref.script("es_mortal_heroes")
    assert "VRy11:R0/1/2 -y2;" in script and "VRy3:Sy2 *l *5 :100 +y2;" in script
    with vm.profile("es_mortal_heroes"):
        for _ in range(cases):
            e = records["Rebirth"](rng.randrange(18), rng.randrange(2), rng.randrange(2), rng.randrange(3) == 2)
            e.primary[:] = [rng.randrange(2) for _ in range(4)]
            e.alternate, e.special = rng.randrange(2), rng.randrange(2)
            e.draw, e.extra = rng.randrange(616), rng.randrange(210)
            e.units[:] = [e.profession//2*14 + j*2 for j in range(7)]
            e.flags[:] = [rng.randrange(8) for j in range(7)]
            e.banned[:] = [rng.random() < 0.1 for j in range(28)]
            e.unavailable[:] = [rng.random() < 0.1 for j in range(27)]
            e.schools[:] = [rng.randrange(16) for j in range(27)]
            r = vm.send("Rebirth", e, second=-1, upgrade=-1, spell=-1)
            bias = 0 if e.wanderer else (1 if e.profession % 2 else -1)
            base = [1-bias, 1-bias, 2+bias, 2+bias]
            assert list(r.primary) == [a+b for a,b in zip(base, e.primary)]
            assert r.book == (bias == 1)
            if not r.retry:
                if not e.alternate:
                    assert r.ability == 0 and not e.banned[r.subject] and r.mastery[r.subject] == 2
                elif bias == -1:
                    assert r.ability in (1, 6)
                    assert r.subject == (146 if e.draw%8 == 7 else e.units[e.draw%8])
                    if r.ability == 6:
                        assert r.upgrade >= 0 and r.second == r.subject + 1
                elif not bias:
                    assert r.ability == 2 and r.subject == e.draw % 7 and r.mastery[13] == 1
                else:
                    assert r.ability == 3
                    if r.spell >= 0:
                        assert r.spell == r.subject and not e.unavailable[r.spell]
                    else:
                        assert r.subject == e.draw%11-7
                assert 1 <= sum(r.mastery) <= 2
            aura = rng.randrange(4)
            r = vm.send("BattleTraits", records["BattleTraits"](3, aura),
                        attack=11, defense=23, low=5, high=8, speed=9)
            assert [r.attack, r.defense, r.high, r.speed][aura] == (5, 11, 5, 4)[aura]
            level, damage = rng.randrange(1, 75), rng.randrange(100000)
            r = vm.send("MagicDamage", records["MagicDamage"](17, damage, 1, 0,
                        rebornLevel=level), damage=damage)
            assert r.damage == damage + level*damage//20


def bounties(vm, ref, rng, cases):
    script = ref.script("es_bounty_hunting")
    assert "VRy2:Sy1 *1300;" in script and "VRy3:Sy1 -1 :7 +1 *750;" in script
    with vm.profile("es_bounty_hunting"):
        for _ in range(cases):
            day, tiles, active = rng.randint(1, 1500), rng.randint(1296, 80000), rng.randrange(9)
            cooldown, human, roll = max(0, day+rng.randint(-6, 2)), rng.randrange(2), rng.randrange(100)
            rule = records["Bounty"](day, tiles, active, cooldown, human, roll)
            r = vm.send("Bounty", rule)
            assert r.spawn == (day >= 8 and day >= cooldown and human and roll+1 <= 25
                               and active < min(8, tiles//5000 + 1))
            if r.spawn:
                assert r.reward == (day+6)//7*750 and r.nextDay == day + 3
                assert r.equipment == (day+27)//28 and r.patrol == 10 and r.experience == day*300
            army = records["RogueArmy"](day)
            army.draws[:] = [rng.randrange(100) for _ in range(4)]
            army.fight[:] = [rng.randint(30, 20000) for _ in army.fight]
            army.knowledge, army.wisdom = rng.randrange(1, 100), rng.randrange(4)
            r = vm.send("RogueArmy", army)
            remaining = 1300 * day
            for i, draw in enumerate(army.draws):
                town, slot = divmod(draw, 10)
                unit = 14*town+slot + 11*(town == 9)
                unit = {120:123, 121:127, 145:125, 146:129}.get(unit, unit)
                assert r.units[i] == unit
                number = max(1, min(32767, remaining//((4-i)*army.fight[unit])))
                assert r.counts[i] == number
                remaining -= number*army.fight[unit]
            e = records["BountyReward"](rng.randrange(2), human, rng.randint(1, 50), rng.randint(1, 50), 750)
            r = vm.send("BountyReward", e)
            assert r.offer == (human and e.freeSlot)
            assert r.hire == (not human and e.freeSlot and (e.loser > e.winner or e.loser >= 15))
            assert r.payment == 750


def achievements(vm, ref, rng, cases):
    script = ref.script("es_achievements")
    effects = {int(i): int(v) for i, v in re.findall(r"VRx3&x1=(\d+):S(\d+) \*x2;", script)}
    assert len(effects) == 15 and "VRy1:S20000;" in script and "VRy1:*2;" in script
    intervals = (3, 5, 1, 3, 3, 2, 20000, 20000, 20000, 1, 1, 1, 2, 2, 3)
    with vm.profile("es_achievements"):
        for i, interval in enumerate(intervals):
            targets = [interval * (2**j if 6 <= i <= 8 else j+1) for j in range(9)]
            for n in range(1, max(10, cases//8)+1):
                progress = targets[n-1]-1 if n <= 9 else rng.randint(0, targets[-1])
                gain = 1 if n <= 9 else rng.randint(-1 if i == 10 else 0, interval)
                roll, human, level = rng.randrange(100), rng.randrange(2), rng.randrange(5)
                e = records["Achievement"](i, b"Catherine", progress, gain, human, level, roll, 1)
                r = vm.send("Achievement", e)
                before = sum(progress >= target for target in targets)
                rank = sum(progress + gain >= target for target in targets)
                assert r.rank == rank and r.increase == (rank > before)
                assert r.progress == max(0, min(progress+gain, targets[-1]))
                active = min(9, before + (level if before and not human else 0))
                effect = effects[i] * (0 if not human and 6 <= i <= 8 else active)
                assert r.effect == effect and bool(r.title) and b"@Effect@" not in r.message
                if i == 1:
                    assert r.extra == (active//4 + int(roll//25 < active%4))
                if i >= 10:
                    assert r.trigger == (roll < effect)


def night(vm, ref, rng, cases):
    script = ref.script("es_nightly_scouting")
    dx, dy = [0]*25, [0]*25
    for axis, index, value in re.findall(r"VRy([12])&x16=(\d+):([+-]\d+);", script):
        (dx if axis == '1' else dy)[int(index)-1] = int(value)
    assert len(set(zip(dx,dy))) == 25
    assert "VR(maxEvents:y):S(level) +1 *(size) *(size) :36;" in script
    with vm.profile("es_nightly_scouting"):
        for level, scope, glass in itertools.product(range(4), range(2), range(2)):
            area = rng.choice((36,72,108,144))**2 * rng.choice((1,2))
            r = vm.send("NightPatrol", records["NightPatrol"](area, level, scope, glass))
            n = 5 + (level+scope+glass)*4
            assert r.attempts == area//36 and r.radius == n
            assert list(r.dx[:n]) == dx[:n] and list(r.dy[:n]) == dy[:n]
        for k in range(max(18, cases)):
            e = records["NightSeed"](rng.randint(2, 650), artifact=9, rarity=rng.choice((2,4)))
            for i in range(126):
                e.troops[i] = i
            e.draw[0] = kind = k % 9
            for i in range(1, 9):
                e.draw[i] = rng.randrange(32768)
            placed = vm.send("NightSeed", e)
            s = placed.site
            assert placed.place and s.kind == kind
            fight = records["NightEncounter"](s, rng.randrange(2), e.day, mana=rng.randrange(150),
                        movement=rng.randrange(2600), offer=73, price=8000, rarity=4)
            for i in range(197):
                fight.fight[i] = 100+i
                fight.hp[i] = 20+i
            for i in range(8):
                fight.funds[i] = rng.randrange(80 if i!=6 else 20000)
                fight.roll[i] = rng.randrange(32768)
            for i in range(7):
                fight.troops[i] = records["Company"](i, 25, i, 100+i, 10, 100, i*100, 17500, 1, 1, 0)
            r = vm.send("NightEncounter", fight)
            assert all(x <= y for x,y in zip(r.take, fight.funds))
            assert r.spendMana <= fight.mana
            if kind == 0:
                assert r.consume and r.give[s.resource] == (5+e.draw[2]%9)*(
                    200 if s.resource==6 else 2 if s.resource in (0,2) else 1)
                assert r.count == (15+e.draw[4]%11 if fight.human else 0)
            elif kind in (1, 3, 8):
                assert r.consume == (fight.funds[s.resource] >= s.quantity)
                if r.consume:
                    assert r.take[s.resource] == s.quantity // (2 if kind == 8 and not fight.human else 1)
                    if kind == 3:
                        assert r.spendMovement == r.points*300
            elif kind == 2:
                if r.consume:
                    assert r.train and r.slot >= 0 and r.spendMovement == fight.movement
            elif kind == 4:
                assert r.consume == (fight.mana >= 20*s.quantity)
                assert r.give[7] == 0
            elif kind == 5:
                assert r.consume and r.exchange > 0 and 1 <= r.amount <= 25
            elif kind == 6:
                amounts = [v//b for v,b in zip(fight.funds, (2,1,2,1,1,1,1000))]
                resource = amounts.index(min(amounts))
                value = fight.price * s.quantity//100 * 5//4
                assert r.consume and r.sell and r.give[resource] == (
                    value//500*500 if resource == 6 else value//400 if resource in (0,2) else value//800)
            else:
                assert r.consume and r.aided == 3*e.day+1
                if fight.human:
                    assert r.count == r.aided * (100+s.unit)*s.quantity//3//(100+s.other)+1
            r = vm.send("Assassins", records["Assassins"](k, k%100))
            assert r.strike == (k > 0 and k%100 < 25) and r.ransom == 200*k


def input_rules(vm, ref, rng, cases):
    keys = re.findall(r"DC\(KEY_(\w+)\)\s*=\s*(\d+)", ref.script("keys"))
    library = (ROOT / "scripts/keys.luau").read_text()
    assert "KEY_TILDE)" in ref.script("keys") and "= (KEY_OEM_3)" in ref.script("keys")
    keys.append(("TILDE", dict(keys)["OEM_3"]))
    assert len(keys) == 171
    for name, value in keys:
        field = "digit" + name if name.isdecimal() else name
        assert f"    {field} = {value}," in library
    with vm.profile("quick_savings", "easy_cheats"):
        for i in range(cases):
            key = rng.choice([83, 116, rng.randrange(256)])
            device, screen = rng.choice([0, rng.randrange(3)]), rng.choice([0, rng.randrange(8)])
            modifiers = rng.randrange(8)
            e = records["ScreenInput"](screen, device, i % 2, key, modifiers & 1,
                                       modifiers >> 1 & 1, modifiers >> 2, -1)
            result = vm.send("ScreenInput", e)
            active = not (modifiers or device or screen) and i % 2
            assert result.action == ({83: 1, 116: 2}.get(key, 0) if active else 0)
        lines = [line for line in ref.script("easy_cheats").splitlines()
                 if "loweredInput" in line and "easy_cheats.cheat." in line
                 and not re.search(r"cheat\.(?:help|mouse|rem)\)", line)]
        assert len(lines) == 16
        for expected, line in enumerate(lines, start=2):
            for name in re.findall(r"\^([A-Za-z0-9]+)\^", line):
                for battle in (0, 1):
                    e = records["ChatCommand"](battle, (" " + name.upper() + " ").encode())
                    actual = vm.send("ChatCommand", e).action
                    assert actual == (expected if not battle or expected in (10, 12, 13) else 0), name
        def command(text):
            return vm.send("ChatCommand", records["ChatCommand"](input=text))
        assert command(b"tile").notice.startswith(b"(0, 0, 0)")
        assert command(b"rem").notice == b"tile"
        assert command(b"mouse").notice == b"Mouse mode on"
        click = records["ScreenInput"](screen=0, device=1, widget=37, down=1)
        assert vm.send("ScreenInput", click).action == 3
        assert command(b"mouse").notice == b"Mouse mode off"
        assert vm.send("ScreenInput", click).action == 0


def map_hints(vm, ref, rng, cases):
    assert "OBJ_COVER_OF_DARKNESS" in ref.script("wog_no_cartographers")
    assert "(monAggression:y)=0" in ref.script("wog_no_free_joining")
    with vm.profile("wog_no_cartographers", "wog_no_free_joining", "wog_dwelling_hint"):
        for i in range(cases):
            width = rng.choice([36, 72, 108, 144])
            kind = rng.choice([13, rng.randrange(232)])
            x = rng.randint(0, width)
            e = records["MapSite"](kind, 0, x, 0, 0, 2, width, 1)
            assert vm.send("MapSite", e).replacement == int(kind == 13 and x < width)
            mood, owner, visitor = rng.randrange(-4, 11), rng.randrange(-1, 8), rng.randrange(8)
            e = records["JoinOffer"](mood, owner, visitor)
            assert vm.send("JoinOffer", e, free=1).free == (mood <= 0 or visitor == owner)
            allied, occupied = rng.randrange(2), rng.randrange(2)
            e = records["DwellingHint"](b"Portal", owner, allied, b"Blue", occupied)
            result = vm.send("DwellingHint", e)
            assert result.show == (allied and owner >= 0 and not occupied)
            if result.show:
                assert result.notice == b"{Portal}\n\nBlue"


def framework(vm, ref, rng, cases):
    # Drive a library through the same module loader and event ABI as the game.
    code = b'''--!strict
local f = require("./framework")
local wog = require("./wog")
local function run(e, r)
    if e.battle then
        local size, first, count, source, dest = e.mana, e.x, e.y, e.z, e.level
        local values = {}
        f.resize(values, size, 1)
        f.fill(values, 0, 1)
        local inserts = {}
        f.resize(inserts, e.movement, -2)
        f.fill(inserts, -2, -1)
        f.move(values, source, math.abs(count), dest)
        local section = f.section(values, first, count)
        f.splice(values, first, count, inserts)
        f.reverse(values, source, dest)
        local hit, hits = f.matches(values, function(x) return x == first end)
        local names = {"A","a","B","C"}
        f.splice(names, -2, -1, {"A"})
        local at, total = f.matches(names, function(x) return string.lower(x) == "a" end)
        assert(at == 0 and total == 3 and table.concat(names) == "AaAC")
        assert(wog.range(1,2,0,4,6,0)==25 and wog.range(1,2,0,4,6,1)==nil)
        assert(wog.unit(7, function(i) return i >= 174 and i <= 191 end)==-1)
        r.notice = table.concat({table.concat(section,","), table.concat(values,","), hit, hits}, "|")
        return
    end
    local n, width, digits = e.experience, e.level, e.mana
    local seed = f.seedFor({n, width, digits})
    local nextSeed, roll = f.draw(seed, -80, 90)
    local word = f.decode(f.encode(n))
    assert(word == n % 4294967296 and f.mask(f.indices(n)) == word)
    local widths = {7, 8, 2, 15}
    assert(f.pack(f.unpack(word, widths), widths) == word)
    local values = f.unique({3, 5, 1, 3, 5}, function(a,b) return a < b end)
    assert(table.concat(f.slice(values, -2, -1), ",") == "3,5")
    f.shuffle(values, seed)
    table.sort(values)
    assert(table.concat(values, ",") == "1,3,5")
    r.notice = table.concat({f.decorate(n), f.formatQuantity(n, width, digits),
        f.fuzzy(math.abs(n), "range"), seed, nextSeed, roll}, "|")
end
return {onChatCommand=run}
'''
    package = vm.temp / "helpers.pack"
    package.write_bytes(vm.package.read_bytes() + f"mod probe 1 {len(code)}\n".encode() + code)
    standard, vm.package = vm.package, package
    try:
        # The examples in EraUtils.pas include negative, clipped and empty displays.
        # Its two-digit comment says 1G, but the code spends the second digit
        # on the fractional part when space permits.
        examples = [(1234567890, 10, 10, "1234567890"), (-1234567890, 6, 4, "-1.23G"),
                    (123, 2, 4, "0K"), (1234567890, 6, 2, "1.2G"), (1234567890, 1, 2, "9"),
                    (1234567890, 1, 0, ""), (-1000, 5, 4, "-1000"), (123456, 4, 4, "123K")]
        with vm.profile("probe"):
            for i in range(cases + len(examples)):
                if i < len(examples):
                    n, width, digits, expected = examples[i]
                else:
                    n = rng.randint(-2147483647, 2147483647) if i % 2 else rng.randrange(2000)
                    width, digits = 12, 10
                    expected = str(n)
                e = records["ChatCommand"](experience=n, level=width, mana=digits)
                fields = vm.send("ChatCommand", e).notice.decode().split("|")
                assert fields[0] == (str(n) if n == -1000 else f"{n:,}")
                assert fields[1] == expected, (n, fields)
                bounds = [1, 5, 10, 20, 50, 100, 250, 500, 1000]
                if abs(n) < 1000:
                    lo = max(a for a in bounds if a <= max(1, abs(n)))
                    assert fields[2] == f"{lo}-{bounds[bounds.index(lo) + 1]-1}"
                else:
                    scale = 1000000 if abs(n) >= 1000000 else 1000
                    assert fields[2] == str(1 << ((abs(n) // scale).bit_length()-1)) + (
                        "M+" if scale == 1000000 else "K+")
                seed = zlib.crc32(struct.pack("<iii", n, width, digits))
                assert int(fields[3]) == seed
                while True:
                    seed = (seed + 0x9e3779b9) & 0xffffffff
                    v = ((seed ^ (seed >> 15)) * 0x85ebca6b) & 0xffffffff
                    v = ((v ^ (v >> 13)) * 0xc2b2ae35) & 0xffffffff
                    v ^= v >> 16
                    if v < 0xffffffff // 171 * 171:
                        break
                assert (int(fields[4]), int(fields[5])) == (seed, v % 171 - 80)
            for _ in range(cases):
                size, first, count = rng.randrange(35), rng.randint(-40, 40), rng.randint(-40, 40)
                source, dest, length = rng.randrange(40), rng.randrange(40), rng.randrange(15)
                e = records["ChatCommand"](battle=1, mana=size, x=first, y=count, z=source,
                                            level=dest, movement=length)
                values = list(range(size))
                moved = min(abs(count), max(0, size-max(source, dest)))
                values[dest:dest+moved] = values[source:source+moved]
                start = min(first, size) if first >= 0 else max(size+first, 0)
                end = start+count if count >= 0 else max(0, size+count)
                section = values[start:end]
                values[start:end] = range(-2, -2-length, -1)
                values[source:dest+1] = reversed(values[source:dest+1])
                expected = [",".join(map(str, section)), ",".join(map(str, values)),
                            str(values.index(first) if first in values else -1), str(values.count(first))]
                actual = vm.send("ChatCommand", e).notice.decode().split("|")
                assert actual == expected, (size, first, count, source, dest, length, actual, expected)
    finally:
        vm.package = standard


def tobyn(vm, ref, rng, cases):
    source = ref.script("wog_warfare")
    assert "WOG_193_UpdateWarfareLevel" in source and "3000" in source and "5000" in source
    with vm.profile("wog_warfare", "wog_estates_i", "wog_estates_ii", "secondary_skills_scrolling",
                    "wog_witch_huts", "wog_field_hospital", "wog_rampart_dragons", "wog_conflux_growth"):
        for i in range(cases):
            members = (10, 20, 27)
            e = records["Warfare"]()
            e.mastery[:] = [rng.randrange(4) for _ in members]
            r = vm.send("Warfare", e, representative=-1)
            assert r.level == max(e.mastery) and r.representative == (20 if r.level else -1)
            e.change, e.current, e.skill, e.level = 1, rng.choice(members), rng.choice(members), rng.randrange(4)
            r = vm.send("Warfare", e, representative=-1)
            assert r.level == e.level
            if r.level:
                view = records["HeroSkills"](warfare=r.representative)
                for skill in members:
                    view.mastery[skill] = r.level
                others = rng.sample(sorted(set(range(28)) - set(members)), rng.randrange(26))
                for skill in others:
                    view.mastery[skill] = 1
                visible = sorted(others + [10])
                visible[visible.index(10)] = r.representative
                view.requested = rng.randrange(4)
                page = vm.send("HeroSkills", view, pages=1)
                start = view.requested % ((len(visible) + 7) // 8) * 8
                assert list(page.skills) == (visible[start:start+8] + [-1]*8)[:8]
            level, rank = rng.randint(1, 120), rng.randint(1, 3)
            specialist, gear, upgraded = rng.randrange(2), rng.randrange(2), rng.randrange(2)
            result = vm.send("FieldHospital", records["FieldHospital"](
                rank, level, specialist, upgraded, gear), tents=gear)
            assert result.tents == gear + (1 + specialist) * (1 if upgraded else 1 + level // 4)
            assert result.spells == rank * specialist and result.cure == rank
            exp, choice = rng.randrange(10000000), rng.randrange(16)
            income = vm.send("Estates", records["Estates"](level, exp, rank, specialist, choice))
            assert income.extra == 5 * level * rank + 350 * (choice == 14) + min(
                5000 if specialist else 2000, exp // 1000 >> (3-rank))
            human, full, rank = rng.randrange(2), rng.randrange(2), rng.randrange(4)
            gold = rng.choice([0, 499, 500, 2999, 3000, 9000])
            r = vm.send("WitchHut", records["WitchHut"](human, full, 20, b"Warfare", rank, gold))
            if full and rank == 0:
                assert not r.action
            elif not human:
                assert (r.action, r.cost) == ((3, 500) if rank <= 1 and gold >= 500 else (0, 0))
            elif rank >= 2:
                assert r.action == 4
            elif rank == 0:
                assert r.action == 2 and not r.cost
            else:
                assert (r.action, r.cost) == ((3, 3000) if gold >= 3000 else (1, 0))
        for day in range(1, 8):
            for mithril in (0, 1):
                e = records["EstatePayout"](10, 3, 0, day, 2, mithril, 8, 8)
                r = vm.send("EstatePayout", e)
                wanted = [0]*8
                if day == 1:
                    wanted[0] = wanted[2] = 1
                elif day < 6:
                    wanted[1 if day == 2 else day] = 1
                elif day == 7 and mithril:
                    wanted[7] = 1
                else:
                    wanted[6] = 350
                assert r.selectable and list(r.bonuses) == wanted


def training_and_magic(vm, ref, rng, cases):
    gold = [int(x) for x in re.findall(r":R\(RES_GOLD\)/(\d+);", ref.script("wog_dragonmaster"))]
    assert len(gold) == 4
    with vm.profile("wog_dragonmaster", "wog_berserker_flies", "wog_elemental_protection",
                    "wog_masters_of_life"):
        for i in range(cases):
            e = records["MorningArmy"](i%7+1, 1 + i%14, i%9, rng.randrange(2), i%9*14, i%9*14+1)
            e.units[:] = [rng.choice([e.basic, 139, -1, rng.randrange(145)]) for _ in range(7)]
            r = records["MorningArmyResult"]()
            r.units[:] = e.units[:]
            vm.send("MorningArmy", e, r)
            active = e.day > 1 and e.town != 4 and not (e.town == 8 and e.neutralTown)
            assert list(r.units) == [e.upgrade if active and u in (139,e.basic) else u for u in e.units]
            rank, school, spell = rng.randrange(-1,4), rng.randrange(4), rng.randrange(70)
            duration = rng.randint(1, 255)
            ward = records["ElementalWard"](spell, 1 << school, rng.randrange(2), rng.randrange(2))
            ward.protection[:] = [rank if j == school else rng.randrange(4) for j in range(4)]
            r = vm.send("ElementalWard", ward, rounds=duration)
            ratio = [80, 67, 50, 50][rank]
            affected = 14 < spell < 66 and ward.harmful and ward.enchantment and rank >= 0
            assert r.rounds == (max(1, (duration+1)*ratio//100) if affected else duration)
            initial = rng.randint(0, 50000)
            row = sum(initial > boundary for boundary in (20000, 30000, 40000))
            bank = records["CreatureBank"](25, 0, i % 2)
            result = records["CreatureBankResult"]()
            result.loot[6] = initial
            vm.send("CreatureBank", bank, result)
            changed = bank.expanded or row in (0,3)
            assert result.noMorale and result.loot[6] == (gold[row] if changed else initial)
            if changed:
                assert sum(result.counts) == [18, 12, 20, 10][row] and list(result.units[4:]) == [-1]*3
        for unit in range(145):
            fly = vm.send("Creature", records["Creature"](unit, 1))
            assert fly.freeAttack == fly.returnAfterAttack == (unit == 105)
            hit = vm.send("AfterMelee", records["AfterMelee"](unit, 0, 1, 1, 0))
            assert hit.berserk == (20 if unit == 105 else 0)


def landmarks(vm, ref, rng, cases):
    assert "FU671:P88/-1/0/y20/y30" in ref.script("wogify")
    assert "RES_GOLD)/100" in ref.script("wog_alms_house")
    with vm.profile("wogify", "wog_alms_house", "wog_mirror", "wog_magic_mushrooms", "wog_arcane_tower"):
        active = {9, 14, 18, 23, 24, 29, 66}
        for site in range(1, 100):
            registered = vm.send("Landmark", records["Landmark"](site))
            assert bool(registered.name) == (site in active)
        for i in range(cases):
            kind = rng.choice([88, 100, 113, 112, 107, 1])
            terrain, roll = rng.randrange(9), rng.randrange(100)
            e = records["Placement"](kind, 0, terrain, roll, rng.randrange(65536))
            e.available[24] = e.available[66] = 1
            r = vm.send("Placement", e)
            percentage = {88:60, 100:20, 113:15, 112:10, 107:60, 1:0}[kind]
            expected = 0
            if roll < percentage:
                if kind == 107 and terrain < 8:
                    expected = 66
                elif terrain == 3:
                    expected = 24
            assert r.landmark == expected
            visit = records["Visit"](site=24, week=2, movement=rng.randrange(2),
                                     experience=rng.randrange(400))
            visit.personal[0] = rng.randrange(2)
            visit.funds[:7] = [rng.randrange(2) for _ in range(7)]
            visit.power[:] = [rng.randint(int(j > 1), 4) for j in range(4)]
            r = vm.send("Visit", visit, skill=-1, movement=visit.movement)
            helped = visit.movement and not visit.personal[0]
            assert list(r.funds[:7]) == [
                (100 if j == 6 else 1) if helped and not n else 0
                for j, n in enumerate(visit.funds[:7])]
            assert list(r.power) == [int(helped and n == int(j >= 2)) for j,n in enumerate(visit.power)]
            assert r.experience == (1000 if helped and visit.experience < 200 else 0)
            visit.site = 66
            visit.human = rng.randrange(2)
            visit.roll[0] = rng.randrange(65536)
            assert vm.send("Visit", visit, skill=-1).action == (
                3 if visit.human or visit.roll[0] % 4 == 0 else 0)
            school = {14:15, 18:16, 23:17, 29:14}
            visit.site = rng.choice(list(school))
            visit.freeSlots = 1
            visit.mastery[school[visit.site]] = rng.randrange(4)
            r = vm.send("Visit", visit, skill=-1)
            assert r.temporary == (visit.mastery[school[visit.site]] < 3)
            if r.temporary:
                assert r.rank == 3 and r.skill == school[visit.site]
            visit.site, visit.human = 9, 1
            visit.choice, visit.phase = rng.randrange(3), 2 + rng.randrange(4)
            visit.base[:] = [rng.randint(1, 45) for _ in range(4)]
            r = vm.send("Visit", visit, skill=-1)
            gain = visit.phase-2
            loss = visit.choice + (visit.choice >= gain)
            max_trade = min(30, visit.base[loss] - int(loss >= 2))
            if max_trade > 0:
                assert r.action == 2 and r.maximum == max_trade
                visit.phase, visit.value = r.phase, rng.randint(1, r.maximum)
                trade = vm.send("Visit", visit, skill=-1)
                assert trade.power[gain] == visit.value and trade.power[loss] == -visit.value
                assert sum(trade.power) == 0 and trade.state[0] == 2


def new_visit(site, **kw):
    event = records["Visit"](site=site, human=1, day=1, week=1, choice=-1, **kw)
    for row in event.troops:
        row.unit = -1
    for row in event.items:
        row.id = row.scroll = -1
    return event


def decision(vm, e):
    result = records["VisitResult"](movement=e.movement, mana=e.mana, spell=-1, remove=-1,
                                    skill=-1, artifact=-1, target=-1, scroll=-1, enemy=-1)
    result.journal = e.journal
    result.units[:] = [row.unit for row in e.troops]
    result.counts[:] = [row.count for row in e.troops]
    result.personal[:] = e.personal[:]
    result.state[:] = e.state[:]
    return vm.send("Visit", e, result)


def commerce(vm, ref, rng, cases):
    prices = {int(i):int(p) for i, p in re.findall(r"VRv1&x1=(\d+):S(\d+);",
                                                   ref.script("wog_school_of_wizardry"))}
    assert sorted(prices) == list(range(70))
    deals = re.findall(r"FU640:P(\d+)/(-?\d+)/(\d+);", ref.script("wog_junk_merchant"))
    assert len(deals) == 32
    assert "VRy4&y3=y2/y8=0:S0" in ref.script("wog_mysterious_dwelling")
    with vm.profile("wog_mysterious_dwelling", "wog_junk_merchant", "wog_market_of_time",
                    "wog_battle_academy", "wog_school_of_wizardry", "wog_transformation_altar"):
        for mana in (0, 1, 7, 99, 100, 101):
            e = new_visit(20, mana=mana)
            e.troops[0].unit, e.troops[0].count = 0, 10
            offer = decision(vm, e)
            budget = min(mana, 100)
            assert offer.action == 1 and offer.phase == 1
            assert offer.choices[0].value == f"{budget} mana".encode()
            assert offer.choices[1].value == offer.choices[5].value == f"{budget * 3 // 4} mana".encode()
            e.state[0] = e.week
            assert not decision(vm, e).action
        for spell, price in prices.items():
            e = new_visit(62, spellbook=1)
            e.funds[6] = price
            e.mastery[7] = 3
            e.allowed[spell] = 1
            e.items[3].id, e.items[3].scroll = 1, spell
            e.phase, e.choice = 1, 4
            offer = decision(vm, e)
            assert offer.action == 1 and str(price).encode() in offer.choices[0].value
            e.phase, e.choice = offer.phase, 0
            result = decision(vm, e)
            assert result.remove == 3 and result.spell == spell and result.funds[6] == -price
            e.funds[6] -= 1
            short = decision(vm,e)
            assert short.remove == -1 and short.spell == -1 and not short.personal[0]
        for id, kind, value in deals:
            id, kind, value = int(id), int(kind), int(value)
            e = new_visit(8, spellbook=1)
            e.allowed[:] = [1]*70
            e.items[5].id = id
            offer = decision(vm,e)
            assert offer.action == 1 and offer.prompt
            e.phase, e.choice = offer.phase, 1
            assert decision(vm,e).remove == -1
            e.choice = 0
            result = decision(vm,e)
            assert result.remove == 5 and result.action == 4
            if 0 <= kind < 7:
                assert result.funds[kind] == value
            elif kind == 8:
                assert result.artifact == value
            elif kind == 9:
                assert result.spell == value
            elif kind == 21:
                assert result.units[0] == value and result.counts[0] in (2, 15, 50)
            elif kind == 33:
                assert result.power[2] == value
            elif kind == 17:
                assert result.experience == value
            else:
                assert result.mana == 60 or result.reveal == 30
        for i in range(cases):
            e = new_visit(32 if i%2 else 62, daily=rng.randrange(65536))
            e.phase, e.choice = 1, rng.randrange(2)
            stat = e.choice + 2*(e.site == 62)
            e.base[stat] = e.power[stat] = rng.randrange(1,99)
            price = 500*(e.base[stat]-(stat > 1))
            e.funds[6] = max(0, price+rng.randint(-1,1))
            r = decision(vm,e)
            buy = e.funds[6] >= price
            assert r.funds[6] == -price*buy and r.power[stat] == buy and r.personal[0] == buy
            e.personal[0] = e.day
            assert not sum(decision(vm,e).power)
            e = new_visit(51, movement=rng.randrange(490,510))
            e.mastery[:]=[rng.randrange(4) for _ in range(28)]
            e.funds[6] = rng.randrange(1995,2005)
            e.phase = 100+next((i for i in range(28) if e.mastery[i]),0)
            r = decision(vm,e)
            bought = e.movement >= 500 and e.funds[6] >= 2000
            assert r.funds[6] == -2000*bought and r.movement == e.movement-500*bought
            assert r.skill == (e.phase-100 if bought else -1)
            e = new_visit(3, phase=1, level=rng.randrange(1,51))
            e.day, e.funds[6] = rng.randrange(1,100), 2000000
            e.roster[:] = range(14)
            e.costs[:14] = [rng.randrange(1,3000) for _ in range(14)]
            e.roll[:] = [rng.randrange(65536) for _ in range(16)]
            cap = e.level//3
            variant = cap%3
            if cap < e.day//7//2:
                cap, variant = e.day//7//2, (e.day//7)%2
            cap = min(cap, 6)
            total = cost = 0
            for j in range(7):
                tier = e.roll[2*j]%(cap+1)
                upgraded = e.roll[2*j+1]%2 if tier != cap or variant else 0
                count = (tier-7)*-2-upgraded+3
                total += count
                cost += count*e.costs[tier+7*upgraded]
            r = decision(vm,e)
            assert r.personal[0] and sum(r.counts) == total and r.funds[6] == -cost
            e.funds[6] = cost-1
            r = decision(vm,e)
            assert not r.personal[0] and not sum(r.counts) and not sum(r.funds)


def preparation(vm, ref):
    source = ref.script("wog_forgotten_shrine")
    blessings = [int(x) for x in re.findall(r"VRw18&y1=\d+:S(\d+);",source)]
    assert len(blessings) == 20
    assert "FU(WOG_17_PlayerLosesSP)&902/904/v1>50" in ref.script("wog_potion_fountains")
    with vm.profile("wog_forgotten_shrine", "wog_potion_fountains"):
        for site, charges in itertools.product((2, 30, 48), range(4)):
            e = new_visit(site)
            e.personal[0] = charges
            r = decision(vm, e)
            assert r.personal[0] == 3 and r.prompt
        for i, spell in enumerate(blessings):
            e = new_visit(22, movement=201, phase=1)
            e.roll[0] = i
            r = decision(vm,e)
            assert not r.movement and r.personal[0] == spell
            e.movement = 200
            assert not decision(vm,e).personal[0]
            for creature in range(197):
                request = records["Prayer"](creature,spell)
                r = vm.send("Prayer",request)
                if creature in (27,):
                    assert bool(r.duration) == (spell == 36)
                elif creature in (83,121,155,160,161,162,163):
                    assert not r.duration
                elif 56 <= creature <= 69 or creature in (141,154):
                    assert bool(r.duration) == (spell not in (41,44,49,56))
                request.vulnerability = 1
                r = vm.send("Prayer",request)
                assert r.duration == 50 and r.mastery == 3
        for site, human, defender, other, mixed in itertools.product((30,48,2), range(2), range(2),
                                                                     range(2),range(2)):
            for roll in (0,50,51,100):
                e = records["Potion"](site,3,human,defender,other,mixed,2,roll)
                r = vm.send("Potion",e)
                expect = not (human and defender and other)
                if not human and (site == 48 or site == 2 and defender):
                    expect = False
                assert r.drink == expect
                assert r.sealMana == (expect and site == 48)
                assert r.losePower == (expect and site == 48 and mixed and roll > 50)
                assert r.attack == ({30:2,48:10,2:0}[site]*expect)
                assert r.defense == (2 if site == 30 and expect else 0)


def shooting(vm,ref,rng,cases):
    script = ref.script("wog_piercing_shot")
    offsets = {int(code):{} for code in (5,6,9,10,132,136)}
    for code,flag,amount in re.findall(r"VRv2606&v2609=(\d+)/(\d+):Sv2602 ([+-]\d+);",script):
        offsets[int(code)][int(flag)-365] = int(amount)
    assert sum(map(len,offsets.values())) == 12
    assert "VR(level:y):S(counter:x) :10 F0/13" in ref.script("wog_karmic_battles")
    with vm.profile("wog_piercing_shot", "wog_battlefields", "wog_karmic_battles"):
        for i in range(cases):
            sx,tx = rng.sample(range(1,16),2)
            if i%7 == 0:
                tx = sx
            sy,ty = rng.sample(range(11),2)
            if i%5 == 0 and tx != sx:
                ty = sy
            source, target = sy*17+sx,ty*17+tx
            code = 1 if sx < tx else 2 if sx > tx else 128
            if abs(sy-ty) > 1:
                code += 4 if sy > ty else 8
            offset = offsets[code][ty%2] if code in offsets else {1:1,2:-1}.get(code,0)
            hit = target + offset
            expected = hit if offset and 0 < hit < 186 and 1 <= hit%17 <= 15 else -1
            r = vm.send("Bolt",records["Bolt"](source,target),hex=-1)
            assert r.hex == expected, (sx,sy,tx,ty,expected,r.hex)
            e = records["Piercing"](rng.randrange(40),rng.randrange(45),rng.randrange(1,500),
                                    rng.randrange(4),*[rng.randrange(2) for _ in range(3)],
                                    *[rng.randint(-1,3) for _ in range(3)],rng.randrange(2))
            base = int(e.count * [5,5,5.5,5.5,4][e.bless])
            if e.curse != -1:
                base = int(e.count * (2 if e.curse < 2 else 1.5))
            bonus = min(3*base,max(0,base//20+e.attack-e.defense))
            pct = 5*e.bow+10*e.string+15*e.arrows+[0,10,25,50][e.archery]
            total = base + bonus + int(base*pct/100)
            total = total*max(0, min(100,100-int((e.defense-e.attack)*2.5)))//100
            if e.shield != -1:
                total //= 2 if e.shield < 2 else 3
            assert vm.send("Piercing",e).damage == (0 if e.primaryShield else total)
            e = records["Karma"](rng.randrange(1,180),i%10,i%4!=3,1,rng.randrange(2**31))
            e.roster[:]=range(112)
            e.random[:] = [rng.randrange(65536) for _ in range(3)]
            result = vm.send("Karma",e)
            count = e.counter+(e.roll != 0)
            assert result.counter == count
            if not e.human:
                assert result.bonus == (count//10+1)**2*100
                continue
            groups = [s for s in result.stacks if s.count]
            assert len(groups) == (0,6,6,6,3,3,1,1,2,2)[e.roll]
            for j,group in enumerate(groups):
                if e.roll < 8:
                    level = min(count//10,13)
                    assert group.unit%14 == level//2+7*(level != 6)
                    assert group.count == count*{6:1,3:2,1:4}[len(groups)]
                else:
                    assert group.unit == groups[0].unit and group.count == count
        for terrain in range(10):
            for magic, stem in enumerate(["Gr","Magi","Curs","Holy","Evil","Clov","Luci","Fier","Gr","Clou"]):
                e = records["Battlefield"](54,0,terrain,magic,0,0,0)
                expected = stem+str(terrain) if stem == "Gr" else stem
                assert vm.send("Battlefield",e).stem == (expected.encode() if terrain < 9 else b"")
        for size in range(1,102):
            assert vm.send("Backdrop",records["Backdrop"](size,255,0)).index == 255%size


def mapped_spells(vm, ref, rng, cases):
    assert "*(multiplier)" in ref.script("wog_summon_elementals")
    assert "WOG_GetRandomSeedByCoord" in ref.script("wog_spellbook")
    with vm.profile("wog_summon_elementals","wog_obelisk_runes","wog_spellbook"):
        for i in range(cases):
            e = records["AdventureSummon"](66+i%4,rng.randrange(-1,10),rng.randrange(1,100),
                                           rng.randrange(1000),i%7 == 0,1)
            e.skills[:] = [rng.randrange(4) for _ in range(4)]
            e.learned[:] = [rng.randrange(2) for _ in range(4)]
            e.fits[:] = [rng.randrange(2) for _ in range(4)]
            e.costs[:] = [rng.randint(1,60) for _ in range(16)]
            level = [3 if e.terrain in (9,field) else e.skills[j] for j,field in enumerate([7,8,6,9])]
            prices = [10*e.costs[j*4+level[j]] for j in range(4)]
            valid = [j for j in (1,0,2,3) if not e.used and e.terrain != 2 and
                     e.learned[j] and e.fits[j] and prices[j] <= e.mana]
            for manual in (1,0):
                if not manual:
                    e.spell, e.human = -1, 0
                result = vm.send("AdventureSummon",e,unit=-1)
                j = i%4 if manual else max((k for k in valid if level[k]==3),
                                          key=lambda k:e.skills[k], default=-1)
                if manual:
                    assert result.cost == prices[j]
                assert result.unit == ([114,113,115,112][j] if j in valid else -1)
                if j in valid:
                    assert result.cost == prices[j] and result.count == max(2,level[j]+1)*e.power
            rune = records["Rune"](rng.randrange(65536),0,i%2)
            rune.allowed[:] = [rng.randrange(2) for _ in range(10)]
            result = vm.send("Rune",rune)
            choices = [j for j in range(1,10) if rune.allowed[j]]
            if not choices:
                assert not result.spell and not result.cast
            else:
                assert result.spell == choices[rune.roll%len(choices)]
                assert result.cast == (bool(rune.human) or result.spell in (6,7))
                assert result.mana == 10*(not result.cast)
            book = records["SpellLoot"](rng.randint(11,55),rng.randrange(257),rng.randrange(257),
                                        i%2,1,rng.randrange(4),rng.randrange(4))
            book.random[:] = [rng.randrange(65536) for _ in range(11)]
            book.levels[:] = [1+j%5 for j in range(70)]
            book.allowed[:] = [j%3 != 0 for j in range(70)]
            x,y = [a if 1 <= a <= 255 else 255 for a in [book.x,book.y]]
            seed = (book.seed * 255*x*255*y+(book.z or book.seed)) & 0xffffffff
            while True:
                seed = (seed+0x9e3779b9) & 0xffffffff
                v = ((seed^(seed>>15))*0x85ebca6b) & 0xffffffff
                v = ((v^(v>>13))*0xc2b2ae35) & 0xffffffff
                v ^= v>>16
                if v < 4294967290:
                    break
            rank = v%10 + book.luck + 2*book.wisdom-6
            loot = vm.send("SpellLoot",book)
            found = [i for i,n in enumerate(loot.learn) if n]
            assert 57 not in found
            assert all(book.allowed[j] or book.levels[j]==2 for j in found)
            assert [sum(book.levels[j]==l for j in found) for l in range(1,6)] == [
                3,3,2*(rank>=4),2*(rank>=7),int(rank>=9)]


def calendar(vm, ref, rng, cases):
    assert "VR(nextType):S(currentType) +1" in ref.script("wog_week_of_monsters")
    assert "Sy3 *y2 :20 -1 -y2" in ref.script("wog_mysticism")
    with vm.profile("wog_week_of_monsters", "wog_mysticism"):
        for i in range(cases):
            e = records["Forecast"](i%5,rng.randrange(145),i%9==0,rng.randrange(65536),
                                    rng.choice([-1,11,45]))
            e.eligible[3] = e.eligible[5] = 1
            e.fallback[42] = 1
            r = vm.send("Forecast",e)
            expected = 4 if e.grail else [1,2,3,1,1][i%5]
            assert r.kind == expected
            if expected == 2:
                assert r.subtype == e.roll%7
            elif expected == 3:
                assert r.subtype == (42 if e.playerUnit==-1 else e.playerUnit)
            elif expected == 1:
                assert r.subtype in (3,5) and (e.current != 3 or r.subtype != e.subtype)
            else:
                assert r.subtype == 42
            w = records["WeekEffect"](r.kind,r.subtype,rng.choice([36,72,108,144,252]),
                                      rng.randint(1,500),danger=i%11==0,banner=1)
            w.stats[:] = [rng.randrange(100) for _ in range(7)]
            effect = vm.send("WeekEffect",w)
            assert effect.forecast and effect.report
            scale = min(12,max(1,2*((w.width-1)//36)))
            if expected == 2:
                assert not any(effect.extra) and effect.mines and not effect.refugees
                assert effect.placements == 4*scale
            else:
                assert list(effect.extra) == [max(int(v>0),v//(2 if j==6 else 3))
                                               for j,v in enumerate(w.stats)]
                assert effect.refugees == (not w.danger)
                assert effect.placements == (0 if w.danger else 2*scale)
            m = records["Mysticism"](rng.randrange(4),rng.randint(1,60),rng.randrange(500),
                                     rng.randint(1,500),rng.randrange(2),rng.randrange(2))
            value = m.mana
            if m.rank and m.mana < m.limit:
                extra = m.limit*m.rank//20-1-m.rank+m.specialist*(m.limit*m.level//200)
                value = max(1,min(m.limit,value+extra*(2-m.human)))
            assert vm.send("Mysticism",m,mana=m.mana).mana == value
            d = records["Divination"](1,m.rank,mana=rng.randrange(12),dist2=rng.randrange(100),
                                      radius=rng.randrange(4,10))
            allow = d.rank == 3 and d.mana >= 5 and (d.radius+1)**2 > d.dist2
            result = vm.send("Divination",d)
            assert result.allow == allow and result.mana == 5*allow


def diplomacy(vm, ref, rng, cases):
    assert "VR(random:y):R0/0/3" in ref.script("wog_random_hero")
    assert "WOG_69_ChoosePlayersToCurrentTeam" in ref.script("wog_custom_alliances")
    assert "(ARMY_SLOT_FIRST)/y(guardTypePtr)" in ref.script("wog_transfer_owner")
    with vm.profile("wog_random_hero", "wog_custom_alliances", "wog_transfer_owner"):
        for i in range(cases):
            e = records["NeutralLeader"](i%5>0, i%3>0, i%7>0, rng.randrange(100))
            assert vm.send("NeutralLeader",e).lead == (e.human and e.wandering and e.vacant and e.roll//25 == 0)
            k = rng.choice([17,20,33,42,53,55,98,109,112,219,66,21])
            t = records["Transfer"](k,rng.randrange(70,91),i%8,i%8 if i%4 else 0,i%3>0)
            t.visitor = int(k==98)
            for p in range(8):
                t.active[p], t.full[p] = int(p%3!=0), rng.randrange(2)
            v = vm.send("Transfer",t)
            ok = t.owner==t.player and k not in (66,21) and (k not in (55,109,112) or t.capture) and not (
                k==17 and 80<=t.subtype<=88)
            assert v.allow == v.neutral == ok
            assert list(v.recipient) == [bool(ok and t.active[p] and p!=t.player and not (
                t.visitor and t.full[p])) for p in range(8)]
            a = records["Alliances"]()
            players = rng.sample(range(8),rng.randrange(2,9))
            a.teams[:] = [-1]*8
            for p in players:
                a.active[p] = 1
            r = vm.send("Alliances",a)
            assert (r.action,r.total)==(1,len(players))
            a.count = rng.randrange(2,len(players)+1)
            used = set()
            for index,p in enumerate(players):
                a.player = p
                r = vm.send("Alliances",a)
                options = [j for j in range(8) if r.possible[j]]
                missing = set(range(a.count))-used
                assert r.action==2 and set(options)==(missing if len(players)-index==len(missing) else set(range(a.count)))
                a.teams[p] = rng.choice(options)
                used.add(a.teams[p])
            a.player = -1
            r = vm.send("Alliances",a)
            assert r.action==3 and used==set(range(a.count))
            assert all(r.teams[p]==a.teams[p] for p in players)
            assert len(set(r.teams))==a.count+8-len(players)


def chests(vm,ref,rng,cases):
    script = ref.script("wog_chest")
    assert "VRv610:Sx1 *750" in script and "VRv604&v605>92:S5" in script
    assert "WOG_31_GetRandomBasicOrAdvancedSecSkills" in ref.script("wog_chest_ii")
    with vm.profile("wogify","wog_chest","wog_chest_ii"):
        for i in range(16):
            c = vm.send("ChestCurse",records["ChestCurse"](i))
            assert list(c.spells)==[x if i&1<<j else 0 for j,x in enumerate((73,71,45,54))]
        for i in range(cases):
            e = records["Chest"](1,i%4,i//4%4,i%3!=0,rng.randrange(1,69),i%7==0)
            v = [rng.randrange(65536) for _ in range(10)]
            e.roll[:] = v
            e.items[:] = [12,16]
            e.mastery[9],e.mastery[24] = rng.randrange(4),rng.randrange(4)
            budget = (6 if v[1]%100<2 else 5 if v[1]%100>92 else 2+v[0]%3)*(1+e.wealthy)
            candidates = {}
            for j in range(7):
                t=e.troops[j]
                t.unit,t.count,t.price = 2*j,rng.randrange(1,45),rng.randrange(100,300)
                e.upgrades[j],e.prices[j] = t.unit+1,rng.randrange(100,700)
                cost = (e.prices[j]-t.price)*t.count
                if 0 < cost <= 750*budget:
                    candidates[j]=cost
            r = vm.send("Chest",e)
            a,b = r.rewards
            if i%16 == 0:
                assert a.kind==5 and r.curses==(0 if max(e.mastery)==3 else 1<<(v[5]%4))
            elif i%16 in (2,5,7,9,12,15) or not candidates:
                assert (a.kind,b.kind,a.amount,b.amount)==(3,4,2*budget,1+(budget>=5))
                assert a.id in [1,3,4,5] and r.defaultChoice==(e.level>=5)
            else:
                slot=max(candidates,key=candidates.get)
                assert (a.kind,a.amount,b.kind,b.id,b.amount)==(1,500*budget,2,slot,e.upgrades[slot])
                assert r.defaultChoice==(candidates[slot]>=1000)
            e.subtype = 5
            e.mine = rng.choice([-1,11,30])
            e.spells[:] = [3,6,9,12,15]
            pool = [s for s in range(28) if e.mastery[s] in (1,2)]
            r = vm.send("Chest",e)
            a,b = r.rewards
            if v[0]%5==0 and e.mine>=0:
                assert (a.kind,a.id)==(7,e.mine)
            elif v[0]%5<3 and len(pool)>=2:
                assert a.kind==b.kind==6 and {a.id,b.id}==set(pool)
            else:
                tier = min(5,1+e.level//10+sum(v[1]%10+1+e.level%5>=j for j in (10,14)))
                assert a.kind==8 and a.id==3*tier
                assert (b.kind,b.amount)==((9,30*tier) if e.human else (10,1500))
                assert r.gold==(300+v[2]%7*100)*(1+e.wealthy)


def party(vm,ref,rng,cases):
    script = ref.script("wog_creature_relationships")
    assert "VRv1357:S10-y9" in script and "VRy1:S14" in script
    deck = ref.script("wog_cards_of_prophecy")
    permutations = [tuple(["atk","def","pwr","knl"].index(key.strip("()")) for key in text.split("/"))
                    for text in re.findall(r"variant\)=\d+:F([a-z()/]+);",deck)]
    assert len(permutations) == 23
    assert "E600000/31/1 F13/13/13/13" in ref.script("wog_hourglass")
    with vm.profile("wog_creature_relationships","wog_cards_of_prophecy","wog_hourglass"):
        for i in range(cases):
            e = records["CompanyRelations"](rng.randrange(-3,4),rng.randrange(4),rng.randrange(4))
            e.rolls[:] = [rng.randrange(1,101) for _ in range(16)]
            for j in range(7):
                e.troops[j].unit = -1
            for j,(unit,hp) in enumerate(((12,200),(54,160),(2,10),(18,15))):
                t = e.troops[j]
                t.unit,t.hp,t.count = unit,hp,rng.randrange(1,100)
            r=vm.send("CompanyRelations",e)
            attack = e.rolls[0] <= (14-2*e.diplomacy)*(1-min(0,e.morale))
            for j in range(2):
                attacker, target = e.troops[1-j], e.troops[j]
                damage = attacker.count*attacker.hp*(10-e.luck)//100 if attack else 0
                n = max(0,target.count-(damage+target.hp-1)//target.hp)
                assert (r.counts[j],r.units[j]) == (n,target.unit if n else -1)
                other,base = e.troops[3-j],e.troops[2+j]
                threshold = max(1,min(25,other.count*other.hp*5//(base.count*base.hp)))
                assert r.units[2+j]==base.unit+int(e.rolls[10+j]<=threshold)
            p=records["Prophecy"](i%5)
            p.power[:] = [rng.randrange(t,40) for t in (0,0,1,1)]
            p.pick,p.shuffle=i%30,rng.randrange(65536)
            r=vm.send("Prophecy",p)
            card = p.pick%(26 if i%5<2 else 30)
            expected = list(p.power)
            if card < 24:
                expected[card%4] += (card//4 or -1)
            elif card == 24:
                expected = [(sum(p.power)+3)//4]*4
            elif card == 25:
                allowed = [[p.power[t] for t in order] for order in permutations if p.power[order[2]] and p.power[order[3]]]
                expected = allowed[p.shuffle%len(allowed)]
            else:
                index = card-26
                low = int(index>=2)
                total = (p.power[index]+2-low)//3
                expected = [low if index == n else x+total for n,x in enumerate(p.power)]
            assert list(r.power)==[max(int(n>=2),min(99,x)) for n,x in enumerate(expected)]
        for j in range(8):
            e=records["Hourglass"]()
            e.human,e.equipped,e.summoned=1,1,j
            e.spare[:] = [int(bool(j&1<<n)) for n in range(3)]
            result=records["HourglassResult"](-1)
            result.level=1
            r=vm.send("Hourglass",e,result)
            assert r.leader==([155,149,152][j.bit_length()-1] if j else -1)
            if j:
                assert sum(r.mastery)==30 and sum(r.spells)==7 and r.mana==20*(13+j)


def split_draw(seed, size):
    if size==1:
        return 0
    while True:
        seed = (seed+0x9e3779b9) & 0xffffffff
        v = ((seed^(seed>>15))*0x85ebca6b) & 0xffffffff
        v = ((v^(v>>13))*0xc2b2ae35) & 0xffffffff
        v ^= v>>16
        if v < 0xffffffff//size*size:
            return v%size


def actions(vm,ref,rng,cases):
    assert "VRy8&y12=y2:Svy13" in ref.script("wog_metamorphs")
    assert "WOG_33_GetTargetStackId" in ref.script("wog_living_scrolls")
    with vm.profile("wog_metamorphs","wog_living_scrolls"):
        for i in range(cases):
            n, hp = rng.randrange(1,4001), rng.randrange(10,300)
            e=records["Metamorph"](0,165,165,n,n,n,-1,rng.randrange(65536))
            e.hp[165], e.level[165] = hp,7
            for j in (0,11,45,91,122,137,146,153,161,182,193):
                e.hp[j],e.level[j] = rng.randrange(1,190),rng.randrange(1,8)
            eligible = [j for j in [0,11,45,91,137,153,193] if e.level[j]<=5 and e.hp[j]<=hp*n]
            r=vm.send("Metamorph",e,records["MetamorphResult"](-1))
            if not eligible:
                assert r.unit==-1
            else:
                assert r.unit==eligible[e.pick%len(eligible)] and r.count==n*hp//e.hp[r.unit]
                e.unit = r.unit
                e.phase = 2
                e.current = r.count
                e.count = r.count if i%2 else rng.randrange(1,r.count+1)
                r=vm.send("Metamorph",e)
                expected=n if e.count==e.current else max(1,e.hp[e.unit]*e.count//hp)
                assert r.unit==165 and r.count==expected
            s = records["LivingScrolls"](0,rng.randrange(11,56),rng.randrange(300),rng.randrange(300),
                i%2,rng.randrange(60),1+i%5,0,rng.randrange(1,43),rng.randrange(42),i%156,rng.randrange(1,101))
            x,y = [a if 1 <= a <= 255 else 255 for a in (s.x,s.y)]
            seed=s.seed*255*x*255*y+(s.z or s.seed)
            r=vm.send("LivingScrolls",s)
            assert r.chance==(20*s.scrolls if split_draw(seed+s.round,100)<20*s.scrolls else 0)
            s.phase = 1
            s.chance = r.chance
            r=vm.send("LivingScrolls",s)
            if s.roll<=s.chance:
                assert r.cast and not r.chance and r.index==split_draw(seed+102*s.actor+6*s.hero+2*s.round,s.scrolls)
                s.chance=r.chance
                assert not vm.send("LivingScrolls",s).cast
            else:
                assert not r.cast and r.chance==(s.chance+100//s.stacks if s.chance else 0)
            s.phase=2
            s.chance=20*(i%5+1)
            s.targets=1+i%187
            target=vm.send("LivingScrolls",s,target=-1)
            offset=72*s.hero+26*s.round+2*(s.chance+1)
            assert target.target==split_draw(seed+offset,s.targets)
        for i in range(70):
            r=vm.send("Scroll",records["Scroll"](i,512,-1))
            assert bool(r.target)==(10<=i<65 and i not in (38,39,40))
            assert not vm.send("Scroll",records["Scroll"](i,131072,-1)).target


def commanders(vm, ref, rng, cases):
    modules = ("wog_commanders", "wog_commander_witch_huts", "wog_commander_sanctuary",
               "wog_commander_class", "wog_enhanced_commanders")
    code = []
    for row in re.findall(r"!!VRv6[012]0:C([\d/]+);", ref.script(modules[1]))[:3]:
        code.extend(map(int, row.split("/")))
    assert len(code) == 28
    def blank():
        c = records["Commander"](status=1)
        c.equipment[:] = [-1]*6
        return c
    def visit(c, kind, **kw):
        e = records["CommanderVisit"](kind=kind, npc=c, limit=4, **kw)
        return vm.send("CommanderVisit", e, npc=c)

    # FU671 receives fixed Power Stone rates without CalcReplaceChance.
    stones = ref.script("wogify").split("!!UN:P196/?y3;", 1)[1].split("!!UN:P60/?y3;", 1)[0]
    stone_rates = [(int(obj), int(sub), int(chance)) for obj, sub, chance in re.findall(
        r"(?m)^\s*!!FU671:P(79|93)/(-?\d+)/0/y20/(\d+);", stones)]
    assert len(stone_rates) == 5
    for rate in (0, 25, 1000):
        with vm.profile(*modules, f"wogify {rate}"):
            rules = vm.send("CommanderRules", limit=4)
            assert rules.enhanced
            for obj, sub, chance in stone_rates:
                e = records["Placement"](object=obj, subtype=max(0, sub), stones=1)
                for e.roll in (chance-1, chance):
                    assert vm.send("Placement", e).chest == (7 if e.roll < chance else 0)

    with vm.profile(*modules, "wogify"):
        flags = vm.send("CommanderRules", limit=4)
        assert flags.enhanced and flags.starts and flags.choose
        for i,k in enumerate(code):
            n = blank()
            r = visit(n, 3, skill=i)
            assert r.action == 3
            if 100 <= k <= 105:
                assert r.npc.skills[k-100] == 1 and r.npc.lessons == 1 << i
            else:
                assert r.npc.abilities == k
            assert not visit(r.npc, 3, skill=i).action
            assert vm.send("CommanderHint", records["CommanderHint"](i)).text
        for j in range(9):
            c = blank()
            c.status = 0
            assert visit(c, 1, select=1, human=1, choice=-1, town=j).action == 2
            r = visit(c, 1, select=1, human=1, choice=j, town=(j+1)%9, enhanced=1)
            assert (r.action,r.amount,r.payment,r.npc.faction) == (1,1000,6,j)
            assert r.npc.abilities == 1 << (5,7,4,14,1,3,8,12,0)[j]
            n = r.npc
            n.equipment[0] = 146
            assert visit(n, 5, alive=1).npc.battles[0] == 1
            fallen = visit(n, 5).npc
            assert fallen.status == 2 and visit(fallen, 2).npc.status == 1
            for roll in [0,1]:
                r = visit(fallen, 2, human=1, roll=roll)
                assert (r.action,r.payment,r.amount) == (1,4+roll,2)
            n.equipment[1] = 149
            assert visit(n, 5).npc.status == 1
        for x in range(cases):
            n = blank()
            n.level, n.faction = rng.randrange(75), rng.randrange(9)
            n.skills[:] = [rng.randrange(6) for _ in range(6)]
            e = records["CommanderStats"](npc=n, enhanced=1, roll=x%65536)
            r = vm.send("CommanderStats", e, spell=-1, additional=-1)
            expected = [v+v*n.skills[j]//4 for j,v in enumerate(
                [5+n.level//2, 5+n.level//2, 30+15*n.level, 10+5*n.level])]
            assert [r.attack,r.defense,r.hp,r.high] == expected
            assert r.casts == 1+n.skills[4] and r.resistance == 10*n.skills[4]
            if n.faction == 8:
                assert r.spell == 66+x%4
            roll, obj, sub = rng.randrange(100), rng.choice([79,93]), rng.randrange(7)
            e = records["Placement"](object=obj,subtype=sub,stones=1,roll=roll,pick=x%65536)
            stone = vm.send("Placement",e).chest
            expected = (obj==93 and roll<20) or (obj==79 and sub in (1,3,4,5) and roll<10)
            assert stone == (7+x%4 if expected else 0)
            if stone:
                r = visit(blank(),4,stone=stone,roll=x%65536)
                assert r.action == 3 and (r.npc.abilities.bit_count() if stone==7 else sum(r.npc.skills)) == 1
        for limit in [4,6]:
            for hero_class in range(18):
                c = blank()
                c.faction = hero_class//2
                for level in range(1,75):
                    e = records["CommanderLevel"](npc=c, limit=limit, archetype=hero_class,
                        earned=2147483647 if level==1 else 0, roll=rng.randrange(65536))
                    r = vm.send("CommanderLevel", e, npc=c)
                    assert r.npc.level == level and r.remaining == (level<74)
                    assert sum(x != 0 for x in r.npc.skills) <= limit
                    c = r.npc
                assert sum(c.skills) == 5*limit
                assert c.abilities.bit_count() == limit*(limit-1)//2
    with vm.profile(*reversed(modules)):
        c = blank()
        c.faction = 2
        e = records["CommanderStats"](npc=c, enhanced=1)
        assert vm.send("CommanderStats",e,spell=-1,additional=-1).spell == 48


def gear(vm, ref, rng, cases):
    enhanced, boost = "wog_enhanced_artifacts", "wog_artifact_boost"
    equip = ref.script(enhanced)
    slots, masks = [list(map(int, row.split("/"))) for row in
                    re.findall(r"!!VR\((?:artSlots|skillBitSet)\[0\]\):C([\d/]+);", equip)]
    limits = [2147483647] + list(map(int, re.findall(
        r"!!VR\(unitLimit\)&\(diff\)[>=]+[1-4]:S(\d+);", ref.script(boost))))
    assert len(limits) == 5
    with vm.profile(enhanced, boost, "wog_commander_gear"):
        for i in range(8):
            e = records["GearChange"](skill=3, mastery=i%4, equip=i//4)
            expected = (0,0,1,3,1,2,3,3)[i]
            assert vm.send("GearChange",e,mastery=i%4).mastery == expected
        for i in range(28):
            e = records["GearRoll"](warfare=i%2)
            e.draw[:] = [rng.randrange(65536) for _ in range(20)]
            e.available[:] = [j<=i for j in range(28)]
            choices = set(range(i+1)) - ({10,20,27} if e.warfare else set())
            r = vm.send("GearRoll", e)
            n = min(len(choices),10)
            assert len(set(r.lessons[:n])) == n and set(r.lessons[:n]) <= choices
            assert list(r.slots[:n]) == slots[:n] and list(r.mask[:n]) == masks[:n]
            assert all(1<=x<=5 for x in r.values[:n])
        for high in range(8):
            p = records["GearPower"](diplomacy=1,unit=-1)
            for i in range(3):
                p.worn[66+i] = high>>i & 1
            r = vm.send("GearPower",p,strength=1)
            assert (r.diplomacy,r.strength) == (min(3,1+high.bit_count()), 3 if high==7 else 1)
        for level in range(8):
            e = records["GearPower"](unit=1,level=level,living=1)
            e.worn[103] = 1
            assert vm.send("GearPower",e,strength=1).health == (1,3,6,10,15,25,50,75)[level]
        for j in range(cases):
            e = records["WeeklyGear"](difficulty=rng.randrange(5),human=1,defense=rng.randrange(100))
            e.skills[7]=rng.randrange(4)
            e.worn[58]=j%2
            factor = 1+(j%2)
            for item in [65,67,92,93]:
                e.worn[item] = rng.randrange(3)
            n = rng.randrange(1,100000)
            e.troops[0].unit,e.troops[0].count = 0,n
            r = vm.send("WeeklyGear",e)
            gorgons = (1+e.defense//10)*e.worn[92]*factor
            mages = (1+e.skills[7])*e.worn[93]*factor
            assert r.gifts[1].count == gorgons and r.gifts[2].count == mages
            limit = limits[e.difficulty]
            assert r.gold == min(limit*100,(n+gorgons+mages)*15*factor)*e.worn[65]
            e.phase=3
            assert vm.send("WeeklyGear",e,spend=-1).extra[0] == (min(limit,n)*factor if e.worn[67] else 0)
            e.phase=0
            e.worn[103]=1
            for i in range(1,7):
                e.troops[i].unit,e.troops[i].count=2*i,1
            r = vm.send("WeeklyGear",e)
            assert not any(x.count for x in r.gifts)
            assert r.gold == min(limit*100,(n+6)*15*factor)*e.worn[65]
            e.worn[103] = 0
            e.worn[7] = e.worn[13] = e.worn[19] = e.worn[25] = 1
            e.troops[0].unit=14
            e.disabled = j%2
            start = records["WeeklyGearResult"]()
            start.units[:] = [stack.unit for stack in e.troops]
            r = vm.send("WeeklyGear",e,start)
            assert r.units[0] == (14 if e.disabled else 15)
            assert [(x.unit,x.count) for x in r.gifts[5:]] == [(25,1),(23,2),(17,4),(15,8)]


def henchmen(vm, ref, rng, cases):
    base = ref.script("wog_henchmen")
    lo, hi = map(int,re.search(r"VR\(battleExpGain:y\):R0/(\d+)/(\d+);",base).groups())
    assert (lo,hi) == (6,10)
    assert re.search(r"HENCH_SPELL_MAX\)\s*=\s*100;",ref.script("hench_options"))
    config = ref.root / "Mods/Enhanced Henchmen/Lang/henchman mod.json"
    if config.exists():
        constants = dict(re.findall(r'"(\w+)":\s+"(\w+)"',config.read_text("utf-8-sig")))
        assert [int(constants[k]) for k in ["battleExpStatic","battleExpRandom",
            "battleHeroExpCoef","battleExpMax","bonusHeroLvUp","bonusDaily","battleExpAIPct"]] == [6,4,5,1000,10,1,100]
    for enhanced in [False,True]:
        mods = ["wog_henchmen"] if not enhanced else ["enhanced_henchmen", "difficulty_henchmen"]
        with vm.profile(*mods):
            s = vm.send("HenchRules").settings
            assert bool(s.enhanced)==enhanced
            if enhanced:
                for i in range(9):
                    e = records["HenchOptions"](s,i,40)
                    settings = vm.send("HenchOptions",e,settings=s)
                    assert all(bytes(x).rstrip(b"\0") for x in settings.labels)
                    if i==6:
                        assert not settings.settings.ranks and not settings.settings.free
                    if i==7:
                        assert settings.settings.free
                    if i==8:
                        assert settings.settings.revive
            for j in range(cases):
                n = records["Henchman"](unit=1, status=2, experience=rng.randrange(5000), banner=-1)
                e = records["HenchStats"](settings=s,npc=n,day=rng.randint(1,500),level=rng.randint(1,75),
                    spells=3,power=28,knowledge=61,attack=12,defense=14,speed=6,low=11,high=24,
                    health=42,fight=rng.randrange(20000),ai=0,gold=450,human=j%2)
                r = vm.send("HenchStats",e,guard=-1)
                xp = n.experience+10*(e.level-1)+e.day-1
                fight = e.fight if e.fight>=13 else 650
                rate = max(3,int(c.c_float(fight**c.c_float(.6).value).value)*3//10*10 if enhanced else fight*8//100)
                assert (r.experience,r.level,r.requirement) == (xp,1+xp//rate,rate)
                assert r.price == (90*r.level if e.human else 0)
                assert r.health == 42*(100+xp*100//rate)//100+50-42
                assert r.low == 12*(100+xp*100//rate)//100-11
                assert r.high == 26*(100+xp*100//rate)//100-24
                assert r.attack == (12+xp//250)*(100+xp//25)//100-12
                assert r.speed == min(99,(6+xp//1000)*(100+xp//50)//100-6)
                assert (r.bonusCasts,r.bonusDamage) == ((2,270) if enhanced else (0,0))
                gain = rng.randrange(100000) if j%3 else 0
                death = j%5==0
                roll = rng.randrange(65536)
                a = records["HenchReward"](settings=s,npc=n,human=1,level=e.level,tier=0,alive=not death,
                                           gain=gain,roll=roll)
                result = vm.send("HenchReward",a,npc=n).npc
                add = lo+roll%(hi-lo+1) + (math.isqrt(gain)*5//100 if enhanced else 0)
                assert result.experience == n.experience+(0 if death or (enhanced and not gain) else add)
                assert result.stackXP == (min(8750,gain) if enhanced and not death else 0)
                assert (result.status==3)==death
            old = records["Henchman"](unit=7,status=2,experience=123,banner=-1)
            e = records["HenchSelect"](settings=s,npc=old,human=1,slot=1)
            e.troops[1].unit,e.troops[1].count=3,1
            r = vm.send("HenchSelect",e,npc=old,remove=-1,give=-1)
            assert not r.slots[1] and r.remove==-1
            e.troops[2].unit,e.troops[2].count=160,1
            r = vm.send("HenchSelect",e,npc=old,remove=-1,give=-1)
            assert not r.slots[2] and r.slots[1] and r.remove==1 and r.npc.unit==3
            assert (r.give,r.npc.experience) == ((7,123) if enhanced else (-1,0))
            e.troops[0].unit,e.troops[0].count,e.troops[0].fight=8,50,1000
            e.human,e.shots[1]=0,5
            assert vm.send("HenchSelect",e,npc=old,remove=-1,give=-1).npc.unit==3


def guarded_sites(vm, ref, rng, cases):
    chamber = ref.script("wog_death_chamber")
    palace = ref.script("wog_palace_of_dreams")
    assert "*3000 +6000" in chamber and "*200 +400" in chamber and "R5000" in chamber
    assert ":Wd-300" in palace and "(RES_GOLD)/d-100" in palace
    with vm.profile("wog_death_chamber","wog_palace_of_dreams","wog_summoning_stones"):
        for d in range(1,5):
            e = new_visit(15, expanded=1, mithril=1)
            e.roll[0] = d-1
            r = decision(vm,e)
            assert r.state[0] == d and r.action == 4
            e.state[:], e.phase, e.choice = r.state[:], 2, 0
            fight = decision(vm,e)
            assert fight.action == 5 and fight.severity == d and fight.quantity == 1
            e.phase, e.victory = fight.phase, 1
            reward = decision(vm,e)
            assert reward.funds[6:8] == [6000+3000*d,2*d+2] and reward.state[0] == -1
            assert reward.units[0] == 159 and reward.counts[0] == 10*(d+1)
            e.state[0], e.phase = -1, 0
            assert not any(decision(vm,e).funds)
            battle = records["SiteBattle"](site=15, severity=d, level=13, expanded=1)
            setup = vm.send("SiteBattle",battle)
            assert setup.hp == 200*d+400 and setup.counters == 5000 and setup.twice
            assert len({o.hex for o in setup.walls if o.hex}) == 30
            assert [g.count for g in setup.stacks[:11]] == [d+1]*4+[2*d+1]*6+[10*d]
            battle.side, battle.stage = 1, 2
            for turn in range(5):
                battle.round = turn
                wave = vm.send("SiteBattle", battle)
                assert sum(n>0 for n in wave.waves) == min(d,3)
                assert wave.age == (turn>1) and wave.clear == (turn==1)
                assert wave.stacks[0].count == {1:1+d,2:78*d+2}.get(turn,0)
        e = new_visit(33,movement=300)
        assert decision(vm,e).movement == 300
        e.movement = 301
        assert decision(vm,e).movement == 1
        e.phase, e.choice, e.funds[6] = 2, 1, 99
        e.rarity[9] = 2
        assert decision(vm,e).artifact == -1
        e.funds[6] = 100
        assert decision(vm,e).artifact == 9
        e = new_visit(21)
        e.state[0] = 1
        assert not decision(vm,e).action
        e.day, e.phase, e.choice = 2, 1, 1
        assert decision(vm,e).action == 6 and decision(vm,e).phase == 1
        for _ in range(cases):
            order = records["TownOrders"](choice=-1)
            order.funds[:] = [rng.randrange(15) for _ in range(7)]
            choices = []
            for slot, offer in enumerate(order.offers):
                order.capacity[slot] = rng.randrange(2)
                offer.unit, offer.count = slot*2, rng.randrange(15)
                offer.price[:] = [rng.randrange(3) for _ in range(6)]+[rng.randrange(15)]
                if offer.count and order.capacity[slot] and all(x<=y for x,y in zip(offer.price,order.funds)):
                    choices.append(slot)
            got = vm.send("TownOrders",order,records["TownOrdersResult"](selected=-1))
            assert got.selected == max(choices,default=-1)


def surveys(vm,ref,rng,cases):
    well = ref.script("wog_fishing_well")
    assert ":Sy2*8+y7*8+y8;" in well and ":Sy3*8+y11*4+y7;" in well
    skull = ref.script("wog_living_skull")
    assert "d-1000" in skull and ":Sy1 *3;" in skull
    with vm.profile("wog_living_skull","wog_fishing_well"):
        for text,phase,search,number in [(b"Angel Wings",3,0,72),(b"Pandora's Box",3,2,0),
                                        (b"Magic Arrow",4,1,15),(b"91",3,0,91)]:
            e = new_visit(50,query=text,phase=phase)
            e.state[0] = 1
            r = decision(vm,e)
            assert r.action == 1, (text,r.prompt)
            e.phase, e.funds[6], e.choice = r.phase, 100, 0
            pay = decision(vm,e)
            assert pay.funds[6] == -100 and pay.state[2] == 1
            e.phase, e.state[:] = pay.phase, pay.state[:]
            r = decision(vm,e)
            assert (r.action,r.search,r.target) == (8,search,number)
            e.phase, e.state[2] = 0, 3
            assert not decision(vm,e).action
        for rarity,price in [(1,0),(2,6),(4,12),(8,24),(16,0)]:
            e = new_visit(50,found=1,match=7,phase=17,mithril=1)
            e.rarity[7],e.choice,e.funds[7] = rarity,0,100
            r = decision(vm,e)
            assert r.bring == price and r.funds[7] == -price
        for random_map in (0,1):
            e = new_visit(49,randomMap=random_map,movement=1300,seed=23,x=31,y=70)
            e.choice,e.phase = 0,1
            for i in range(3+random_map):
                r = decision(vm,e)
                assert r.action==4 and not r.movement and r.state[1].bit_count()==i+1
                e.state[:] = r.state[:]
            e.phase = 0
            assert not decision(vm,e).action
            e.day = 29
            assert decision(vm,e).action == 1
        for i in range(min(cases,256)):
            e = new_visit(49,mithril=1,movement=7200,phase=1)
            e.choice = 0
            e.roll[:] = [rng.randrange(65536) for _ in range(16)]
            e.roll[7] = i%6
            r = decision(vm,e)
            assert r.movement == 2200
            res, kind, gold, qty, rarity, darts = [x%n for x,n in zip(e.roll[6:12],(7,6,8,6,3,3))]
            packed = ((kind+1)<<14 | gold<<11 | (7 if res==6 else res)<<8 |
                      qty<<5 | (rarity+1)<<2 | darts+1)
            assert r.state[7] == packed
            e.state[:], e.phase = r.state[:],31
            slot = r.state[3]
            e.troops[slot].unit,e.troops[slot].count = 9,100
            outcome = decision(vm,e)
            if kind==0: assert outcome.counts[slot]==121
            if kind==1: assert outcome.funds[6]==(gold+2)*100
            if kind==2: assert outcome.funds[7 if res==6 else res]==qty+3
            if kind==3: assert outcome.scroll==15 if rarity==2 else outcome.artifact>=7
            if kind==4: assert outcome.units[slot]==8
            if kind==5: assert outcome.counts[slot]==100-10*(1+darts)


def workshops(vm,ref,rng,cases):
    tower=ref.script("wog_emerald_tower")
    assert ":S(growth) +(halfGrowth);" in tower
    special=[int(x) for x in re.findall(r"VRy2&v3=10/v5=\d+:S(\d+);",tower)]
    assert len(special)==11
    art=ref.script("wog_artificer")
    prices={}
    for ids,price in re.findall(r"VRv4135\|((?:x1=\d+/?)+):S(\d+);",art.split("!?FU172;")[0]):
        prices.update({int(id):int(price) for id in re.findall(r"x1=(\d+)",ids)})
    enabled=set(map(int,re.findall(r"VRv41[23]\d&v41(?:0\d|1[0-4])=(\d+)(?:/v1=0)?:S1;",
                                   art.split("!?FU171;")[0])))
    overrides={int(k):int(v) for k,v in re.findall(r"VRx2\|x1=(\d+):S(\d+);",art)}
    assert len(enabled)>40 and overrides[94]==96
    with vm.profile("wog_emerald_tower","wog_artificer"):
        for id in sorted(enabled):
            if id not in prices:
                continue
            e=new_visit(52,mithril=1)
            e.funds[6:8]=[50000,500]
            e.worn[:]=[-1]*19
            e.worn[2]=id
            for times in (1,2):
                e.state[0:2]=[1,times-1]
                e.phase,e.choice=1,0
                offer=decision(vm,e)
                assert offer.action==1,(id,offer.prompt)
                e.phase=offer.phase
                confirm=decision(vm,e)
                assert confirm.action==1
                e.phase=confirm.phase
                job=decision(vm,e)
                assert job.artifact==overrides.get(id,id+1) and job.funds[6]==-prices[id]*times, id
                assert job.consume[2] and sum(job.consume)==1
                e.prices[job.artifact]=-1
                e.phase=1
                assert decision(vm,e).action==0
                e.prices[job.artifact]=0
        for items,product in [([37,45],153),(list(range(46,52)),108),(list(range(79,83)),93)]:
            e=new_visit(52,mithril=1,phase=1)
            e.choice=2
            e.worn[:len(items)]=items
            e.funds[6:8]=[10000,10]
            e.phase,e.choice=decision(vm,e).phase,0
            e.phase=decision(vm,e).phase
            job=decision(vm,e)
            assert job.artifact==product and sum(job.consume)==len(items)
        for i in range(min(cases,256)):
            e=records["EmeraldTower"](day=1,human=1,mithril=1,choice=0,phase=1001+i%19)
            s=e.species[0]
            s.unit,s.count,s.value,s.shots=1,1000,170,7
            s.growth,s.hp,s.damage,s.speed=[rng.randint(1,80) for _ in range(4)]
            e.funds[:]=[1000]*6+[10000,1000]
            r=vm.send("EmeraldTower",e)
            assert r.action==3 and r.sacrifice==s.growth+max(1,s.growth//2)
            assert r.steps[:4]==[max(1,n//d) for n,d in zip([s.damage,s.hp,s.speed,s.growth],[5,5,4,2])]
            if i%19>=8: assert r.price[7]==special[i%19-8]
            if i%19==6: assert r.shots==17
            s.count=r.sacrifice
            assert vm.send("EmeraldTower",e).action==2
        e=records["EmeraldTower"](day=5,used=1)
        e.species[0].unit,e.species[0].value,e.species[0].count=0,999,1
        for j in (1,2):
            s=e.species[j]
            s.unit,s.value,s.count=1,10,50
        assert not vm.send("EmeraldTower",e).action
        e.day=29
        assert vm.send("EmeraldTower",e).slot==1
        e.species[1].weekly=e.species[2].weekly=1
        assert vm.send("EmeraldTower",e).slot==0
        e.total=12
        assert not vm.send("EmeraldTower",e).action


def caves(vm,ref,rng,cases):
    script = ref.script("wog_adventure_cave")
    formations = [list(map(int,s.split("/"))) for s in re.findall(r"!!FU738[^:]*:P([0-9/]+);",script)]
    maps = re.findall(r"!!BF:([OM][\d O/]+);",script)
    assert len(formations)==len(maps)==10
    with vm.profile("wog_adventure_cave"):
        for i,row in enumerate(maps):
            if row.startswith("M"):
                *mask,kind=map(int,row[1:].split("/"))
                cells=[(kind,y*17+x) for y,bits in enumerate(mask) for x in range(17) if bits>>x&1]
            else:
                cells=[tuple(map(int,p)) for p in re.findall(r"O(\d+)/(\d+)",row)]
            setup=vm.send("SiteBattle",records["SiteBattle"](site=57,severity=i+1))
            assert setup.spread and setup.noMachines and setup.noTactics
            assert setup.start[:]==formations[i] and setup.mirror==(i==9)
            assert [(wall.id,wall.hex) for wall in setup.walls if wall.hex]==cells
        for code in range(64):
            e=new_visit(57,phase=110,mithril=1,expanded=1,mana=30)
            e.worn[:]=[-1]*19
            e.state[0:2]=[1,code]
            e.funds[6]=100000
            e.mastery[27]=3
            e.choice=0
            e.mine,e.victim,e.thief,e.loot=0,4,36,117
            e.troops[0].unit,e.troops[0].count,e.troops[0].hp=143,10,5
            mode=code//16
            choice=decision(vm,e)
            if code%4==0:
                e.phase=choice.phase
                offer=decision(vm,e)
                e.phase=offer.phase
                pay=decision(vm,e)
                fee=[1350,7500,4000,9000][mode]
                assert pay.funds[6]==-(fee*[4,3,2,2][code//4%4]//2)
                assert pay.job==mode and pay.personal[6]==1
                e.personal[:]=pay.personal[:]
                e.phase=choice.phase
                assert not decision(vm,e).action
            elif code%4==1:
                if code//4%4==1:
                    e.phase=choice.phase
                    result=decision(vm,e)
                    assert result.state[1]==code-4
                    e.state[:],e.phase=result.state[:],result.phase
                    choice=decision(vm,e)
                e.phase=choice.phase
                e.personal[mode]=2
                learned=decision(vm,e)
                assert learned.personal[mode]==3 and learned.state[1]>=64
            elif code%4==2:
                e.phase=choice.phase
                battle=decision(vm,e)
                index=code//4%8
                assert battle.quantity==[70,84,56,210,70,77,175,7][index]
                assert battle.enemy==[137,107,79,159,116,65,43,7][index]
                e.phase,e.victory=battle.phase,1
                won=decision(vm,e)
                assert won.state[1]==code+64 and won.funds[6]==[5000,7000,8000,3000,9000,5000,4000,5000][index]
                e.state[1],e.phase=won.state[1],110
                assert not decision(vm,e).action
            else:
                variant=code//4%4
                if mode==0: assert choice.journal.pools==1<<variant
                if mode==1: assert choice.job==5+variant
                if mode==2: assert choice.journal.cargo[4+variant]==1 and choice.state[1]==code+64
                if mode==3:
                    e.phase=choice.phase
                    altar=decision(vm,e)
                    assert altar.mana==30-[15,25,10,10][variant] and altar.journal.altars==1<<variant
        for obj,slot,price in [(88,0,1000),(89,0,2000),(90,0,3000),(113,1,5000),(112,2,2000),
                               (98,3,1000),(95,4,2000),(23,5,2000),(51,6,2000),(47,7,4000)]:
            sale=records["CaveSale"](object=obj,market=1)
            sale.cargo[slot]=4
            sold=vm.send("CaveSale",sale)
            assert (sold.item,sold.gold)==(slot,price*4)
        for turn in (0,1,20,21):
            e=records["CavePowers"](round=turn,pools=15,altars=15)
            e.lessons[:]=[3,3,3,3]
            r=vm.send("CavePowers",e)
            assert r.retaliate and r.steal and r.venom and r.fork and r.extraSpell==(turn==0)
            assert r.gain==(2 if 1<=turn<=20 else 0)
            assert r.enchant[:]==([41,53,27,43] if turn==0 else [0]*4)


def mithril(vm, ref, rng, cases):
    script = ref.script("wog_mithril")
    cost_line, = re.findall(r"VR\(upgCosts\[0\]\):C([0-9/]+);", script)
    costs = [int(n) for n in cost_line.split("/")]
    fields = [int(n) for n in re.findall(r"VRy5&v1=\d+:S(\d+);", script)]
    assert len(fields) == 9
    freq, = re.findall(r"\(WOG_171_MILL_GARDEN_FREQUENCY\) = (\d+);", script)
    with vm.profile("wog_mithril"):
        for i, terrain in enumerate(fields):
            e = records["Enhance"](object=98, choice=i, balance=10, owned=1)
            r = vm.send("Enhance", e)
            assert (r.action, r.value, r.price) == (3, terrain, 1 if i < 7 else 3)
        for i in range(cases):
            res, qty, wait = rng.randrange(7), rng.randrange(1,15), rng.choice([0, rng.randrange(1,36)])
            e = records["MithrilFind"](site=0,resource=res,amount=qty,interval=wait,roll=rng.randrange(36))
            r = vm.send("MithrilFind", e)
            bars = qty // 2 + 1 if res in (0,2,6) else qty
            if wait or not 2 <= qty <= 9:
                bars = 0
            assert (r.bars, r.interval) == (bars, e.roll if bars else max(0,wait-1))
            price = costs[res] if i % 2 else 4 + 3 * (res == 6)
            e = records["Enhance"](object=53,current=res,existing=rng.randrange(2),allied=rng.randrange(2),
                                   changing=i%2,balance=rng.randrange(12))
            r = vm.send("Enhance", e)
            assert r.action == int(e.allied and not e.existing and e.balance >= price)
            if r.action:
                assert r.price == price and r.value == 7
            e = records["MithrilFind"](site=3,roll=rng.randrange(int(freq)),amount=qty,bonus=i%2)
            r = vm.send("MithrilFind", e)
            assert r.doubled == i%2 and r.bars == (qty * (1+i%2) if e.roll+1 == int(freq) else 0)
            e = records["Enhance"](object=17,level=rng.randrange(1,8),options=1,allied=1,balance=7,evolved=i%2)
            assert vm.send("Enhance", e).price == (1 + (e.level>3) + (e.level>5)) * (1+i%2)
            e = records["University"](human=i%2,gold=3500)
            e.offered[:] = rng.sample(range(28),4)
            e.skill[:] = [rng.randrange(4) for _ in range(28)]
            r = vm.send("University", e, first=-1, second=-1)
            eligible = [n for n in e.offered if e.skill[n] == 1]
            assert [r.first,r.second] == (eligible+[-1,-1])[:2]
            assert r.price == (3000 if e.human and eligible else 0)


def neutral_city(vm, ref, rng, cases):
    script = ref.script("wog_neutral_town")
    tiers = {(int(i),int(j)):int(u) for i,j,u in re.findall(r"UN:T8/(\d)/(\d)/(\d+);",script)}
    assert len(tiers) == 14
    with vm.profile("wog_neutral_town","wog_upgraded_dwellings"):
        policy = vm.send("FactionSetup", records["FactionSetup"](expanded=1)).options
        assert policy.neutral and policy.dwellings
        for t in range(7):
            r = vm.send("TownRoster", records["TownRoster"](town=8,tier=t,expanded=1))
            assert (r.basic,r.upgrade) == (tiers[t,0],tiers[t,1])
            for i, unit in enumerate((r.basic,r.upgrade)):
                c = records["Creature"](id=unit,expanded=1,policy=policy,peerFight=1010,
                                        peerValue=2001,peerGrowth=7,peerHorde=2)
                result = vm.send("Creature",c)
                assert result.tier == t and result.town == 8
                if unit in (164,166):
                    assert result.twice and result.flying == i and result.fight == 1010
                if unit == 135:
                    assert (result.hitPoints,result.value,result.fight) == (300,2401,1212)
        for t, site in enumerate((59,69,72,71,70,60,61)):
            for roll in range(4):
                e = records["Settlement"](site=site,policy=policy,roll=roll)
                r = vm.send("Settlement",e,site=-1,unit=-1)
                assert r.unit == tiers[t,int(roll == 3)]
        for id in range(128,136):
            r = vm.send("Champion",records["Champion"](hero=id,policy=policy),kind=-1)
            assert r.kind == [4,0,0,5,4,0,1,0][id-128] and r.title and r.detail
        for i in range(cases):
            e = records["HeroStart"](hero=rng.randrange(156),owner=0,policy=policy)
            r = records["HeroStartResult"]()
            original = [rng.choice([118,112,115,119,128,-1]) for _ in range(7)]
            r.unit[:] = original
            changed = vm.send("HeroStart",e,r)
            assert changed.unit[:] == [{118:138,112:140,115:164}.get(u,u) for u in original]


def faction_balance(vm, ref, rng, cases):
    script = ref.script("wog_rebalanced_factions")
    recruit = re.findall(r"!!HE(\d+):H(\d)/(-?\d+)/(\d+)/(\d+);", script)
    assert len({int(h) for h,*_ in recruit}) == 31
    primaries = re.findall(r"!!HE(\d+):F(\d)/(\d)/(\d)/(\d);", script)
    bonuses = re.findall(r"!!HE(\d+):Y(\d+)/(\d+)/999/2;",script)
    with vm.profile("wog_rebalanced_factions"):
        for h,idx,u,lo,hi in recruit:
            e = records["Recruits"](hero=int(h))
            r = vm.send("Recruits",e)
            assert [r.unit[int(idx)],r.low[int(idx)],r.high[int(idx)]] == list(map(int,(u,lo,hi)))
        for h,*stats in primaries:
            e = records["HeroStart"](hero=int(h))
            assert vm.send("HeroStart",e).primary[:] == list(map(int,stats))
        for h,kind,amount in bonuses:
            e = records["LegacyBonus"](hero=int(h))
            property_name = {"7":"mana","9":"experience","21":"gold","65":"movement"}[kind]
            assert getattr(vm.send("LegacyBonus",e),property_name) == int(amount)
        for t in (1,14,15,16,21,22,23,100):
            result=vm.send("Mature",records["Mature"](day=t),unit=-1)
            assert (result.unit,result.stage,result.hp,result.gold) == (109,(t>=15)+(t>=22),20,25)
        for _ in range(cases):
            e=records["HeroStart"](hero=rng.randrange(16,32), random=rng.randint(0,1))
            r=records["HeroStartResult"]()
            units=[rng.choice([16,17,18,19,-1]) for _ in range(7)]
            r.unit[:]=units
            r.count[:]=[2]*7
            r=vm.send("HeroStart",e,r)
            for i, unit in enumerate(units):
                expected = (unit,2)
                if e.random and unit==16: expected = (17 if e.hero==17 else 14,5)
                if e.random and unit==18: expected = (14,10)
                assert (r.unit[i],r.count[i]) == expected
        for h in range(156):
            e=records["HeroNote"](hero=h)
            e.policy.specialty = h%2
            assert vm.send("HeroNote",e).notice
    with vm.profile("wog_rebalanced_factions 1"):
        e=records["Recruits"](hero=34)
        assert not vm.send("Recruits",e).high[2]
        assert not vm.send("HeroNote",records["HeroNote"](hero=3)).notice


def monster_perks(vm, ref, rng, cases):
    script = ref.script("wog_enhanced_monsters")
    fields = dict(zip("ADCMESOPNGVHL", ("attack defense cost minDamage maxDamage speed town "
           "hitPoints shots growth low high tier").split()))
    changes = re.findall(r"!!MA:([ADCMESOPNGVHL])(\d+)/(\d+)(?:/(\d+))?;",script)
    assert len(changes)==274
    with vm.profile("wog_enhanced_monsters"):
        for key,unit,num,val in changes:
            r = vm.send("Creature",records["Creature"](id=int(unit)))
            if key=="C":
                assert r.cost[int(num)]==int(val)
            else:
                assert getattr(r,fields[key])==int(num)
        for u in range(197):
            e=records["MonsterPerk"](unit=u,trained=True)
            r=vm.send("MonsterPerk",e,spell=-1)
            assert r.counters == (2 if u==156 else int(u in (96,97,135,143,168)))
            assert r.slowImmune == (u==142)
            assert r.decay == (u==159)
            assert r.penetration == (40 if u in (97,156) else 0)
        for n in [99,100,101,199,200,999,1000,1001,2147483647]+[rng.randint(1,3000) for _ in range(cases)]:
            e=records["TroopLoss"](unit=159,count=n)
            expected = 0 if n<=100 else (n//100)*min(n//100,10)
            assert vm.send("TroopLoss",e).lost == expected
        for u,spell,chance in [(74,45,10),(75,45,20),(100,73,10),(101,73,20),
                               (170,78,100),(171,21,100),(58,73,20),(60,74,10),
                               (61,74,20),(80,54,20),(26,71,20),(27,70,20),(82,21,20),
                               (132,16,20),(133,15,20),(40,17,20),(83,80,20),(68,50,20)]:
            for n in range(100):
                e=records["MonsterHit"](unit=u,count=32,active=True,target=0,living=True,roll=n,
                                        ranged=u in (74,75,100,101,170,171))
                r=vm.send("MonsterHit",e,spell=-1)
                assert r.spell == (spell if n< chance else -1)
                assert r.suppress == (n<chance and not e.ranged and u!=58)
        for _ in range(cases):
            e=records["Damage"](defender=69,attacker=rng.choice((69,0,66)),original=rng.randrange(2**30))
            r=vm.send("Damage",e,damage=e.original)
            assert r.damage == (e.original if e.attacker==69 else e.original//2)
            spell=rng.randrange(70)
            target=rng.choice((141,159,12))
            magic=records["MagicExposure"](unit=target,spell=spell)
            doubled=spell in (11,13,21,22,26,29) and target!=12 or (
                target==159 and spell in (16,20,17,19,57,18,23))
            assert vm.send("MagicExposure",magic,percent=100).percent == (200 if doubled else 100)


def hero_specialization(vm,ref,rng,cases):
    script = ref.script("wog_specialization")
    mana,base=map(int,re.search(r"VR\(mistBon\):Sl\* *(\d+) \+(\d+)",script).groups())
    with vm.profile("wog_specialization"):
        for level in range(1,76):
            for subject in (8,26):
                r=vm.send("Specialist",records["Specialist"](ability=0,subject=subject,level=level))
                assert (r.mana if subject==8 else r.drain) == level*mana+base
        for _ in range(cases):
            e=records["Specialist"](ability=rng.choice((1,4)),subject=rng.choice((56,62,146,50,12)),
                hp=rng.randint(1,1000),level=rng.randint(1,74),tier=rng.randint(0,6))
            r=vm.send("Specialist",e)
            if e.subject in (56,62,146):
                assert r.commander==16*(e.subject==146) and r.hp==r.damage==0
            else:
                assert r.hp==(3*e.level+12)*e.hp//100 and r.damage==(10 if e.tier==6 else e.tier+1)
        for original,level,effect in ((38,4,54),(39,3,54),(19,4,15),(21,3,29),(13,2,27),(44,2,28),
                                      (22,4,29),(24,2,15),(17,2,17),(15,1,15),(18,5,15)):
            e=records["Specialist"](ability=3,subject=original,spellLevel=level,damage=original not in (38,39,44))
            assert vm.send("Specialist",e,spell=-1).spell==effect
        for original,spell,level,damage,interval in ((19,15,1,True,28),(15,15,1,True,18),
                                                   (17,17,2,True,26),(44,28,2,False,16),(55,55,4,False,32)):
            e=records["AutomaticSpell"](original=original,spell=spell,level=level,damage=damage)
            assert vm.send("AutomaticSpell",e).interval==interval


def war_machines(vm,ref,rng,cases):
    for option in (1,2,3):
        module="wog_war_machines_"+str(option)
        script=ref.script(module)
        with vm.profile(module):
            config=vm.send("MachineRules")
            assert config.mode==option
            assert list(config.prices)==([0]*3 if option==1 else [1000]*3 if option==2 else [1500,750,750])
            for _ in range(cases):
                level,owned,skill,count=rng.randint(1,74),rng.randint(1,40),rng.randrange(4),rng.randint(1,12)
                attack,defense=rng.randrange(100),rng.randrange(100)
                spec=rng.randrange(2)
                machine=rng.randrange(4)
                e=records["MachineStack"](machine=machine,skill=skill,amount=count,attack=attack,
                    defense=defense,owned=owned,level=level,trained=spec)
                stack=vm.send("MachineStack",e,count=count if machine!=3 else 0)
                heal=records["TentPower"](level=level,owned=owned,skill=skill,tents=count,
                    defense=defense,specialist=spec)
                power=vm.send("TentPower",heal,step=1)
                if option==1:
                    assert "WOG_54_UPGRADE_LIMIT" in script
                    full=(skill+owned)*20+80
                    base=(skill+1)*full//4
                    assert power.low==power.high==base+(count-1)*base//10
                    if machine==3 and skill:
                        assert (stack.count,stack.health,stack.shots)==(1,500+skill*skill*50+50*level,2**skill)
                    if machine==0:
                        assert (stack.damagePercent,stack.health,stack.speedLoss)==(full,200+owned*50,skill)
                    if machine!=3:
                        used=rng.randrange(4)
                        e=records["Workshop"](machine=machine,price=1000,owned=owned,upgrades=used,level=level,gold=100000)
                        r=vm.send("Workshop",e)
                        assert r.upgrade and r.cost==1000*(owned+1)//(5,4,3)[machine]
                        assert r.maximum==int(used<3 and level>owned)
                elif option==2:
                    assert "WOG_55_PlaceCatapult" in script
                    if machine==3 and skill:
                        assert (stack.count,stack.high,stack.crit)==(skill,attack+defense+10,min(74,level*skill//2)+1)
                    roll=rng.randint(0,24)
                    assert power.low+power.step*roll==defense+(roll+1)*(skill+1)
                    assert power.rolls==count and power.high==defense+25*(skill+1)
                else:
                    assert "WOG_73_BattleFunc_CalculateHealingPower" in script
                    if machine!=3:
                        assert stack.count==count+owned-1
                    assert (power.low,power.high)==((skill+1+2*spec*level)*count,((skill+1)*25+2*spec*level)*count)
                    age=rng.randrange(35)
                    stock=rng.randrange(151)
                    built,factory=rng.randrange(2),rng.randrange(2)
                    e=records["Workshop"](machine=0,factory=factory,price=1500,stock=stock,age=age,
                                           gold=rng.randrange(100000),built=built)
                    r=vm.send("Workshop",e)
                    for day in range(age):
                        if factory: stock=2
                        elif not built: stock=1
                        elif stock<=148: stock+=2
                    assert (r.stock,r.maximum)==(stock,min(stock,e.gold//1500))


def guilds_and_cards(vm,ref,rng,cases):
    script=ref.script("wog_freelancers")
    divisor=int(re.search(r"VRy7:Sy5 \*y3 :(\d+)",script)[1])
    with vm.profile("wog_freelancers","wog_tavern_gambling"):
        for i in range(cases):
            e=records["Contracts"]()
            e.units[:]=[rng.randrange(2) for _ in range(197)]
            e.roll[:]=[rng.randrange(65536) for _ in range(6)]
            units=vm.send("Contracts",e).offers[:]
            assert len(set(units))==6 and all(e.units[u] and
                u not in (122,124,126,128) and not (145<=u<150 or 160<=u<=163 or 174<=u<=191) for u in units)
            f=records["Freelancers"](unit=units[0],tier=rng.randrange(7),day=rng.randint(1,365),
                                     price=rng.randrange(20000))
            r=vm.send("Freelancers",f)
            n=max(1,min(4095,(7-f.tier)**2*f.day//2))
            assert (r.count,r.cost,r.delay)==(n,f.price*n//divisor,2)
            e=records["CardGame"](day=9,last=5,score=rng.randrange(14),players=rng.randint(2,5),
                luck=rng.randint(-3,3),skill=rng.randrange(4),trinkets=rng.randrange(5),
                hourglass=rng.randrange(2),fortune=1,air=rng.randrange(4),mana=rng.randrange(10),
                gold=rng.randrange(5001),movement=rng.randrange(250,800),cast=rng.randrange(2),
                high=rng.randrange(2),roll=rng.randint(1,100),extra=rng.randint(0,50),prize=rng.randint(100,108))
            before=vm.send("CardGame",e,prize=-1)
            assert before.score==e.score-2 and not before.spent and before.last==9
            assert bool(before.allow)==(e.movement>=300 and e.score<12)
            e.deal=1
            r=vm.send("CardGame",e,prize=-1)
            bet=e.players*(1000 if e.high else 100)
            if not before.allow or e.gold<bet:
                assert not r.spent and not r.gold
                continue
            luck=e.luck+e.skill+e.trinkets
            if e.cast and e.mana>=(5 if e.air else 7):
                luck+=max(1,e.air)
            result=e.roll+(0 if e.hourglass else 7*luck)
            delta= -bet if result<=30 else -bet//2 if result<=60 else 0 if result<=75 else bet if result<=95 else 2*bet
            assert (r.gold,r.spent,r.prize)==(delta,4,e.prize if result>95 else -1)
            assert bool(r.fight)==(result>100 and result+e.extra>140)
        for days,friend,active,near,want in [(1,0,1,1,0),(0,0,1,0,1),(0,0,1,1,2),(0,0,0,1,3),(1,1,1,0,4)]:
            p=records["Pursuit"](remaining=days,allied=friend,active=active,reached=near)
            assert vm.send("Pursuit",p).action==want


def garrisons(vm,ref,rng,cases):
    script=ref.script("wog_garrisons")
    guards={}
    for var,ground,k,n in re.findall(r"VRy([2345])&y1=(\d)/y6=(\d+):S(-?\d+);",script):
        guards.setdefault(int(ground),{}).setdefault(int(k),{})[int(var)]=int(n)
    assert sum(map(len,guards.values()))==43
    artifacts=[int(n) for n in re.findall(r"VRy5&y1=4/y7=\d+:S(\d+);",script)]
    assert len(artifacts)==16
    with vm.profile("wog_garrisons 3"):
        for t,table in guards.items():
            for k,raw in table.items():
                e=records["Garrison"](width=36,ordinal=1,terrain=t,roll=k-1,expanded=1)
                r=vm.send("Garrison",e)
                assert r.spawn and (r.wings,r.flanks,r.center,r.line)==tuple(raw[i] for i in range(2,6))
            for turn in range(4):
                e=records["GarrisonFight"](terrain=t, round=turn)
                r=vm.send("GarrisonFight",e)
                if turn==0:
                    assert r.mines[:]==[int(n) for n in re.findall(r"Q1/(\d+)/0",script)]
                    assert r.rocks[0].id==int(re.search(fr"VRv2&v1={t}:S(\d+)",script)[1])
                else:
                    assert r.sand==(t in (1,4)) and r.forget
                    assert bool(r.cold[0])==(t==3 and turn%2==1)
                    assert bool(r.walls[0])==(t==7 and turn%2==1)
        for i in range(cases):
            e=records["GarrisonWeek"]()
            e.count[:]=[rng.randrange(5000) for _ in range(7)]
            assert vm.send("GarrisonWeek",e).add[:]==[max(1,v//20) if v else 0 for v in e.count]
            loot=records["GarrisonLoot"]()
            loot.roll[:]=[rng.randrange(65536) for _ in range(9)]
            r=vm.send("GarrisonLoot",loot,artifact=-1)
            assert r.artifact==(artifacts[loot.roll[7]%16] if loot.roll[0]%5==3 else -1)
            assert 625<=r.gold<=2500 and 2<=sum(r.funds)<=16
    for d in range(1,4):
        with vm.profile(f"wog_garrisons {d}"):
            for size in range(1,8):
                for i in range(1,size+6):
                    e=records["Garrison"](width=size*36,ordinal=i,terrain=rng.randrange(8),roll=rng.randrange(65536))
                    r=vm.send("Garrison",e)
                    assert r.spawn==(i>=(0,size+5,size+2,1)[d]) and r.reset==(i==size+5)
                    assert r.wings<145 and r.center<145


def investments(vm,ref,rng,cases):
    script=ref.script("wog_castle_upgrading")
    income=int(re.search(r"wog_45_goldBonus\^:S(\d+);",script)[1])
    cost=int(re.search(r"wog_45_goldCost\^:S(\d+);",script)[1])
    with vm.profile("wog_castle_upgrading"):
        for i in range(cases):
            e=records["TownExpansion"](town=rng.randrange(9),slot=rng.randrange(-1,7),
                built=1,issued=rng.randrange(20),growth=rng.randrange(30),mithril=rng.randrange(2))
            if e.slot<0:
                e.issued*=income
            e.price[:]=[rng.randrange(8) for _ in range(6)]+[rng.randrange(50,6000)]
            r=vm.send("TownExpansion",e)
            counts=[0]*8
            rare=next((k for k in (1,3,4,5) if e.price[k]),0)
            if e.slot<0:
                n=e.issued//income+5
                counts[6]=n*cost
                if e.mithril:
                    counts[7]=n
                else:
                    counts[0]=counts[2]=counts[rare or (5,4,5,1,1,3,4,3,1)[e.town]]=n
                assert r.increase==income
            else:
                growth=min(max((e.growth+1)//2,1),10)
                n=e.issued//growth+1
                for idx in (0,2):
                    counts[idx]=e.price[idx] if e.price[idx]>=5 else 5*n
                if rare:
                    counts[rare]=e.price[rare]*growth*5
                counts[6]=e.price[6]*growth*5*n//100*100
                assert r.increase==growth
            assert r.lock and r.cost[:]==counts
            e.ai,e.roll=1,rng.randint(1,1000)
            free=vm.send("TownExpansion",e)
            assert bool(free.increase)==(e.roll<=150 and (e.roll<=50)==(e.slot==-1)) and sum(free.cost)==0


def espionage(vm,ref,rng,cases):
    script=ref.script("wog_espionage")
    tiers={}
    for clause,level in re.findall(r"VRy1&y1=([^;:]+):S([1-7]);",script):
        for unit in re.findall(r"\d+",clause):
            tiers.setdefault(int(unit),int(level))
    assert tiers.get(92)==4
    with vm.profile("wog_espionage"):
        for unit in range(197):
            e=records["SpyMission"](action=3,unit=unit,available=5000,success=2004)
            e.dice[:]=[1]*5
            assert vm.send("SpyMission",e).amount==2000//tiers.get(unit,unit), unit
        for i in range(cases):
            e=records["SpyMission"](action=rng.randrange(6),hero=rng.randrange(156),
                town=rng.randrange(9),fort=rng.randrange(4),guard=rng.randrange(2),
                success=rng.randrange(42),attempts=rng.randrange(9),index=rng.randrange(7),
                available=rng.randrange(20000),unit=rng.randrange(197),spellLevel=rng.randrange(1,6))
            e.dice[:]=[rng.randint(1,21) for _ in range(5)]
            r=vm.send("SpyMission",e,demolish=-1)
            attempts=e.attempts+int(e.action!=0)
            score=sum(e.dice)-2*e.success+5*e.fort+30*e.guard+16*max(0,attempts-1)
            score-=10 if e.town*16<=e.hero<e.town*16+16 else e.town
            score=min(100,max(1,score))
            threshold=95 if not e.action else (90-e.spellLevel*10 if e.action==2 else 90)
            assert (r.exposure,r.lost)==(score,score>threshold)
            if r.lost:
                assert not r.amount and not r.attempts and not r.steal
                continue
            assert r.attempts==attempts
            if e.action==1:
                assert r.amount==min(e.available,(e.available//10+e.success*(100 if e.index==6 else 1))//2)
            elif e.action==3:
                assert r.amount==max(0,min(e.available-1,(e.success-4)//tiers.get(e.unit,e.unit))), (e.unit,e.available,e.success,r.amount,tiers.get(e.unit,e.unit))
            elif e.action==4:
                assert r.amount==max(0,min(e.available,(e.success-3)//(e.index+1)))
            elif e.action==0:
                assert r.report and r.resources==(score<=80) and r.success==e.success
        for level in range(1,4):
            e=records["SpyOrders"](scouting=level,trained=1,elapsed=3)
            r=vm.send("SpyOrders",e)
            assert r.operations[:]==[1,level>=2,level>=2,level==3,level==3,0]
    with vm.profile("wog_espionage 1"):
        e=records["SpyOrders"](scouting=2,trained=1,elapsed=3)
        assert vm.send("SpyOrders",e).operations[:]==[1,1,1,0,0,1]


def sorcery(vm,ref,rng,cases):
    script=ref.script("wog_sorcery")
    divisor,base=map(int,re.search(r"VR\(maxRange\):\s*:(\d+)\s*\+(\d+)",script).groups())
    with vm.profile("wog_sorcery"):
        for i in range(cases):
            e=records["Scry"](object=rng.choice([55,61,100,32,109,112]),
                level=rng.randrange(1,101),mastery=rng.randrange(4),
                visible=int(i%11!=0),sameLevel=int(i%5!=0),ready=1,claimed=int(i%3==0))
            radius=e.level//divisor+base+2*e.mastery
            e.distanceSquared=radius**2+rng.randint(-2,1)
            eligible=e.visible and e.sameLevel and e.mastery and e.distanceSquared<radius**2
            assert vm.send("Scry",e).action==(3 if eligible and e.mastery==3 and not e.claimed else 1 if eligible else 0)
            e.object=113
            assert vm.send("Scry",e).action==(2 if eligible else 0)
            x=records["EnrichPickup"](level=e.level,mastery=e.mastery,resource=rng.randrange(-1,8),
                original=rng.randint(1,15)*500)
            n=max(1,e.level//(4 if x.resource in (0,2,6) else 6))+(e.mastery==3)
            if x.resource==6:
                n*=100
            elif x.resource<0:
                n=min((e.mastery-1)*500,7500-x.original)
            assert vm.send("EnrichPickup",x).extra==(n if e.mastery>1 else 0)


def practice(vm,ref,rng,cases):
    script=ref.script("wog_eagle_eye_i")
    divisor,offset=map(int,re.search(r"VR\(bonus:y\):S\(skillLvl\) \*(\d+) \+(\d+)",script).groups())
    with vm.profile("wog_eagle_eye_i","wog_learning_i","wog_scouting_i","wog_estates_i",
                    "wog_scholar","wog_learning_ii","wog_tactics","wog_resistance_i"):
        for i in range(cases):
            e=records["Lesson"](weekly=i%2,book=int(i%11!=0),eagle=rng.randrange(4),
                scholar=rng.randrange(4),wisdom=rng.randrange(4),vacant=rng.randrange(2))
            e.draw[:]=[rng.randrange(65536) for _ in range(3)]
            e.level[:]=[rng.randrange(6) if j<i%70 else 0 for j in range(70)]
            r=vm.send("Lesson",e,first=-1,second=-1)
            rank=e.scholar if e.weekly else e.eagle
            levels={j for j,n in enumerate(e.level) if 0<n<=min(e.wisdom+2,rank+1)}
            chance=not e.weekly or e.draw[0]%100>=70-10*rank
            if levels and rank and e.book and chance:
                assert r.first in levels and r.second in levels
                assert (r.first==r.second)==(len(levels)==1 or e.weekly==1)
            else:
                assert r.first==r.second==-1
            x=records["ExtraTraining"](learning=i%4,roll=rng.randint(1,100),primary=rng.randrange(4))
            assert vm.send("ExtraTraining",x,increase=-1).increase==(x.primary if x.learning and
                x.roll<=x.learning*divisor+offset else -1)
            m=records["SkillMorning"](day=1+i,weekday=1+i%7,ai=i%2,disabled=i%3==0,
                rivals=i%4!=3,speculum=i%2,spyglass=i%3==1)
            m.skills[:]=[rng.randrange(4) for _ in range(28)]
            m.estate[:]=[-1,rng.randint(-1,5),rng.randint(-1,5)]
            m.roll[:]=[rng.randrange(65536) for _ in range(6)]
            a=records["SkillMorningResult"]()
            a.estate[:]=m.estate[:]
            r=vm.send("SkillMorning",m,a)
            assert r.experience==(m.skills[21]*100 if i and m.rivals else 0)
            assert r.rogues==(m.skills[3]*2-1+m.speculum+m.spyglass
                if i and m.skills[3] and (m.ai or not m.disabled) else 0)
            totals=[0]*6
            if m.weekday==1 and i:
                for j in range(m.skills[13]):
                    resource=m.estate[j] if m.estate[j]!=-1 else m.roll[j]%6
                    assert r.estate[j]==resource
                    totals[resource]+=(1+m.roll[3+j]%2)*(2 if resource in (0,2) else 1)
            assert r.payout[:]==totals
            q=records["Disarm"](resistance=i%4)
            q.loss[:]=[rng.randrange(15) for _ in range(7)]
            w=vm.send("Disarm",q)
            assert sorted(q.loss[j] for j in range(7) if w.replace[j])==sorted(filter(bool,q.loss))[:i%4]


def field_skills(vm,ref,rng,cases):
    script=ref.script("wog_artillery")
    patches={int(key): round(100*struct.unpack("<f",struct.pack("<I",int(value)))[0])
             for key,value in re.findall(r"!!UN:C(\d+)/\(UNC_INT\)/(\d+);",script)}
    limits=[int(n)+1 for n in re.findall(r":R0/0/(\d+); +\[set random roll",script)]
    assert limits==[1200,800,600]
    with vm.profile("wog_armorer","wog_sorcery_ii","wog_resistance_ii","wog_pathfinding","wog_navigation","wog_luck","wog_mysticism_ii","wog_eagle_eye_ii","wog_artillery","wog_first_aid","wog_scouting_ii"):
        for rank in range(1,4):
            factors=vm.send("SkillFactors",records["SkillFactors"](rank))
            assert [factors.defense,factors.resistance,factors.sorcery]==[
                patches[addr+4*(rank-1)] for addr in [6547980,6548044,6548092]]
            assert factors.minimumSpeed==5+rank and factors.setBonus==20
            for human in [0,1]:
                outcomes=[0]*4
                for draw in range(2400):
                    step=records["ScoutStep"](rank,human,1,1,draw)
                    reward=vm.send("ScoutStep",step,resource=-1)
                    code=draw%limits[rank-1]
                    outcomes[reward.event]+=1
                    effects=[reward.mana,reward.gold,reward.quantity,reward.morale,reward.luck,
                             reward.experience,reward.movement,reward.radius,reward.event]
                    assert sum(x!=0 for x in effects)==(0<code<=10+2*human)
                    assert reward.radius==((16+3*rank) if code==10 else 0)
                    assert reward.quantity=={3:2,4:8}.get(code,0)
                assert outcomes[1:]==[x*2400//limits[rank-1] for x in [1,human,human]]
        for i in range(cases):
            rank=i%4
            e=records["CounterSpell"](rank,*[rng.randrange(2) for _ in range(3)],rng.randrange(100))
            chance=10*rank+5*e.bird+10*e.watchman+15*e.emblem+20*(e.bird and e.watchman and e.emblem)
            assert vm.send("CounterSpell",e).cancel==bool(rank and e.roll<chance)
            mana=rng.randrange(32768)
            sealed=vm.send("SkillClash",records["SkillClash"](rank,mana)).sealed
            assert sealed==math.ceil(mana*(rank+1)/10) if rank else sealed==0
            e=records["FieldRescue"](rank,rng.randint(1,75),rng.randrange(2))
            e.health[:]=[rng.randint(1,750) for _ in range(7)]
            e.losses[:]=[rng.randrange(25) for _ in range(7)]
            e.roll,e.first=rng.randint(1,50),rng.randrange(7)
            r=vm.send("FieldRescue",e,slot=-1)
            hp=(e.level+e.roll)*(rank+1+e.ammo)
            valid=[j for j in range(7) if e.losses[j] and e.health[j]<=hp]
            slot=min(valid,key=lambda j:(j-e.first)%7,default=-1)
            assert r.slot==slot and r.count==(min(e.losses[slot],hp//e.health[slot]) if slot>=0 else 0)
            e=records["OpeningShot"](rank)
            e.targets[:]=[rng.randrange(i%19+1) for _ in range(21)]
            r=vm.send("OpeningShot",e,target=-1)
            best=max(e.targets)
            assert (r.target,r.factor)==((e.targets[:].index(best),rank) if rank and best else (-1,0))
            e=records["LuckyRanks"](rank,rng.randrange(4),rng.randrange(2))
            e.live[:]=[rng.randrange(2) for _ in range(7)]
            e.pick[:]=[rng.randrange(65536) for _ in range(3)]
            e.roll[:]=[rng.randint(1,100) for _ in range(3)]
            r=vm.send("LuckyRanks",e)
            assert r.bonus==e.navigation*e.aboard
            assert sum(r.fortune)==sum(x<=rank*10 for x in e.roll[:min(rank,sum(e.live))])
            assert all(not f or e.live[j] for j,f in enumerate(r.fortune))


def skill_text(vm,ref,rng,cases):
    script,=ref.sources("wog_skill_text")
    rows={int(line[:6])-175000:line.split(b"\t")[1]
          for line in script.with_suffix(".ert").read_bytes().split(b"\r\n") if line}
    def label(skill,rank,kind=2,difficulty=0):
        result=vm.send("Description",records["Description"](kind=kind,id=skill,rank=rank,
                       difficulty=difficulty),text=b"Original")
        assert len(result.text)<512
        return result.text
    for first,second in itertools.product((0,1),repeat=2):
        profile=["wog_skill_text 0"]
        if first:
            profile+=["wog_eagle_eye_i","wog_artifact_boost"]
        if second:
            profile+=["wog_eagle_eye_ii","wog_enhanced_artifacts"]
        for reverse in [False,True]:
            with vm.profile(*(profile[::-1] if reverse else profile)):
                code=first+2*second
                assert label(11,0)==(rows[0] if code else b"Original")
                for level in range(1,4):
                    assert label(11,level)==(rows[3*(code-1)+level] if code else b"Original")
                assert label(56,0,1)==(rows[[0,263,288,312][code]] if code else b"Original")
                for difficulty in range(1,5):
                    units=[0,1000,500,250,100][difficulty]
                    assert (str(units*100).encode() in label(65,0,1,difficulty))==bool(first)
                assert label(1,3)==b"Original"
    with vm.profile("wog_skill_text 1","wog_estates_ii 63","wog_scouting_ii","wog_espionage 0"):
        for i,base in enumerate([109,115,118,121,131,134,140,143,146,155,161,164,173,176,
                                 185,188,191,194,197,203,209,215,224,227,233,236,245,254]):
            assert label(i,0)==b"Original"
            for j in range(3):
                text=rows[base+j]
                if i==3:
                    text+=rows[127+j]+rows[130]
                if i==13:
                    text+=rows[182+j].replace(b"%Y"+str(27-j).encode(),str(63//(4>>j)).encode())
                assert label(i,j+1)==text,(i,j)


def charter(vm,ref,rng,cases):
    script=ref.script("wog_map_rules")
    before,after=[list(map(int,re.search(r"VR\("+key+r"\[0\]\):C([\d/]+);",script)[1].split("/")))
                  for key in ["monsToUpgrade","monsIntoUpgrade"]]
    upgrades=dict(zip(before,after))
    ambush=set(map(int,re.findall(r"^!\?OB(\d+);",script,re.M)))
    all_rules=2**21-1
    for setting in (all_rules,2**21,2**22,2**22+3,2**22+2**20,2**22+2**19):
        with vm.profile(f"wog_map_rules {setting}"):
            for i in range(max(4,cases//8)):
                e=records["MapCharter"](i%2,(i//2)%2,-1,-1)
                e.draw[:]=[rng.randrange(65536),rng.randrange(65536)]
                r=vm.send("MapCharter",e)
                pool=(setting&all_rules) or all_rules
                if e.conflux: pool &= ~(1<<19)
                if not e.banner: pool &= ~(1<<20)
                assert not r.mask&~pool
                if setting & 2**22:
                    assert r.mask.bit_count()==min(2,pool.bit_count())
                elif setting & 2**21:
                    assert r.prompt and not r.mask
                else:
                    assert r.mask==pool
                e.selected=r.mask
                e.toggle=i%21
                toggled=vm.send("MapCharter",e).mask
                assert toggled==r.mask^(int(r.eligible[i%21])<<e.toggle)
    with vm.profile("wog_map_rules"):
        for i in range(cases):
            mask=rng.randrange(2**21)
            unit=i%197
            e=records["RuleCompany"](mask,unit,rng.choice([1,24,25,96200,99999,100000,2147483647]),
                                     rng.randrange(7),i%2)
            r=vm.send("RuleCompany",e,unit=e.creature,quantity=e.count,companion=-1)
            assert r.unit==(upgrades.get(unit,unit) if mask&16384 else unit)
            increase=min(e.count//25,max(0,100000-e.count))
            assert r.quantity==e.count+(increase if mask&32 else 0)
            extra=(unit not in (140,142,112,127) and e.level>0 and mask&64)
            assert (r.companion,r.stock)==(((112 if e.neutral else 140),12) if extra else (-1,0))
            c=records["RuleCreature"](mask,unit,rng.randint(1,21),21,i%2,i%3==0,rng.randint(1,1000))
            r=vm.send("RuleCreature",c,health=c.health,speed=c.speed)
            ok=unit not in [122,124,126,128] and not 145<=unit<=149 and not 174<=unit<=191
            assert r.health==(c.health*3//2 if ok and mask&262144 and c.shooting else c.health)
            assert r.speed==(24-c.speed if ok and mask&2 else c.speed)
            assert r.ground==bool(ok and mask&1 and c.flying)
            assert r.doubleStrike==bool(ok and mask&16) and r.breath==bool(ok and mask&131072)
        for obj in range(120):
            for draw,human in ((0,0),(0,1),(16,0),(16,1),(1,1)):
                e=records["RuleVisit"](obj,obj%2,human,5,3,draw)
                r=vm.send("RuleVisit",e,enemy=-1)
                hit=obj in ambush and (draw==0 or human and draw==16)
                assert r.count==(80 if hit else 0) and r.gold==(1100 if hit and not e.water else 0)


def map_options(vm,ref,rng,cases):
    script=ref.script("wog_spell_bans")
    constants={key:int(value) for key,value in
               re.findall(r"!#DC\((\w+)\)\s*=\s*(-?\d+);",ref.script("ids"))}
    def spell_list(name):
        text=script.split("!!SN:V("+name+")/0/")[1].split(";")[0]
        return [constants[k] for k in re.findall(r"\((SPELL_\w+)\)",text)]
    selected,alternate=map(spell_list,("bannedSpells","replacingSpells"))
    assert len(selected)==len(alternate)==11
    upgrades={constants[k]:constants[v] for k,v in
              re.findall(r"^!!MA:U\((MON_\w+)\)/\((MON_\w+)\);",script,re.M)}
    fort={constants[k]:constants[v] for k,v in
          re.findall(r" U\((MON_\w+)\)/\((MON_\w+)\);",script)}
    assert len(upgrades)==21 and len(fort)==4
    for bit in range(16):
        with vm.profile(f"wog_spell_bans {1<<bit}",f"wog_artifact_bans {1<<bit}"):
            r=vm.send("MapOptions",records["MapOptions"](1,1,1))
            bans=[i for i in range(70) if r.spells[i]]
            assert bans==([selected[bit]] if bit<11 else [])
            for spell in bans:
                assert r.substitute[spell]==alternate[bit]
            for i,flag in enumerate(("guild","shrines","scholars","scrolls","starting"),11):
                assert bool(getattr(r,flag))==(i==bit)
            assert r.artifacts[[90,72,87,89,86,88,124,123,83,126,93,71,125,141,142,143][bit]]==1
    with vm.profile("wog_extended_upgrades","wog_universal_upgrades","wog_neutral_towns 266",
                    "wog_build_twice","wog_hidden_skills","wog_buy_all"):
        for u in range(197):
            e=records["HillFort"](creature=u)
            assert vm.send("HillFort",e,upgrade=-1).upgrade==upgrades.get(u,fort.get(u,-1))
            t=records["TownUpgrade"](creature=u,upgrade=-1,upgradedDwelling=1)
            assert vm.send("TownUpgrade",t,target=-1).target==upgrades.get(u,-1)
        for i in range(cases):
            e=records["TownSelection"](i%9,rng.randrange(65536))
            e.tiers[:]=[rng.randint(-1,7) for _ in range(7)]
            e.roll[:]=[rng.randint(0,1) for _ in range(7)]
            r=vm.send("TownSelection",e,faction=-1)
            eligible=[1,3,8]
            if e.faction in eligible:
                assert r.faction==-1
            else:
                assert r.faction==eligible[e.draw%3] and r.guild==5
                for j,tier in enumerate(e.tiers):
                    if 0<=tier<7: assert r.line[j]==tier+e.roll[j]*7
            c=records["Construction"](i%3,i%5,i%2)
            c.prices[:]=[rng.randrange(10001) for _ in range(7)]
            r=vm.send("Construction",c)
            assert bool(r.allowSecond)==(c.built==0)
            for price,refund in zip(c.prices,r.refund):
                assert refund==(price*(c.difficulty+1)//5 if c.built==1 and c.ai else 0)
            s=records["SkillOrder"](i%2,(i//2)%2,i%29)
            seq=rng.sample(range(28),s.count)
            s.sequence[:]=seq+[-1]*(28-s.count)
            initial=records["SkillOrderResult"]()
            initial.sequence[:]=s.sequence[:]
            r=vm.send("SkillOrder",s,initial)
            if s.shift and len(seq)>1:
                last=min(len(seq),8)-1
                seq.insert(0,seq.pop(last))
            elif s.control and len(seq)>8:
                seq=seq[8:]+seq[:8]
            else: assert r.display
            assert r.sequence[:s.count]==seq
            order=records["BulkOrder"]()
            order.funds[:]=[rng.randrange(90) for _ in range(8)]
            slots=set()
            for stack in order.troops:
                stack.unit=rng.randrange(-1,11)
                stack.count=rng.randint(1,100) if stack.unit>=0 else 0
                if stack.count: slots.add(stack.unit)
            for unit,line in enumerate(order.lines):
                line.unit=unit
                line.stock=rng.randrange(22)
                line.cost[:]=[rng.randrange(6) if rng.random()<0.3 else 0 for _ in range(8)]
            plan=vm.send("BulkOrder",order)
            remaining=list(order.funds)
            for tier in reversed(range(7)):
                line=order.lines[tier]
                n=0
                if tier in slots or len(slots)<7:
                    while n<line.stock and all(a>=b for a,b in zip(remaining,line.cost)):
                        n+=1
                        slots.add(tier)
                        remaining=[a-b for a,b in zip(remaining,line.cost)]
                assert n==plan.purchase[tier] and len(slots)<=7


def neutral_units(vm,ref,rng,cases):
    script=ref.script("wog_neutral_units")
    difficulty=ref.script("difficulty_neutrals")
    sizes=[int(x) for x in re.findall(r"^!!VRy6[1-8]:S(\d+);",script,re.M)]
    assert sizes==[20,18,15,12,8,6,5,3]
    powers={int(unit):(int(spell),int(mastery)) for unit,spell,mastery in
            re.findall(r"BMx1&y1=(\d+)/y3>0:M(\d+)/100/(\d+);",script)}
    assert len(powers)==19 and "Dif_Mod_Static_Boost" in difficulty
    for setting in (-1,1,3,6,6+8+16+32+64+128*5):
        mod="wog_neutral_units" if setting==-1 else f"difficulty_neutrals {setting}"
        with vm.profile(mod):
            bound=max(197,cases//3)
            for i in range(bound):
                unit=i%197
                d=rng.randint(1,475)
                e=records["GuardForce"](day=d,difficulty=i%5,heroLevel=4,object=54,
                        side=1,human=1,neutral=1,unit=unit,tier=i%7,faction=i%9,
                        health=rng.randint(1,510),living=i%2,shooter=(i//2)%2)
                r=vm.send("GuardForce",e,health=e.health,extra=-1)
                if 174<=unit<=191: continue
                if setting<0:
                    assert (r.extra,r.mastery)==powers.get(unit,(-1,0))
                    assert r.bless==e.living and r.precision==e.shooter
                    assert r.attack==r.defense==d//4+1
                    assert r.health==e.health+e.health//15*(1+d//4)
                    assert r.rank==min(10,4+e.difficulty,(d-1)//[14,7,5,4,3][e.difficulty]//(e.tier//2+1))
                    assert r.mind==(e.tier==6) and r.fire==(unit==153 or e.tier==6 and e.faction==3)
                else:
                    level=setting&7
                    delta=1+d//[0,42,28,21,14,10,3][level]
                    extra=(setting>>7)&15
                    assert r.health==e.health*(100+delta*5)//100*(100+extra*5)//100
                    assert r.attack==r.defense==delta+extra
                    if level==6: assert r.rank==10
                    assert not r.bless and not r.precision
                e.object=8
                r=vm.send("GuardForce",e,health=e.health,extra=-1)
                assert not r.rank and r.health==e.health and not r.attack
                e=records["WildStack"](unit,i%7,i%2,i%5==1,rng.randint(1,4095),i%11,rng.randrange(65536))
                r=vm.send("WildStack",e,count=e.count,mood=e.mood)
                if e.locked or e.count>=3800 or not e.mood:
                    assert r.count==e.count
                elif setting<0:
                    assert r.count==e.count+sizes[7 if e.tier==6 and e.strong else e.tier]+e.roll%5
                else:
                    assert r.count>e.count
                if setting>=0 and setting&8 and e.mood:
                    assert e.mood<=r.mood<=min(10,e.mood+3)
            e=records["Replenish"](empty=1,kind=1,enhanced=1,expanded=1)
            for day in range(1,29):
                r=vm.send("Replenish",e)
                e.timer=r.timer
                assert r.reset==(day==28) and r.timer==28-day
            assert [(t.unit,t.count) for t in r.guards[:6]]==[(134,3),(135,2),(133,2),(132,1),(154,4),(196,1)]
            assert r.loot==70000 and r.quality==4 and r.artifacts==7
            for week in range(1,33):
                e=records["GuardGrowth"](kind=3,week=week,commander=183,expanded=1,troops=week)
                for i in range(7):
                    e.guards[i].unit=0 if i==0 else -1
                    e.guards[i].count=week if i==0 else 0
                    e.rewards[i]=rng.randint(0,35)
                out=records["GuardGrowthResult"](troops=e.troops)
                out.guards[:]=e.guards[:]
                out.rewards[:]=e.rewards[:]
                r=vm.send("GuardGrowth",e,out)
                percent=10 if setting<0 else [10,13,15,20,25,30,30][setting&7]
                assert r.guards[0].count==week+max(1,week*percent//100)
                assert r.guards[6].unit==183 and r.guards[6].count==1
                assert r.troops==week+(week%3==0)
                for a,b in zip(e.rewards,r.rewards):
                    assert b==a+max(a//10,int(week%3==0 and a>0))


def neutral_replacements(vm, script):
    """Compare every FU681 branch with the exact 2.306 FU682 calls."""
    # Read just the tier, roll and type comparisons used by this table.
    # Fail on a new condition instead of silently omitting that row.
    table = script.split("!?FU681;", 1)[1].split("!?FU682;", 1)[0]
    assert "!!VRx1&v957<80::2;" in table and "!!VRy1:S0 R2;" in table
    assert "!!FU&(random)>=50:E;" in script
    assert "!!VRy1&x2=1::2;" in script and "!!VRy1&x2=2::4;" in script
    assert "!!VRy1&y1<1:S1;" in script
    tests = {"=": int.__eq__, "<": int.__lt__, "<=": int.__le__, ">=": int.__ge__}
    rules = []
    for line in table.splitlines():
        if not line.startswith("!!FU682&"):
            continue
        conditions, result = line.split(";", 1)[0][8:].split(":P")
        checks = []
        for term in conditions.split("/"):
            name, op, number = re.fullmatch(r"(v955|v956|x1|x3|y1)(>=|<=|=|<)(\d+)", term).groups()
            checks.append((name, tests[op], int(number)))
        unit, size = map(int, result.split("/"))
        rules.append((checks, unit, (1, 2, 4)[size]))
    assert len(rules) == table.count("!!FU682&") and len(rules) > 20

    def compare(source, level, width, percentile, extra, count=101, locked=0, mood=5):
        e = records["WorldChange"](object=54, width=width, subtype=source, count=count,
                                    tier=level-1, locked=locked, mood=mood)
        e.draw[0], e.draw[1] = percentile, extra
        expected = (0, 0, 0)
        if percentile < 50 and source <= 144 and mood not in (0, 10) and not (locked and count == 1):
            values = dict(v955=source, v956=level, x1=percentile // 2 if width < 80 else percentile,
                          x3=int(bool(setting & 32)), y1=extra)
            for checks, target, divisor in rules:
                if target != 159 and not setting & 16:
                    continue
                if all(op(values[name], n) for name, op, n in checks):
                    expected = (9, target, max(1, count // divisor))
        got = vm.send("WorldChange", e)
        assert (got.action, got.target, got.count) == expected, (
            source, level, width, percentile, extra, count, locked, mood, setting, expected,
            (got.action, got.target, got.count))

    # Castle levels 1-7, both sides of the map-size threshold and every
    # percentile. The independent switches include the launcher's WoG preset.
    for setting in (16, 32, 127):
        with vm.profile(f"wog_world {setting}"):
            for level, width, draw in itertools.product(range(1, 8), (72, 80, 144), range(100)):
                compare(2 * (level - 1), level, width, draw, 0)
            for original, qty, third in itertools.product(
                    (13, 27, 41, 55, 69, 83, 97, 111, 131, 134, 135, 150, 196),
                    (1, 2, 3, 179, 4095), range(3)):
                compare(original, 7, 144, 0, third, qty, locked=1)
                compare(original, 7, 144, 49, third, qty)
            for disposition in (0, 10):
                compare(69, 7, 144, 0, 2, mood=disposition)


def world_changes(vm,ref,rng,cases):
    script=ref.script("wogify")
    assert "WOG_IFY_InitExpereinceModifiers" in script and "wog.138.lostBottle0" in script
    for tier,(mult,town,base) in enumerate(((0,0,0),(100,10,50),(200,25,100),
                                           (300,50,200),(400,75,300),(500,100,400)),1):
        with vm.profile(f"wog_ai_experience {tier}"):
            for gain in [0,1,100,2147483647]+[rng.randint(0,200000) for _ in range(cases//8)]:
                for city in range(2):
                    event=records["ExperienceRate"](earned=gain,town=city)
                    rate=vm.send("ExperienceRate",event)
                    expected=gain*town//100 if city else (gain+base)*mult//100
                    assert rate.value==min(2147483647,expected)
    config=("wog_ai_experience 7","wog_ai_garrison 25","wog_human_multiplier 175",
            "wog_ai_multiplier 260","wog_ai_base 30")
    for args in (config,config[::-1]):
        with vm.profile(*args):
            rates=vm.send("TrainingRates").rates
            for city,human,value in [(1,0,25),(0,1,175),(0,0,338)]:
                e=records["ExperienceRate"](earned=100,town=city,human=human,rates=rates)
                assert vm.send("ExperienceRate",e).value==value
    neutral_replacements(vm,script)
    with vm.profile("wog_world 511"):
        for i in range(cases):
            e=records["WorldChange"](object=93,level=i%5+1)
            e.draw[1],e.draw[2]=rng.randrange(65536),rng.randrange(65536)
            r=vm.send("WorldChange",e)
            n=e.draw[2]%100
            if e.level>2: assert not r.action
            elif e.draw[1]%2: assert (r.action,r.count)==(8,5+e.draw[2]%6)
            else: assert (r.action,r.count)==(7,2 if n<32 else 3 if n<64 else 4 if n<95 else 0)
        e=records["WorldChange"](object=5,subtype=20,quality=8,trained=1)
        e.available[157]=1
        found=[]
        for i in range(1,33):
            r=vm.send("WorldChange",e,counters=e.counters)
            if r.action:
                assert r.target==157
                found.append(i)
            e.counters=r.counters
        assert found==[8,16]


def cheat_controls(vm,ref,rng,cases):
    script=ref.script("wog_cheat_menu")
    assert "FU22333" in script and "S161700;" in script and "v9003>=3" in script
    names=schema.editCommand.names.split()
    with vm.profile("wog_cheat_menu 0"):
        trigger=records["ScreenInput"](device=1,down=1,widget=1,alt=1)
        for i in range(3):
            r=vm.send("ScreenInput",trigger)
            assert r.consume and r.clicks==(i+1)%3
            assert names[r.entry]==("toggle" if i==2 else "close")
            trigger.clicks=r.clicks
        trigger.widget=39
        assert vm.send("ScreenInput",trigger).action==0
        trigger.cheatMode=1
        for base,name in ((15,"hero"),(39,"hero"),(32,"town")):
            for i in range(5):
                trigger.widget=base+i
                r=vm.send("ScreenInput",trigger)
                assert (r.action,names[r.entry],r.selection)==(4,name,i)
        trigger.screen=2
        for i in range(7):
            trigger.widget=68+i
            r=vm.send("ScreenInput",trigger)
            assert names[r.entry]=="slot" and r.selection==i
        def enter(command,text):
            e=records["EditDialog"](command=names.index(command),slot=-1,index=6 if command=='resources' else -1,choice=-1,
                    answer=text.encode("ascii"))
            return vm.send("EditDialog",e)
        for slot in range(-1,7):
            e=records["EditDialog"](command=names.index("troops"),slot=slot,choice=-1,answer=b"=12")
            r=vm.send("EditDialog",e)
            assert (r.target,r.value)==((b"12",-1) if slot<0 else (b"",12))
        for source,line,target,mode,value in (
                ("troops","45 Silver Pegasi","silver pegasi",0,45),
                ("gear","- Scroll slow","slow",2,0),
                ("skills","advanced Eagle Eye","eagle eye",0,2),
                ("skills","- First Aid","first aid",2,0),
                ("owner","GRAY","gray",0,0)):
            r=enter(source,line)
            assert r.action==3 and (bytes(r.target).decode(),r.mode,r.value)==(target,mode,value)
        for i in range(cases):
            kind=rng.choice(("training","experience","movement","mana","luck","resources"))
            value=rng.randrange(200000)
            mode=rng.randrange(3)
            r=enter(kind,("+","=","-")[mode]+str(value))
            if kind=="training" and value>161700: assert r.action==0
            else: assert (r.action,r.mode,r.value)==(3,mode,value),(kind,value,mode,r.action,r.mode,r.value)
        for count in range(13):
            r=enter("training",f"={count} ranks")
            if count<=10: assert (r.action,names[r.command],r.mode,r.value)==(3,"ranks",1,count)
            else: assert r.action==0
        for line in ("+","x","*","-2.5","9e99","2147483648","=1 level","--1","NaN","9"*94):
            assert not enter("training",line).action


def trainer_controls(vm,ref,rng,cases):
    ladder=ref.script("trainer_helpers")
    breaks=[(int(level),int(xp)) for level,xp in re.findall(
        r"\(lvl\)<=(\d+);\s*!!VR\(exp\):S(\d+);",ladder)]
    assert len(breaks)==7 and breaks[-1][0]==6424
    invalid=set()
    for line in ref.script("trainer").splitlines():
        if "Array_Push" in line and "invalidObjects" in line:
            invalid.update(map(int,re.findall(r"/(\d+)",line)))
    assert 114 in invalid and 205 in invalid
    commands=schema.editCommand.names.split()
    mods=("trainer","trainer_battlefield","trainer_tile_hint 0","wog_cheat_menu")
    def dialog(cmd,answer="",index=-1,level=1):
        e=records["EditDialog"](trainer=1,command=commands.index(cmd),index=index,slot=-1,
                                answer=answer.encode(),level=level,choice=-1)
        return vm.send("EditDialog",e)
    for order in (mods,mods[::-1]):
        with vm.profile(*order):
            for screen,button,op in [(0,113,"selectHero"),(0,114,"scanner"),(0,117,"tools"),
                                     (1,113,"terrain"),(1,114,"battle")]:
                e=records["ScreenInput"](screen=screen,down=1,localSide=1,key=button)
                r=vm.send("ScreenInput",e)
                assert r.action==5 and commands[r.entry]==op
                e.down=0
                assert not vm.send("ScreenInput",e).action
            for tool in range(10):
                e=records["ScreenInput"](screen=0,down=1,scanner=1,alt=1,widget=0,device=1,tool=tool)
                r=vm.send("ScreenInput",e)
                assert (r.action,commands[r.entry],r.selection)==(5,"map",tool)
            pages=[dialog("terrain",index=i) for i in (-1,-2)]
            assert set(r.ids[i] for r in pages for i in range(8) if r.labels[i] and r.ids[i]>0)==set(range(1,10))
            for i in range(1,10):
                r=dialog("terrain",index=i)
                assert r.action==3 and r.index==i
            for i in range(232):
                r=dialog("map",str(i)+" 2",4)
                assert (r.action==3)==(i not in invalid|{0,34})
            for level,xp in breaks:
                r=dialog("experience",f"={level} levels")
                assert (r.level,r.amount)==(level,xp)
            for i in range(cases//2):
                previous=rng.randint(1,6424)
                new=rng.randint(1,6450)
                all_steps=[(74,1508362195)]+breaks
                r=dialog("experience",f"={new} levels",level=previous)
                if new<=74: assert r.level==new
                elif previous>new:
                    assert (r.level,r.amount)==max(pair for pair in all_steps if pair[0]<=new)
                else:
                    assert (r.level,r.amount)==min((pair for pair in all_steps if pair[0]>=new),default=breaks[-1])
                month,week,day=rng.randrange(90000),rng.randrange(9),rng.randrange(12)
                r=dialog("day",f"{month}/{week}; {day}")
                assert (r.month,r.week,r.day)==(max(1,min(month,65535)),max(1,min(week,4)),max(1,min(day,7)))
            city=records["TileHint"](x=17,y=2,z=1,object=98,subtype=7,hero=-1,city=12,active=1)
            assert vm.send("TileHint",city).suffix==b"  (17, 2, 1)  98/7 [12]"
            city.active=-1
            assert not vm.send("TileHint",city).suffix


def formations(vm, ref, rng, cases):
    assert "mix_SplitConfigToStackCount" in ref.script("mixed_neutrals")
    with vm.profile("mixed_neutrals", "mix_view 2"):
        for i in range(min(cases, 80)):
            e = records["MixSeed"](0, rng.randint(1, 4095), 1, 3, 0, i, preset=i%5)
            for unit in range(28):
                e.faction[unit], e.tier[unit], e.fight[unit] = unit//14, unit%14//2, 80+unit*15
            init = records["MixSeedResult"]()
            for row in init.slots:
                row.unit = -1
            r = vm.send("MixSeed", e, init)
            assert all(row.unit in (-1, 0, 1, 2, 3, 14, 15, 16, 17) for row in r.slots)
            place = records["MixArmy"](0, e.count, e.fight[0], r.scale, i, r.slots)
            place.values[:] = [e.fight[s.unit] if s.unit>=0 else 0 for s in r.slots]
            formed = vm.send("MixArmy", place)
            assert sum(formed.counts) > 0
            power = sum(e.fight[u]*n for u,n in zip(formed.units, formed.counts)) + formed.reserve
            assert 0 <= e.count*e.fight[0] - power <= 1, (i, power, e.count)


def officer_classes(vm, ref, rng, cases):
    # Check_Com_Masteries and ACM_Com_Kill_Counter_Fkt use separate caps for
    # mastery and progression. In particular, the helm extends only the latter.
    with vm.profile("wog_commanders", "advanced_classes"):
        e = records["OfficerCareer"](answer=-1)
        h,n=e.leader,e.npc
        h.human,n.status=1,1
        n.equipment[:]=[-1]*6
        e.advance=1
        r=vm.send("OfficerCareer",e)
        assert r.kills==1 and sum(r.candidates)==7 and not r.candidates[8]
        h.career.skills[12]=1
        e.unlock=1
        r=vm.send("OfficerCareer",e)
        assert sum(r.candidates)==9
        e.answer=8
        assert vm.send("OfficerCareer",e).path==8
        h.commander,h.kills,n.level,e.answer=8,29,6,-1
        r=vm.send("OfficerCareer",e)
        assert r.kills==30 and [i for i,x in enumerate(r.candidates) if x]==[18,19,28]
        for x in (5,7,3,1,6,4,2,8,9):
            e.guess=x
            r=vm.send("OfficerCareer",e)
            e.riddle=r.riddle
        assert r.unlock==3 and r.candidates[29]
        e.guess,e.unlock,e.answer=0,3,29
        assert vm.send("OfficerCareer",e).maximum==9999
        e.answer=-1
        for k in (100,101):
            h.commander,h.kills,e.roll=29,k,5
            r=vm.send("OfficerCareer",e)
            assert r.ancient[5]==(2 if k==100 else 4) and r.kills==k+1 and r.master
        for _ in range(cases):
            n.level=rng.randrange(75)
            limit=3*(n.level+1)+17
            n.equipment[0]=rng.choice((149,-1))
            h.hero=rng.choice((4,26,128))
            h.kills=rng.choice((limit//2,limit//2-1,limit-1,limit,limit+15,limit+30))
            h.commander=1
            r=vm.send("OfficerCareer",e)
            cap=limit+30*(n.equipment[0]==149)+(n.level+1)*(h.hero==128)
            assert r.kills==h.kills+(h.kills<cap) and r.maximum==cap and r.master==(r.kills>limit//2)
            assert r.traits[2]==120+3*(r.kills//4)+10*(h.hero in (4,128))
        for path in (14,24):
            request=records["OfficerStudy"](path=path,choice=1,kills=49,gold=20000)
            request.levels[:]=[5]*70
            assert vm.send("OfficerStudy",request,selected=-1).selected==-1
            request.kills=50
            r=vm.send("OfficerStudy",request,selected=-1)
            assert r.cost==20000 and r.selected==(11 if path==14 else 27)
            request.owned[r.selected]=1
            request.gold=0
            assert vm.send("OfficerStudy",request,selected=-1).cost==0


def engineering(vm, ref, rng, cases):
    # The upstream language loader tolerates trailing and missing commas.
    source=(ref.root / "Mods/Advanced Classes Mod/Lang/war_machines_upgrades.json").read_text("utf-8-sig")
    source=re.sub(r'([}\]"])\s*\n\s*("[\w ]+"\s*:|\{|\[)', r'\1,\n\2', source)
    data=json.loads(re.sub(r',\s*([}\]])',r'\1',source),strict=False)["AC_Warmachine"]["upgrades"]
    assert len(data)==24
    with vm.profile("advanced_classes"):
        for key,row in data.items():
            n=int(key)
            for value,level in row["levels"].items():
                e=records["Improvement"](page=n//3, choice=n%3)
                e.plan.levels[n]=int(value)-1
                e.present[:]=[1,1,1]
                e.funds[:]=level["resources"][:7]
                for skill in level["skills"]:
                    if skill["id"]>=0:
                        e.leader.career.skills[skill["id"]]=skill["level"]
                r=vm.send("Improvement",e)
                assert r.buy and list(r.cost)==level["resources"][:7] and r.levels[n]==int(value),(n,value,r.prompt)
                e.funds[6]-=1
                assert not vm.send("Improvement",e).buy
                if int(value)==3:
                    e.funds[6]+=1
                    e.plan.levels[n//12*12+(n+1)%12]=3
                    assert not vm.send("Improvement",e).buy
        for _ in range(cases):
            e=records["BattleTraining"]()
            h=e.leader
            h.hero=rng.choice((0,6,54,97))
            h.level=rng.randint(1,100)
            h.career.skills[20]=rng.randint(0,5)
            h.worn[142]=rng.randrange(2)
            e.plan.levels[1]=rng.randrange(4)
            r=vm.send("BattleTraining",e)
            shots=1+max(0,h.career.skills[20]-2)+h.worn[142]+e.plan.levels[1]
            if h.hero in (6,54,97):
                shots+=1+h.level//20
            expected=100+15*h.worn[142]+10*(e.plan.levels[1]==3)-5*shots
            assert r.shots==shots and r.machines.efficiency==expected


def ensembles(vm, ref, rng, cases):
    # The source grants a delta on equip, then reverses it on the threshold
    # crossing in the opposite direction. Reorder slots, including duplicates.
    groups=[([41,42,43,44,39,40],{3:(0,0,3,3),4:(4,1,1,1),5:(1,4,1,1),6:(2,2,2,2)}),
            ([7,16,100,28,21],{3:(2,2,0,0),4:(1,1,1,1),5:(2,2,2,2)}),
            ([86,87,88,89],{2:(0,0,3,3),3:(0,0,5,0)}),
            ([10,15,19,27],{2:(0,0,0,2),3:(2,2,2,2),4:(3,3,3,3)})]
    with vm.profile("advanced_classes"):
        for _ in range(max(4,cases//4)):
            pieces,bonus=rng.choice(groups)
            equipped=[]
            order=pieces+[rng.choice(pieces)]
            rng.shuffle(order)
            removed=order[:]
            rng.shuffle(removed)
            totals=[0]*4
            for adding,items in ((1,order),(0,removed)):
                for item in items:
                    if not adding:
                        equipped.remove(item)
                    e=records["Ensemble"](item=item,equip=adding)
                    for other in equipped:
                        e.worn[other]=1
                    expected=bonus.get(1+len(set(equipped)),(0,)*4) if item not in equipped else (0,)*4
                    r=vm.send("Ensemble",e)
                    assert list(r.stats)==[n if adding else -n for n in expected]
                    totals=[a+b for a,b in zip(totals,r.stats)]
                    if adding:
                        equipped.append(item)
            assert totals==[0]*4
        e=records["Ensemble"](item=41,inspect=1)
        r=vm.send("Ensemble",e)
        assert sorted(r.pieces)==sorted(groups[0][0]) and b"Dragon" in r.text
        e=records["RelicReward"]()
        h=e.leader
        h.human,h.level,h.career.level,h.career.path=1,20,4,1
        e.roll[0]=97
        assert vm.send("RelicReward",e).relic==-1
        e.roll[0]=98
        for item in (161,162,169):
            assert vm.send("RelicReward",e).relic==item
            h.worn[item]=1
            e.claimed|=1<<(item-161)
        r=vm.send("RelicReward",e)
        assert r.relic==-1 and r.victories[0]==1
        h.victories[0]=20
        assert vm.send("RelicReward",e).victories[0]==20
        for i in (45,46,47,48):
            h.worn[i]=1
        e.roll[1]=97
        assert vm.send("RelicReward",e).relic==163


def exploration(vm, ref, rng, cases):
    with vm.profile("advanced_classes"):
        for rank,limit in enumerate((925,875,825,725,650),1):
            e=records["ScoutStep"](rank=rank,human=1,level=22,localTroop=-1)
            e.worn[0]=1
            e.mithril=1
            e.roll[0]=1
            e.roll[1]=5
            e.wisdom=4
            for event in range(1,19):
                e.seed=limit+event
                r=vm.send("ScoutStep",e,resource=-1,unit=-1)
                if event==1: assert r.mana==11
                if event==2: assert r.gold==905
                if event==3: assert r.quantity==2
                if event==4: assert r.quantity==8
                if event in (5,17): assert r.event==1
                if event==6: assert r.morale
                if event==7: assert r.luck
                if event==8: assert r.experience==6602
                if event==9: assert r.movement==400
                if event==10: assert r.radius==10+3*min(rank,3)
                if event in (11,12,13): assert r.event==2
                if event==14: assert r.resource==7 and r.quantity==1
                if event==15: assert r.event==4 and r.quality==2
                if event==16: assert r.event==5 and r.maximum==4
                if event==18: assert r.event==0
        e.worn[52]=e.worn[53]=1
        assert vm.send("ScoutStep",e).reward==6
        e=records["WeeklyGear"](path=4,career=5,victories=40)
        for tier,unit in enumerate(e.troops):
            unit.unit,unit.level,unit.count=tier*2,tier,10000
        assert list(vm.send("WeeklyGear",e).extra)==[25,15,10,8,6,4,1]
        for i in (164,166,167):
            e.worn[i]=1
        assert list(vm.send("WeeklyGear",e).extra)==[40,25,18,14,10,8,2]
        e=records["Improvement"](levelUp=1)
        e.leader.human=1
        for item in (49,50,51,108): e.leader.worn[item]=1
        e.roll[:5]=[49,5,1,25,3]
        r=vm.send("Improvement",e)
        assert r.primary==4 and r.levels[6]==1
        e.plan.levels[6]=2
        e.roll[3]=26
        r=vm.send("Improvement",e)
        assert r.primary==0 and r.levels[6]==2


def spell_practice(vm, ref, rng, cases):
    root=ref.root / "Mods/Advanced Classes Mod"
    raw=(root/"Help and Readme Files/sptraits/sptraits currently used by ACM.txt").read_bytes()
    sheets=[row.split(b"\t") for row in raw.splitlines() if row.count(b"\t")>=28]
    table=[row for row in sheets if row[2].isdigit()][:70]
    assert len(table)==70
    with vm.profile("advanced_classes 9"):
        for i,row in enumerate(table):
            effect=vm.send("Spell",records["Spell"](id=i))
            assert effect.level==int(row[2])
            assert effect.schools==sum(1<<j for j,x in enumerate(reversed(row[3:7])) if x.strip()==b"x")
            assert [*effect.cost,effect.power,*effect.effect,*effect.probability,*effect.value]==[
                int(x.strip() or b"0") for x in row[7:29]]
        script=(root/"Data/s/advanced classes skills.erm").read_bytes().decode("utf-8-sig",errors="replace")
        source="\n".join(script.splitlines()[33625:34239])
        seen=0
        for match in re.finditer(r"!!if&y2=(\d+).*?SpellTrainerHero%Y99_Spell(\d+)\^/\?y1;(.*?)!!SN:W\^Hero%Y99_",source,re.S):
            spell,key=int(match[1]),int(match[2])
            if spell in (24,25): continue
            goals=sorted(set(map(int,re.findall(r"\by1=(\d+)",match[3]))))
            assert goals
            e=records["SpellLesson"](spell=spell,quota=2,chance=100)
            e.leader.human=1
            query=records["Grimoire"](strength=100,area=108)
            for rank in [0,len(goals)//2,len(goals)-1]:
                limit=goals[rank]
                e.progress,e.upgrade=limit-1,rank
                query.progress[key],query.upgrade[key]=e.progress,rank
                book=vm.send("Grimoire",query)
                assert book.strength==75 and book.track[spell]==key and book.limit[spell]==limit,(spell,key,limit)
                r=vm.send("SpellLesson",e)
                assert (r.progress,r.upgrade,r.spent)==(limit,rank+1,1),(spell,rank)
            seen+=1
        assert seen==32,seen
        for _ in range(cases):
            e=records["SpellLesson"](spell=rng.randint(15,26),quota=2,chance=100,hit=1)
            e.leader.human,e.leader.level=1,rng.randint(1,45)
            e.tier,e.slain,e.spent=rng.randint(0,6),rng.randint(0,1),rng.randint(0,2)
            e.leader.worn[139]=rng.randrange(2)
            e.leader.career.skills[15]=rng.randint(0,5)
            e.upgrade=rng.randint(0,60)
            e.roll[:]=[rng.randint(0,65535) for i in range(4)]
            limit=e.leader.level+5*e.leader.worn[139]
            valid=(e.slain or e.spell in (19,24,25,26)) and e.spent<2
            if e.spell==19: valid=valid and e.roll[1]%4==3 and e.leader.career.skills[15]>0
            if e.spell==18: valid=valid and e.tier>2
            if e.spell in (22,23): valid=valid and e.tier>0
            valid=valid and e.roll[2]%11>e.upgrade-limit
            r=vm.send("SpellLesson",e)
            assert r.upgrade==e.upgrade+valid*(1+e.leader.worn[139])
            assert r.spent==e.spent+valid


def specialists(vm, ref, rng, cases):
    path=ref.root / "Mods/Advanced Classes Mod/Data/s/advanced classes skills.erm"
    lines=path.read_text("utf-8-sig",errors="replace").splitlines()
    source="\n".join(s for s in lines[28959:29554] if s.startswith("!#"))
    with vm.profile("advanced_classes"):
        found=0
        for match in re.finditer(r"!#HE(\d+)(?:&y1=0)?:X(\d+)/(\d+);",source):
            hero,kind,goal=map(int,match.groups())
            result=vm.send("Champion",records["Champion"](hero=hero))
            assert (result.kind,result.target)==(kind,goal) and result.title and result.detail
            found+=1
        assert found==41
        for hero,skill,rank in re.findall(r"!#HE(\d+)(?:&y1=0)?:S(\d+)/(\d+);",source):
            r=vm.send("HeroStart",records["HeroStart"](hero=int(hero)))
            assert r.skill[int(skill)]==int(rank),(hero,skill,rank)
        source="\n".join(lines[27720:27778])
        checks=re.findall(r"!!VRy4&y12=(\d+)::(\d+);",source)
        assert len(checks)==13,len(checks)
        for spell,divisor in checks:
            spell,divisor=int(spell),int(divisor)
            e=records["SpellContinuation"](spell=10)
            e.leader.spellSpecialty=spell
            e.known[spell]=e.known[10]=1
            for level in (1,divisor-1,divisor,2*divisor,50):
                e.leader.level=level
                for e.expert in (0,1,level//divisor):
                    r=vm.send("SpellContinuation",e)
                    assert sum(r.allowed)==r.allowed[spell]==int(e.expert<level//divisor)
        for _ in range(cases):
            e=records["CreatureSpecialty"](creature=5,level=rng.randint(1,100),tier=rng.randint(0,6),
                health=rng.randint(1,2000),attack=rng.randrange(50),defense=rng.randrange(50))
            r=vm.send("CreatureSpecialty",e)
            assert r.health==e.health*(9+e.level)//100
            assert r.damage==e.level//[16,15,13,12,10,7,5][e.tier]
            for stat in ("attack","defense"):
                assert getattr(r,stat)==getattr(e,stat)*e.level//(20*(e.tier+1))+e.level//7+2


def magic_weeks(vm, ref, rng, cases):
    # The 2.306 OnEveryDay handler runs on a human's first Monday after
    # day one. Extract its alternate draws and substitutions using the
    # options actually enabled at the top of the original script.
    source = next(p for p in ref.sources("advanced_classes") if p.name == "advanced classes skills.erm")
    script = source.read_bytes().decode("latin1")
    trigger = "!?FU(OnEveryDay)&i^timerOnce^=1/i^timerDay^>1/i^timerWeekDay^=1/i^timerIsAi^=0;"
    block = script.split("!!SN:W^Magic_Week_Number^/y1;", 1)[0].rsplit(trigger, 1)
    assert len(block) == 2 and "!!VRy1:S0R46;" in block[1]
    assert "!#SN:W^Critical_Sorcery_Mod^/1;" in script
    assert "!#SN:W^Reworked_Magic_Specialists_Mod^/1;" in script
    regular, options = block[1].split("!!SN:W^Critical_Sorcery_Mod^/?y10;", 1)
    alternates = {int(n) for n in re.findall(r"!!VRy1&y1=(\d+):S\1 R1;", regular)}
    replace = {int(n): int(to) for n, to in re.findall(r"!!VRy1&y1=(\d+):S(\d+);", regular)}
    specialist = options.split("!!SN:W^Reworked_Magic_Specialists_Mod^/?y10;", 1)[1]
    disabled = re.search(r"!!VRy1\|([y\d=/]+):S0;", specialist).group(1)
    replace.update((int(n), 0) for n in re.findall(r"y1=(\d+)", disabled))
    assert len(alternates) == len(replace) == 7
    with vm.profile("advanced_classes"):
        for n in range(47):
            for alternate in (0,1):
                forecast=vm.send("MagicWeek",records["MagicWeek"](roll=n,alternate=alternate))
                w=n+int(alternate and n in alternates)
                actual=replace.get(w,w)
                assert forecast.week==actual and forecast.text
                e=records["Grimoire"](week=actual,area=108,strength=40)
                e.leader.level=30
                r=vm.send("Grimoire",e)
                assert r.strength==(60 if actual==46 else 40)
                assert r.startSpell=={31:41,32:43,33:46}.get(w,0)
                assert r.manaBonus==10*(actual==44)
                if w in (9,13,15):
                    assert r.schoolFactor[15]=={9:200,13:300,15:500}[w] and r.schoolFactor[16]==100
        for w,spell in [(37,21),(38,16),(39,18),(40,17)]:
            e=records["SpellContinuation"](week=w,spell=spell)
            e.known[spell]=1
            for n in (0,24,25,99):
                e.weekRoll=n
                assert vm.send("SpellContinuation",e).allowed[spell]==(n<25)
        for w in (34,41):
            e=records["SpellContinuation"](week=w,spell=15)
            e.known[15]=1
            for n in (0,1,2):
                e.weekBonus=n
                assert vm.send("SpellContinuation",e).allowed[15]==(n<(1 if w==34 else 2))


def school_effects(vm, ref, rng, cases):
    with vm.profile("advanced_classes"):
        for rank in (3,4,5):
            e=records["Grimoire"](strength=40,area=108)
            e.leader.level=20
            e.leader.primary[2]=30
            for i in range(14,18): e.leader.career.skills[i]=rank
            rules=vm.send("Grimoire",e).effects
            if rank==3:
                assert not any(rules.values)
                continue
            assert rules.values[27]==40*(10 if rank==4 else 15)
            assert rules.values[65]==(25 if rank==4 else 35)
            for spell in (16,20,18,23,21,22,17,19,57):
                r=vm.send("SpellImpact",records["SpellImpact"](spell=spell,mastery=rules.values[spell],damage=137))
                assert r.damage==137
                assert r.frost==(rank-3)*(spell in (16,20))
                assert r.crush==2*(rank-3)*(spell in (18,23))
                assert r.burn==137//(7-rank)*(spell in (21,22))
                assert r.shock==2*(spell in (17,19,57))
        for _ in range(cases):
            e=records["EnchantedBlow"](damage=rng.randint(1,1000000),defenderLife=150,preview=1)
            e.age=rng.randint(0,20)
            e.attack[45]=4
            e.guard[27]=rng.randrange(500)
            r=vm.send("EnchantedBlow",e)
            assert r.damage==max(0,e.damage*(100-min(25,e.age*4))//100-e.guard[27])
            assert not r.steal and not r.splash and not r.slow and not r.avoid


def career_visits(vm, ref, rng, cases):
    with vm.profile("advanced_classes"):
        for attempts, noun in ((0, b"attempts"), (1, b"attempt"), (2, b"attempts")):
            offer=records["TimeMarket"](skill=27,rank=1,gold=1000,attempts=attempts,roll=-1)
            preview=vm.send("TimeMarket",offer)
            assert b"1 in 3" in preview.prompt and preview.cost==0 and preview.rank==1
            assert b"%d %s, %d gold spent." % (attempts,noun,1000*attempts) in preview.prompt
        for rank in range(1,6):
            for roll in (-1,0,1,2):
                for gold in (0,999,1000,1001):
                    e=records["TimeMarket"](skill=27,rank=rank,gold=gold,attempts=42,roll=roll)
                    r=vm.send("TimeMarket",e)
                    paid=gold>=1000 and roll>=0
                    assert r.prompt and r.cost==paid*1000
                    assert r.rank==rank-int(paid and roll==2)
            result=vm.send("CareerRates",records["CareerRates"](rank=rank))
            assert result.aim==result.unity==max(0,rank-2)
        for mask in range(8):
            e=records["BankMedal"]()
            e.leader.level=26
            for i in range(3): e.leader.worn[66+i]=(mask>>i)&1
            r=vm.send("BankMedal",e)
            assert r.gold==(6200 if mask&1 else 0)*(1+(mask==7))
        for _ in range(cases):
            obj=rng.choice([5,12,16,53,54,79,101])
            path=rng.randrange(1,7)
            tier=rng.choice([4,5])
            luck=rng.randrange(101)
            month=rng.randrange(1,30)
            n=rng.randrange(month+1)
            chest=rng.randrange(1,4)
            cost=rng.choice((0, 100, 149, 150, 151, 225, 300))
            e=records["Plunder"](object=obj,month=month,chance=luck,bonus=n,treasure=chest,cost=cost)
            e.career.path=path
            e.career.level=tier
            r=vm.send("Plunder",e,cost=cost)
            active=path in (4,5) and (obj!=54 or (tier==5 and path==4))
            discounted=0 if cost<150 else cost//2
            assert r.cost==(discounted if active and luck<50 else cost)
            bonus=active and luck>=50
            assert r.extra==({12:n,79:n,101:chest}.get(obj,0) if bonus else 0)
            assert r.gold==((n+1)*1000 if obj==16 and bonus else 0)
        e=records["ScreenInput"](screen=0,device=2,widget=3,down=1)
        e.stockChanges[6]=-1999
        e.stockChanges[7]=30
        r=vm.send("ScreenInput",e)
        assert r.consume and b"-1999" in r.notice and b"+30" in r.notice
        for spell in range(9):
            e=records["BattleTraining"]()
            e.leader.career.path=2
            e.leader.career.level=5
            e.leader.level=36
            e.roll[4],e.roll[5],e.roll[6]=3,90,spell
            ordinary=vm.send("BattleTraining",e)
            e.knownDamage[spell]=1
            prophet=vm.send("BattleTraining",e)
            assert prophet.mageProtection==20 and prophet.pierce==25
            assert prophet.sets.spell[15+spell]-ordinary.sets.spell[15+spell]==100
            e.leader.worn[75]=1
            assert vm.send("BattleTraining",e).sets.spell[15+spell]==prophet.sets.spell[15+spell]+40


def difficulty_turns(vm, ref, rng, cases):
    # Difficulty Mod's five AI levels, day-one compensation and payday.
    with vm.profile("difficulty_ai","difficulty_guards","difficulty_neutrals 3"):
        def menu(page,choice,value=-1,ai=-1,guards=-1):
            e=records["DifficultyMenu"](page=page,choice=choice,value=value)
            e.options.day,e.options.ai,e.options.guards=1,ai,guards
            return vm.send("DifficultyMenu",e)
        overview=menu(0,-1)
        assert overview.ai==138 and overview.guards==20979712 and overview.count==7
        assert menu(0,0).page==1 and menu(0,4).page==5 and menu(0,5).apply
        assert menu(1,1).high==511 and menu(1,1,80).ai==(138|(80<<11))
        assert menu(1,4).ai==(138|16)
        assert menu(5,2,16).guards==(8192|(16<<21))
        assert menu(5,3).guards==20979712|(1<<26)
        e=records["RivalTurn"]()
        e.options.day,e.options.ai,e.options.guards=1,16,8
        r=vm.send("RivalTurn",e)
        assert r.opening==135 and list(r.recruits)==[130,100,85] and not r.gold
        for n in range(1,6):
            for day in (1,8,9,10,30,31,32):
                e.options.day,e.options.ai=day,n+32+64+256+(9<<11)+(31<<20)
                r=vm.send("RivalTurn",e)
                k=min(5,n+(day>=31))
                assert r.hell==(day>=20) and r.replaceDoor and r.spells==(day>=9)
                assert r.gold==([0,2000,3000,4000,5000,7000][k] if day>=9 else 0)
                assert r.mana==(5*k if day>=9 else 0)
                assert r.movement==([0,200,300,400,500,700][k] if day>=9 else 0)
                assert r.experience==([0,500,1000,2500,5000,10000][k] if day>=9 else 0)
                assert r.troops[0]==([0,2,3,5,7,7][k] if day>=9 and (k==5 or not day%2) else 0)
                for flip in range(2):
                    event=records["RivalLevel"](options=e.options,flip=flip)
                    event.rolls[0],event.rolls[1],event.rolls[2]=3,1,1
                    gain=vm.send("RivalLevel",event).bonus
                    expected=([0,1,1,2,2,3] if flip else [0,0,1,1,2,2])[k] if day>=9 else 0
                    assert sum(gain)==expected and gain[3]==(expected>0)
        for i in range(cases):
            n=rng.randrange(1,21)
            xp=rng.choice([1,99,100,2147483647,rng.randrange(1<<31)])
            e=records["DifficultyExperience"](computer=i&1,experience=xp)
            e.options.guards=n<<21|(i>>1&1)<<26
            actual=vm.send("DifficultyExperience",e)
            expected=xp if i%4==1 else min(2147483647,xp*n//10)
            assert actual.experience==expected
            e=records["RivalRecovery"]()
            e.options.ai=8
            old=rng.randrange(1,90000)
            left=rng.randrange(old+1)
            e.before[0].unit=e.after[0].unit=i%3
            e.before[0].count,e.after[0].count=old,left
            gain=vm.send("RivalRecovery",e).restore[0]
            assert gain==((old-left)//2+1 if left and old>left and i%3!=1 else 0)


def guard_growth(vm, ref, rng, cases):
    with vm.profile("difficulty_guards","difficulty_neutrals 3"):
        for stage in range(1,5):
            for tier,base in enumerate((40000,30000,25000,20000,16000,12000,10000)):
                for weeks in (0,1,3,7,18,32,115):
                    e=records["StackGrowth"](unit=0,tier=tier,count=4000,capDay=8,upgrade=-1,higher=-1,mood=5)
                    e.options.guards=4|((stage-1)<<13)
                    e.options.day=8+weeks*7
                    r=vm.send("StackGrowth",e)
                    size=4000.0
                    for i in range(weeks): size*=1.1
                    assert r.count==4000 and r.capDay==8
                    assert abs(4000+r.extra-min(int(size),base*stage//2))<=1
        for _ in range(cases):
            e=records["StackGrowth"](count=rng.randrange(1,4001),tier=rng.randrange(7),mood=4,roll=rng.randrange(6),
                                     unit=2,upgrade=3,higher=4,canUpgrade=1)
            e.options.guards=rng.randrange(512)
            e.options.day=rng.choice([1,8,15,22])
            r=vm.send("StackGrowth",e)
            n=e.count
            if e.options.day==1:
                if e.options.guards&8: n*=2
            else:
                if e.options.guards&1: n+=n//20
                if e.options.guards&2: n+=n*[10,5,4,3,2,1,1][e.tier]//100
            assert r.count==min(4000,n)
            b=records["BankGrowth"]()
            b.options.guards=512
            for i in range(7): b.tiers[i]=rng.randrange(-1,8)
            answer=vm.send("BankGrowth",b)
            expected=[40,35,30,25,20,15,10,8]
            tiers=[t for t in b.tiers if t>=0]
            assert sum(answer.extra)==sum(expected[t] for t in tiers)//max(1,len(tiers))
            assert all(t>=0 or n==0 for t,n in zip(b.tiers,answer.extra))
    with vm.profile("difficulty_guards","mixed_neutrals"):
        e=records["StackGrowth"](unit=2,tier=1,count=4000,capDay=1,upgrade=3,higher=4,mood=6)
        e.options.day,e.options.guards=29,4
        assert vm.send("StackGrowth",e).extra==0


def guard_battles(vm, ref, rng, cases):
    with vm.profile("difficulty_ai","difficulty_guards","difficulty_neutrals 2"):
        p=records["EncounterPlan"](object=54,human=True,free=True,neutral=True,health=90000,attack=18,defense=14)
        p.options.day,p.options.guards=29,128
        for level,sides in [(9,100),(10,100),(15,100),(16,86),(26,83),(36,79),(46,76)]:
            p.level=level
            count=0
            for n in range(sides):
                p.roll[4]=n
                p.roll[5]=rng.randrange(65536)
                r=vm.send("EncounterPlan",p)
                if r.commander>=0:
                    count+=1
                    assert r.commander==183+p.roll[5]%9
                    assert (r.stats.attack,r.stats.defense,r.stats.hp)==(41,33,5000+100*level+275)
            assert count==(11 if level>=10 else 0)
        p.roll[4]=0
        for p.object in (16,24,25,84,85):
            assert vm.send("EncounterPlan",p).commander==-1
        e=records["GuardTraining"](unit=1,shots=20,neutral=True,ranked=True)
        e.options.day,e.options.guards=14,1<<18
        e.stats.hp=12
        for i,attr in enumerate(("doubleStrike","block","block","opening","follow","flight",
                                 "charge","free","deathBlow","copy","returns","follow","close",
                                 "breath","sweep","melee","rebirth","opening","follow","follow",
                                 "follow","opening","opening","mental","follow","follow",
                                 "earth","aura","absorb","resist")):
            e.roll[0]=i
            t=vm.send("GuardTraining",e).talents
            assert any(getattr(t,attr)) if attr in ("opening","follow") else getattr(t,attr)
        e.ranked=False
        e.roll[0]=0
        assert not vm.send("GuardTraining",e).talents.doubleStrike
        e.ai,e.neutral,e.commander=True,False,True
        e.stats.low,e.stats.high=10,30
        for step in range(1,6):
            e.options.ai=step
            r=vm.send("GuardTraining",e)
            assert (r.stats.hp,r.stats.high,r.clear)==(18+6*step,30*(125+25*step)//100,1)
        for _ in range(cases):
            q=records["ChallengePrize"](level=rng.randrange(1,75),experience=rng.randrange(2000000000),
                    commander=True,book=True)
            q.options.day=10
            for i in range(6): q.roll[i]=rng.randrange(65536)
            prize=vm.send("ChallengePrize",q)
            kind=q.roll[0]%5
            if kind<2:
                assert prize.resource==q.roll[1]%7 and prize.count>0 and prize.primary==-1
            elif kind==2:
                assert prize.primary==q.roll[1]%4 and prize.resource==-1
            else:
                assert prize.experience==min(q.experience,15000000)//500*15+3000
            q.commander=False
            r=vm.send("ChallengePrize",q)
            assert r.experience==r.count==r.spell==r.artifact==0 and r.primary==r.resource==-1


def gem_controls(vm,ref,rng,cases):
    with vm.profile("gem_darkness 2","gem_orders","gem_monoliths","gem_settings 511"):
        for i in range(7):
            e=records["TravelShroud"](width=36,upgrade=191)
            e.units[i]=155 if i%2 else 191
            assert vm.send("TravelShroud",e).radius==2
        for source in range(43,46):
            for target in range(43,46):
                for same in (0,1):
                    for distance in (0,1,2,3,200):
                        e=records["PortalLink"](source=source,target=target,sameFloor=same,
                                                sameColor=True,distanceSquared=distance)
                        paired=(source==45)==(target==45)
                        assert vm.send("PortalLink",e).duration==(1500 if paired and (not same or distance>2) else 0)
                        e.sameColor=False
                        assert not vm.send("PortalLink",e).duration
        for key,action in ((87,12),(68,13),(32,13)):
            e=records["ScreenInput"](screen=1,down=True,alt=True,localSide=True,key=key)
            assert vm.send("ScreenInput",e).action==action
            e.localSide=False
            assert vm.send("ScreenInput",e).action==0
        for n in range(9):
            e=records["EnhancementMenu"](options=-1,page=n//5,choice=n%5)
            assert vm.send("EnhancementMenu",e).options==511^(1<<n)
        for _ in range(cases):
            e=records["GroupOrder"](options=rng.randrange(512),command=rng.randrange(2),
                    begin=rng.randrange(2),opposing=rng.randrange(2),human=True,controlled=True,
                    phase=rng.randrange(2),waited=rng.randrange(2),siege=rng.randrange(2),unit=1)
            if not e.command and e.phase: expected=0
            elif e.opposing: expected=0 if e.options&4 else 1
            elif not e.command and e.waited: expected=0 if e.begin else 1
            elif not e.begin and e.siege and e.options&8: expected=1
            else: expected=2
            assert vm.send("GroupOrder",e).order==expected


def gem_objects(vm,ref,rng,cases):
    with vm.profile("gem_hota","gem_hints"):
        src=(ref.root/"Mods/Game Enhancement Mod/data/s/gem_hota.erm").read_bytes()
        names=re.findall(rb"\^(CH\d+b?\.def)\^",src,re.I)
        assert len(names)==36
        for i,name in enumerate(names):
            e=records["CombatPortrait"](profession=i%18,female=i//18)
            assert vm.send("CombatPortrait",e).sprite.lower()==name.lower()
        for human,own in itertools.product((0,1),repeat=2):
            v=records["ManaVortex"](present=1,human=human,owned=own,available=True)
            assert vm.send("ManaVortex",v).action==int(human or not own)
        for _ in range(cases):
            v=records["ManaVortex"](present=True,human=True,owned=True,available=rng.randrange(2),
                    activate=True,maximum=rng.randrange(1,2010),mana=rng.randrange(4018))
            r=vm.send("ManaVortex",v)
            use=v.available and v.mana<2*v.maximum
            assert r.action==(2 if use else 1) and r.mana==(2*v.maximum if use else 0)
            price=rng.randrange(1,500)*100
            a=records["ObjectPreview"](options=-1,object=7,popup=True,seen=True)
            a.items[0].label,a.items[0].cost=b"Example",price
            r=vm.send("ObjectPreview",a)
            assert r.text.endswith(f"Example   {price//50} / {price//100} / {price*5//2}".encode())
            a.seen=False
            assert not vm.send("ObjectPreview",a).text
        for obj in (16,24,25,84,85):
            for seen,available in itertools.product((0,1),repeat=2):
                a=records["ObjectPreview"](object=obj,popup=True,seen=seen,available=available,options=511)
                assert bool(vm.send("ObjectPreview",a).guards)==bool(seen and available)


def spell_research(vm,ref,rng,cases):
    with vm.profile("gem_spell_research"):
        for town,limit in enumerate((4,5,5,5,5,5,3,3,5)):
            flags=records["ResearchRules"](options=-1,faction=town,grail=True)
            rules=vm.send("ResearchRules",flags)
            assert rules.maximum==limit and rules.enabled==(town!=8)
        for level in range(1,6):
            pool=records["GuildPool"](town=16,faction=2,seed=985,level=level)
            for i in range(6): pool.current[i]=i
            for i in range(13): pool.eligible[i]=True
            pool.eligible[9]=False
            result=vm.send("GuildPool",pool).deck
            cards=list(result.cards)[:result.count]
            assert cards[0]==6-level and sorted(cards)==[i for i in range(6-level,13) if i!=9]
            pool.library=1
            pool.prior=result
            result=vm.send("GuildPool",pool).deck
            assert list(result.cards)[:result.count]==cards[1:]
        for _ in range(cases):
            level=rng.randrange(1,6)
            queue=rng.sample(list(range(70)),rng.randrange(2,20))
            scroll=queue.pop(0)
            e=records["GuildResearch"](level=level,slot=(level-1)*6,spell=scroll,active=-1,owned=1,choose=-1)
            for i in range(7): e.wallet[i]=10000
            e.deck.count=len(queue)
            for i,n in enumerate(queue): e.deck.cards[i]=n
            offer=vm.send("GuildResearch",e)
            count=1 if level==5 or len(queue)==1 else 2
            assert not offer.commit and offer.offers==count and not any(offer.price)
            e.choose=rng.randrange(count)
            e.finish=0
            cost=2*level
            trial=vm.send("GuildResearch",e)
            assert trial.commit and trial.spell==queue[e.choose] and not trial.permanent
            rotated=queue[count:]+[scroll]+[n for n in queue[:count] if n!=trial.spell]
            assert list(trial.deck.cards)[:trial.deck.count]==rotated
            assert list(trial.price)==[0,cost,0,cost,cost,cost,1000]
            poor=rng.choice([1,3,4,5,6])
            e.wallet[poor]=trial.price[poor]-1
            assert not vm.send("GuildResearch",e).commit
            e.active=e.slot
            e.spell=trial.spell
            e.deck=trial.deck
            e.spent=e.finish=1
            e.choose=-1
            free=vm.send("GuildResearch",e)
            assert free.commit and free.permanent and not any(free.price) and free.spell==trial.spell
            e.permanent=1
            assert not vm.send("GuildResearch",e).commit


def town_commands(vm,ref,rng,cases):
    with vm.profile("gem_town","gem_scripts","gem_settings","advanced_classes","gem_spell_research"):
        e=records["TownMenu"]()
        e.city.visiting,e.city.guild,e.city.options=42,True,-1
        menu=vm.send("TownMenu",e)
        actions=[]
        for i in range(menu.count):
            item=menu.items[i]
            event=records["TownCommand"](city=e.city,key=item.key,parameters=item.parameters)
            actions.append(vm.send("TownCommand",event).action)
        assert sorted(actions)==[1,2,3,4,5,6]
        e.city.visiting,e.city.options=-1,0
        assert vm.send("TownMenu",e).count==1
        for _ in range(cases):
            widget=rng.choice([123,125,*range(115,122),*range(140,147)])
            all_rows=rng.randrange(4)==0
            e=records["UpgradeSelection"](widget=widget,all=all_rows,options=-1)
            eligible=[]
            price=[0]*7
            for i,slot in enumerate(e.units):
                if rng.randrange(3)==0: continue
                slot.source,slot.target,slot.count=0,1,rng.randint(1,100)
                slot.price[6]=slot.count*rng.randint(1,100)
                slot.price[i%6]=rng.randrange(10)
                if all_rows or widget==(123 if i<7 else 125) or widget==(115 if i<7 else 140)+i%7:
                    eligible.append(i)
                    for j in range(7): price[j]+=slot.price[j]
            for j in range(7): e.wallet[j]=price[j]
            if eligible and rng.randrange(2):
                e.wallet[rng.choice([i for i in range(7) if price[i]>0])]-=1
            r=vm.send("UpgradeSelection",e)
            assert [i for i in range(14) if r.selected[i]]==eligible
            assert r.focus==(eligible[0] if len(eligible)==1 else -1)
            assert bool(r.allowed)==(bool(eligible) and list(e.wallet)==price)


def gem_shortcuts(vm,ref,rng,cases):
    with vm.profile("gem_scripts"):
        for mon in (45,64,65,94,95,172,195,0):
            for rank in range(11):
                r=vm.send("RankEffect",records["RankEffect"](creature=mon,rank=rank))
                assert r.cast==(1 if mon in (64,65,172) else 2 if mon in (45,195) else 0)
                assert r.chance==(5*rank if r.cast else 0)
                assert bool(r.after)==(mon==195)
                assert bool(r.melee)==(mon in (94,95) and rank>=4)
        for wide in (False,True):
            for goal in (3,4):
                e=records["StackWalk"](wide=wide,start=3,goal=goal)
                assert bool(vm.send("StackWalk",e).cancel)==(wide and goal==3)
        for mask in (0,16,32,48):
            for friendly in (False,True):
                e=records["ScreenInput"](device=2,down=True,screen=1,enhancements=mask,general=2,friendly=friendly)
                assert (vm.send("ScreenInput",e).action==22)==bool(mask&(16 if friendly else 32))
        for alt in (False,True):
            e=records["ScreenInput"](device=1,down=True,screen=0,shift=True,alt=alt)
            assert vm.send("ScreenInput",e).action==(20 if alt else 19)
            e.down=False
            assert vm.send("ScreenInput",e).action==0
        e=records["PanelInfo"](hour=2,minute=3,second=5,battery=-1)
        assert vm.send("PanelInfo",e).message==b"Local time  02:03:05"
        e.battery=26
        assert vm.send("PanelInfo",e).message.endswith(b"26%")
        e.kind,e.available=1,1300
        for _ in range(cases):
            e.cost=rng.randint(1,2700)
            s=vm.send("PanelInfo",e).message
            assert str(abs(e.cost-1300)).encode() in s and (b"beyond" in s)==(e.cost>1300)


def festivals(vm,ref,rng,cases):
    with vm.profile("gem_scripts"):
        for month,day in ((4,1),(4,2),(3,1)):
            e=records["Festival"](month=month,day=day)
            assert bool(vm.send("Festival",e).offer)==(month==4 and day==1)
        for _ in range(cases):
            e=records["FestivalMix"](seed=rng.randint(1,2147483647))
            r=vm.send("FestivalMix",e)
            assert (r.disarm,r.slow,r.speed,r.undeadDragons,r.reverseDiscount)==(19,56,2,1,1)
            assert list(r.sources)==list(vm.send("FestivalMix",e).sources)
            for i in range(14): assert sorted(r.sources[9*i:9*i+9])==list(range(9))
        for kind,n in enumerate((4,15,10,10)):
            for roll in range(n):
                e=records["FestivalAction"](kind=kind,targets=6,roll=roll,pick=5)
                r=vm.send("FestivalAction",e)
                if kind==0: assert r.index==(5 if not roll else -1)
                elif kind==3: assert r.unit==(132 if not roll else -1)
                else: assert bool(r.prank)==(not roll)


def artifact_work(vm,ref,rng,cases):
    with vm.profile("gem_fixes"):
        for generated in (True,False):
            r=vm.send("ClassicRules",records["ClassicRules"](generated=generated))
            assert r.limit==(74 if generated else 0)
            assert r.equipment and r.ownerCheck and r.oneNotice and r.warMachinePrice==1
            assert r.morale[150]==1 and r.enemyMorale[154]==2 and r.enemyMorale[196]==1
            assert r.luck[156]==2 and r.enemyLuck[153]==2
        for _ in range(cases):
            e=records["ArtifactWork"](slot=rng.randrange(83),product=131)
            parts=[94,95,96]
            for part in parts: e.parts[part]=1
            for i in range(83): e.items[i]=rng.choice(parts) if rng.random()<0.08 else -1
            e.items[e.slot]=rng.choice(parts)
            r=vm.send("ArtifactWork",e)
            assert bool(r.complete)==set(parts).issubset(e.items)
            if r.complete:
                chosen=[i for i in range(83) if r.selected[i]]
                assert e.slot in chosen and sorted(e.items[i] for i in chosen)==parts
                for i in chosen:
                    if (i<19)!=(e.slot<19):
                        assert e.items[i] not in (e.items[:19] if e.slot<19 else e.items[19:])
            e.items[e.slot]=131
            e.split=True
            r=vm.send("ArtifactWork",e)
            assert r.complete and r.selected[e.slot] and sum(r.selected)==1


def gem_repairs(vm,ref,rng,cases):
    with vm.profile("gem_fixes","gem_hints"):
        for month in range(4):
            e=records["DwellingGoal"](campaign=b"good1.H3C",scenario=month)
            r=vm.send("DwellingGoal",e)
            assert bool(r.personal)==(month==3)
            if month==3: assert (r.kind,r.subtype)==(17,25)
        for faction in range(9):
            e=records["GuildRestoration"](faction=faction,generated=True)
            assert vm.send("GuildRestoration",e).level==(4,5,5,5,5,5,3,3,5)[faction]
            e.generated=False
            assert not vm.send("GuildRestoration",e).level
        for flags in (0,64,128,192):
            e=records["ArtifactDetails"](options=flags,component=True)
            e.bonuses[:]=[1,-2,0,5]
            r=vm.send("ArtifactDetails",e)
            assert bool(r.list)==bool(flags&128)
            assert r.skills==(b"Attack +1, Defense -2, Knowledge +5" if flags&64 else b"")
        for _ in range(cases):
            e=records["TacticalSpell"](spell=rng.choice([21,22,23,24,3]),known=rng.randrange(2),
                valid=rng.randrange(2),fire=rng.randrange(4),cost=18,mana=rng.randint(10,40),roll=rng.randrange(2))
            r=vm.send("TacticalSpell",e)
            assert bool(r.berserk)==bool(e.known and e.valid and e.fire>=2 and e.spell in (21,22,23)
                                        and e.mana>18 and not e.roll)
    with vm.profile("gem_fixes","wog_war_machines_3"):
        assert not vm.send("ClassicRules",records["ClassicRules"]()).warMachinePrice


def choices(vm, ref, rng, cases):
    # Option 794 initializes a bit for each active human before presenting
    # the prompt. Enumerate all subsets of the eight player slots.
    assert "!!VR(defaultChoiceBits:y):+(playerBits);" in ref.script("es_open_map")
    with vm.profile("es_open_map", "wog_extension_heroes", "trainer", "trainer_tile_hint"):
        assert vm.send("Scenario", portrait=-1, maxHeroes=8, maxSkills=8).chooseVisibility
        for generated in (0, 1):
            assert vm.send("MapOptions", records["MapOptions"](randomMap=generated)).extensions
            for loading in (0, 1):
                e = records["WorldReady"](loading=loading, generated=generated, width=72, height=72,
                                          levels=1, day=1, difficulty=2)
                r = vm.send("WorldReady", e)
                assert r.trainer and r.coordinates
        for mask in range(256):
            e = records["NewGame"]()
            for i, player in enumerate(e.players):
                player.color = i
                player.occupied = (mask >> i) & 1
                player.human = (i + mask) % 3 != 0
            result = vm.send("NewGame", e)
            assert list(result.reveal) == [p.occupied and p.human for p in e.players]
    with vm.profile("es_custom_primary", "es_monster_resources", "es_monster_artifacts",
                    "es_economy", "gem_fixes"):
        for credit in (0, 1, 99, 100, 125, 199, 200, 9800, 9900, 12000):
            r = vm.send("SpendPrimary", records["SpendPrimary"](credit, 1))
            amount = min(99, credit // 100)
            assert r.amount == amount and bool(r.title) == bool(amount)
            assert (str(amount).encode() if amount else b"do not have") in r.prompt
        for income, rank, specialist in itertools.product((0, 19, 20, 500, 3999), range(4), range(2)):
            r = vm.send("EconomyHint", records["EconomyHint"](rank, specialist, income))
            assert str(income * (rank + specialist) // 20).encode() in r.details
        for count, subject in ((1, b"it's"), (2, b"they're")):
            e = records["MonsterNotice"](count, b"Guard", b"Golden Bow")
            r = vm.send("MonsterNotice", e)
            assert b"Guard" in r.text and subject in r.text and b"{Golden Bow}" in r.text
        assert b"Monster Resources" in vm.send("LootReminder").prompt
        for visited in (0, 1):
            r = vm.send("KeymasterHint", records["KeymasterHint"](visited))
            assert (b"not visited" in r.text) == (not visited) and b"Keymaster" in r.text


def computer_draft(vm, ref, rng, cases):
    source = ref.script("ai_hiring")
    assert "!!FU&(day)=1:E;" in source and "!!if&(leftHeroWorth)>=(rightHeroWorth):;" in source
    assert "!!if&(hiringWorth)>i^huAI_currentHero_Worth_%i^:;" in source
    assert "!!if&i^huAI_currentHero_Count^<(allowedHeroes):;" in source
    for setting in (0, 1, 4, 8):
        with vm.profile("human_ai", f"ai_hiring {setting}"):
            for cap in (0, 3, 5, 8):
                plan = vm.send("AIPlan", records["AIPlan"](player=5, generated=1, day=2, limit=cap))
                limit = min(setting, cap)
                assert plan.hires == limit
                for count, day, scores in itertools.product(range(cap + 1), (1, 2),
                        ((-1,-1), (-1,10), (9,10), (11,10), (12,12), (5,20))):
                    e = records["AIRecruit"](day, limit, count, 10)
                    e.tavern[:] = scores
                    r = vm.send("AIRecruit", e, slot=-1)
                    # Compare the best available recruit with the weakest
                    # roaming hero, keeping the incumbent on equal scores.
                    admit = (day > 1 and 0 < limit and count <= limit and max(scores) >= 0
                             and (count < limit or max(scores) > e.worst))
                    slot = scores.index(max(scores)) if admit else -1
                    assert (r.slot, r.release) == (slot, admit and count == limit)
    ini = (ref.root / "Mods/AMER_HumanAI/AMER_HumanAI.ini").read_text(encoding="latin1")
    assert "Handicap_TownPortal=-1" in ini and "Handicap_Fly=-1" in ini and "ReplaceSkills=1" in ini
    assert "huAI_badSkillsList^/0/(SKILL_SCOUTING)" in ref.script("ai_behavior")
    assert "huAI_goodSkillsList^/0/(SKILL_OFFENCE)" in ref.script("ai_behavior")
    # Both handicap handlers deliberately leave results unchanged with
    # the shipped INI. A script call alone cannot verify these defaults.
    assert "Handicap_Gold=0" in ini and "Handicap_Resources=0" in ini
    with vm.profile("ai_handicaps"):
        for phase in range(2):
            e = records["AITreasury"](phase=phase)
            e.funds[:] = [2, 1, 3, 5, 8, 13, 14400]
            prior = records["AITreasuryResult"]()
            prior.funds[:] = e.funds
            assert list(vm.send("AITreasury", e, prior).funds) == list(e.funds)
    with vm.profile("ai_behavior", "ai_handicaps"):
        for rank, banned, level in itertools.product(range(1, 4), (0, 1), (1, 75)):
            e = records["AIPromotion"](player=5, hero=12, rank=rank, level=level, ability=-1)
            e.skills[3] = 2
            e.banned[22] = banned
            prior = records["AIPromotionResult"]()
            prior.skills[:] = e.skills
            r = vm.send("AIPromotion", e, prior)
            target = 3 if rank > 2 else 17 if banned else 22
            assert r.skills[target] == sum(r.skills) == 2 and not r.portal and not r.fly


def studies(vm, ref, rng, cases):
    script = next(p for p in ref.sources("advanced_classes") if p.name == "advanced classes skills.erm")
    source = script.read_bytes().decode("latin1")
    visit = source.split("!?FU(AC_Function_132);", 1)[1].split("!?HM-1;", 1)[0]
    assert "!!VRy1:S0R100;" in visit and "!!if&y1<y2;" in visit and "y24=21:+15;" in visit
    chances = [int(x) for x in re.findall(r"!!VRy2&y3=[^:]+:S(\d+);", visit)]
    assert len(chances) == 6 and "!!VRy1|x1=7/x1=9:S31R1;" in visit and "!!VRy1|x1=8:S33R1;" in visit
    # After an eligible visit, a School or Arena draws another skill
    # from that object's pool. A library permits all four.
    pools = {51:(0,), 23:(1,), 61:(2,), 32:(3,), 4:(0,1), 107:(0,1), 47:(2,3), 41:(0,1,2,3)}
    assert set(pools) == {int(x) for x in re.findall(r"!\$OB(\d+);\s*!!FU\(AC_Function_132\)", source)}
    with vm.profile("advanced_classes"):
        for (site, pool), rank, specialist, choice in itertools.product(
                pools.items(), range(6), (0, 1), range(4)):
            e = records["CareerVisit"](object=site, stat=pool[0], choice=choice)
            e.leader.level = 10
            e.leader.specialty = 21 if specialist else -1
            e.leader.career.skills[21] = rank
            chance = chances[rank] + 15 * specialist if rank else 0
            for roll in {0, max(0, chance-1), chance, 100}:
                e.roll = roll
                r = vm.send("CareerVisit", e, stat=e.stat)
                assert r.extra == (roll < chance) and bool(r.text) == bool(r.extra)
                if r.extra:
                    assert r.stat == pool[choice % len(pool)]
                    assert (b"Attack", b"Defense", b"Spell Power", b"Knowledge")[r.stat] in r.text
        movement = {int(n): int(bonus) for n, bonus in
                    re.findall(r"!!VR\(currMp\)&\(equipped\)>0/y99=(\d):\+(\d+);", source)}
        assert len(movement) == 3
        for n in range(4):
            assert vm.send("MachineTravel", records["MachineTravel"](n)).movement == movement.get(n, 0)
        traps = {int(n): int(base) for n, base in
                 re.findall(r"!!VRy5&y90=(\d):Sy2\*y4:4\+(\d+)\*y9:100;", source)}
        assert len(traps) == 3
        for n, resistance, damage in itertools.product(range(1,4), range(6), (98, 99, 100)):
            e = records["MachineImpact"](type=148, damage=damage, hp=99, enemyHP=481,
                                         resistance=resistance)
            e.plan.levels[15] = n
            expected = (120 + traps[n]) * (100 - 5 * resistance) // 100
            assert vm.send("MachineImpact", e, spell=-1).shock == (expected if damage >= 99 else 0)
        # Dodge changes at speed thresholds and never reaches certainty.
        for speed, chance in ((0,0), (50,50), (65,50), (66,55), (80,55), (81,60), (100,75)):
            for roll in (max(0, chance-1), chance, 99):
                e = records["OfficerDefense"](damage=200, hp=500, capacity=500, speed=speed, roll=roll)
                e.officer.path, e.officer.level = 7, 10
                assert vm.send("OfficerDefense", e, damage=200).damage == (0 if roll < chance else 200)
        for mana, roll in itertools.product((0, 3, 4, 5), (24, 25)):
            e = records["OfficerSpell"](casting=17, points=90, mana=mana, critical=25,
                                       criticalDamage=200, roll=roll)
            e.officer.level, e.officer.magic = 10, 1
            r = vm.send("OfficerSpell", e)
            assert r.mana == (4 if mana >= 4 else 0)
            assert r.quantity == (30 if mana >= 4 else 15) * (2 if roll < 25 else 1)


def equipment_visits(vm, ref, rng, cases):
    # The rogue selects the last eligible entry of the three ERM tables.
    cave = ref.script("wog_adventure_cave")
    cave = cave[cave.index("!!VRv630:C"):]
    order = [int(item) for row in re.findall(r"!!VRv6[345]0:C([\d/]+);", cave)[:3]
             for item in row.split("/")]
    assert len(set(order)) == 30 and "x16>v621" in cave
    with vm.profile("wog_adventure_cave"):
        for candidate in [-1, 0, *order]:
            e = records["RogueTarget"]()
            e.items[:] = [-1] * 19
            e.items[2] = e.items[18] = candidate
            e.items[6] = order[0] if candidate in order else -1
            r = vm.send("RogueTarget", e, slot=-1)
            assert (r.slot, r.priority) == ((2, order.index(candidate) + 1)
                                            if candidate in order else (-1, 0))
    assert "C30/37/(specBuidldingId)/15;" in ref.script("wog_artifact_boost")
    with vm.profile("wog_enhanced_artifacts", "wog_artifact_boost"):
        items = [7, 13, 19, 25, 54, 55, 56, 63, 92, 93, 103, 104]
        for item in range(171):
            mask = 1 << items.index(item) if item in items else 0
            e = records["GearToggle"](item=item)
            assert vm.send("GearToggle", e).mask == mask
        for faction, built in itertools.product(range(9), range(16)):
            buildings = [30, 37, {1:17, 4:17, 5:22}.get(faction, 21), 15]
            e = records["Medal"](faction=faction)
            for i, building in enumerate(buildings):
                e.built[building] = (built >> i) & 1
            r = records["MedalResult"]()
            r.build[:] = [-1] * 4
            vm.send("Medal", e, r)
            assert list(r.build) == [-1 if e.built[b] else b for b in buildings]
        aura = {100:43, 101:28, 102:41, 105:46, 107:44, 79:30, 80:33, 81:31, 82:32}
        for item in [0, *aura, 93]:
            e = records["GearAuras"]()
            e.worn[item] = 1
            r = records["GearAurasResult"]()
            r.friendly[:] = r.hostile[:] = [-1] * 12
            vm.send("GearAuras", e, r)
            assert (r.mastery, r.duration) == (0, 50)
            assert [x for x in r.friendly if x >= 0] == ([aura[item]] if item in aura else [])
            assert [x for x in r.hostile if x >= 0] == ([73] if item == 93 else [])
        for caster, collar, ring, cape, magi in itertools.product(range(2), repeat=5):
            e = records["MagicDamage"](caster=caster, collar=collar, ring=ring, cape=cape, magi=magi)
            damage = rng.randrange(1, 1000000)
            percent = 50 if magi else 5 * collar + 10 * ring + 15 * cape
            assert vm.send("MagicDamage", e, damage=damage).damage == damage + caster * (damage * percent // 100)
    assert "!!VR(random:y):R0/0/9;" in ref.script("wog_market_of_time")
    with vm.profile("wog_market_of_time"):
        for obj, subtype, available in itertools.product((23, 64, 16, 5), range(5), range(2)):
            e = records["Placement"](object=obj, subtype=subtype)
            e.available[51] = available
            eligible = available and (obj in (23, 64) or (obj == 16 and subtype in (2, 3)))
            for e.roll in (0, 9, 10, 99):
                assert vm.send("Placement", e).landmark == (51 if eligible and e.roll < 10 else 0)


def map_rewards(vm, ref, rng, cases):
    rule = ref.script("wog_map_rules")
    assert "!!VRl:S(gameDifficulty) :2 +5;" in rule and "Si^timerMonthWeek^ &1;" in rule
    with vm.profile("wog_map_rules 2097151"):
        for level, human in itertools.product(range(75), range(2)):
            e = records["RuleGift"](level=level, human=human)
            thresholds = (6, 12, 18) if human else (12, 24, 36)
            assert vm.send("RuleGift", e).quality == 1 + sum(level >= t for t in thresholds)
        for town, difficulty, week in itertools.product(range(9), range(5), range(1, 5)):
            e = records["RuleBanner"](town=town, difficulty=difficulty, week=week)
            e.defenders[:] = range(14)
            r = vm.send("RuleBanner", e, unit=-1)
            assert r.unit == (12, 5, 13, 150 + town, 150 + town)[difficulty]
            assert r.grow == (week == 1 or (week == 3 and difficulty in (0, 2, 4)))
    with vm.profile("wog_metamorphs"):
        for unit, rank in itertools.product((164, 165, 166), range(11)):
            e = records["VeteranTrait"](unit=unit, rank=rank)
            r = vm.send("VeteranTrait", e)
            expected = (5 * rank, 75, 30 + 5 * rank) if unit == 165 and rank else (0, 0, 0)
            assert (r.resistance, r.regenerate, r.healing) == expected
    with vm.profile("wog_neutral_town"):
        upgrades = {118:119, 112:127, 115:123, 114:129, 113:125, 120:121, 130:131}
        for expanded in range(2):
            policy = vm.send("FactionSetup", records["FactionSetup"](expanded=expanded)).options
            for unit in range(197):
                e = records["HillFort"](creature=unit, policy=policy)
                expected = upgrades.get(unit, -1) if expanded else -1
                assert vm.send("HillFort", e, upgrade=-1).upgrade == expected
            for hero in range(156):
                e = records["LegacyBonus"](hero=hero, policy=policy, day=1)
                assert vm.send("LegacyBonus", e).experience == (100 if expanded and hero == 135 else 0)


def dragon_cliffs(vm, ref, rng, cases):
    script = ref.script("wog_warfare")
    assert "!!MA:U(MON_GREEN_DRAGON)/(MON_GOLD_DRAGON);" in script
    assert "!!MA:U(MON_DIAMOND_DRAGON)/(MON_FAERIE_DRAGON);" in script
    assert "(monType)=(MON_DIAMOND_DRAGON)/(upgType)=(NO_MON)" in script
    assert "!!CA0/(town):B3/43;" in script
    assert "(MON_FAERIE_DRAGON)/(RES_CRYSTAL)/8;" in script
    assert "C151/6/16000;" in ref.script("wog_enhanced_monsters")
    dragons, enhanced = "wog_rampart_dragons", "wog_enhanced_monsters"
    for mods in ((dragons,), (dragons, enhanced), (enhanced, dragons)):
        with vm.profile(*mods):
            policy = vm.send("FactionSetup", records["FactionSetup"](expanded=1)).options
            assert policy.rampart and policy.enhanced == (enhanced in mods)
            for unit in (134, 151):
                e = records["Creature"](id=unit, expanded=1, policy=policy)
                r = records["CreatureResult"](town=-1, tier=6)
                r.cost[5] = 8 if unit == 134 else 0
                vm.send("Creature", e, r)
                expected = ([8, 0, 12000] if unit == 134 else [15, 0, 16000]) if enhanced in mods else [5, 0, 12000]
                assert r.town == 1 and list(r.cost)[4:] == expected
            for unit in (26, 151):
                e = records["HillFort"](creature=unit, policy=policy)
                expected = 27 if unit == 26 else (-1 if enhanced in mods else 134)
                assert vm.send("HillFort", e, upgrade=-1).upgrade == expected
            for town, built, other in itertools.product(range(9), range(2), (-1, 150)):
                e = records["TownUpgrade"](creature=151, town=town, tier=6, upgradedDwelling=built, upgrade=-1)
                exchange = other == -1 and town == 1 and built and enhanced not in mods
                assert vm.send("TownUpgrade", e, target=other).target == (134 if exchange else other)


def guard_options(vm, ref, rng, cases):
    assert "Tougher_Karmic_Battles_on" in ref.script("difficulty_ai")
    for mod in ("difficulty_ai", "difficulty_guards"):
        with vm.profile(mod):
            for device, widget, down in itertools.product(range(3), (9,10,11), range(2)):
                e = records["ScreenInput"](screen=0, device=device, widget=widget, down=down)
                r = vm.send("ScreenInput", e)
                trigger = down and device == 2 and widget == 10
                assert (r.consume, r.action) == (trigger, 10 if trigger else 0)
    with vm.profile("difficulty_guards"):
        options = records["Challenge"](day=1, guards=16 | 32 | 2048)
        menu = records["DifficultyMenu"](options=options, choice=-1, value=-1)
        result = vm.send("DifficultyMenu", menu)
        assert result.guards == options.guards and result.count == 5
        assert bytes(result.labels[3]).split(b"\0")[0] == b"Apply to this map"
        for shots, undead in itertools.product(range(2), repeat=2):
            e = records["GuardTraining"](options=options, neutral=1, shots=shots, undead=undead)
            e.buffs[:] = (43, 41, 48, 49)
            r = vm.send("GuardTraining", e)
            assert r.clear and list(r.buffs) == [43 + shots, *([46, 51, 27] if undead else [41, 48, 49])]
        for human, wandering, vacant in itertools.product(range(2), repeat=3):
            for roll in range(100):
                e = records["NeutralLeader"](human=human, wandering=wandering, vacant=vacant, roll=roll, options=options)
                assert vm.send("NeutralLeader", e).lead == (human and wandering and vacant and roll < 25)
        for human, roll, count in itertools.product(range(2), range(10), (1, 9, 10, 79, 160)):
            e = records["Karma"](counter=count, roll=roll, human=human, expanded=1, options=options)
            e.roster[:] = range(112)
            r = vm.send("Karma", e)
            expected = count + (roll != 0)
            assert r.counter == expected
            if human:
                assert sum(group.count for group in r.stacks) == expected * (0,12,12,12,12,12,8,8,4,4)[roll]
            else:
                assert r.bonus == 200 * (1 + expected // 10) ** 2


def interactive_rules(vm, ref, rng, cases):
    actions = schema.records["ScreenInputResult"]["action"].names.split()
    with vm.profile("ac_switching_actions"):
        for actor, local in itertools.product((-1, 0, 182, 191, 196), range(2)):
            for key, action in [(49,"melee"), (50,"ranged"), (51,"magic"), (52,"none")]:
                e = records["ScreenInput"](screen=1, key=key, actor=actor, localSide=local, down=1)
                expected = action if local and actor in (0, 196) else "none"
                assert actions[vm.send("ScreenInput", e).action] == expected
    for module, action, fields in [
            ("gem_settings", "enhancements", dict(screen=0, key=192)),
            ("gem_monoliths", "portals", dict(screen=0, device=2, ctrl=1)),
            ("gem_town", "townMenu", dict(screen=4, key=192)),
            ("gem_town", "townMenu", dict(screen=4, device=2, widget=149))]:
        with vm.profile(module):
            for down in range(2):
                e = records["ScreenInput"](down=down, **fields)
                assert actions[vm.send("ScreenInput", e).action] == (action if down else "none")
    with vm.profile("gem_fixes"):
        for selected, shift, alt in itertools.product(range(8), range(2), range(2)):
            e = records["Reorder"](selected=selected, first=2, shift=shift, alt=alt)
            where = 0 if alt else 2 if shift else -1
            assert vm.send("Reorder", e, swapWith=-1).swapWith == (where if selected > 2 else -1)
    for mode in (1, 2):
        with vm.profile(f"mix_view {mode}"):
            e = records["MixView"](count=30, scale=150, name=b"Archers")
            e.counts[0], e.counts[3] = 12, 4
            e.names[0].value, e.names[3].value = b"Archers", b"Griffins"
            r = vm.send("MixView", e)
            assert r.exact and r.single == (mode == 1)
            assert bytes(r.text) == (b"45 Archers" if mode == 1 else b"{Archers}\n\n12 Archers\n4 Griffins")
            e.hint = 1
            assert not vm.send("MixView", e).text


def career_rewards(vm, ref, rng, cases):
    with vm.profile("advanced_classes"):
        for rank, level, resource in itertools.product(range(6), (1, 11, 12, 14, 20, 42), range(7)):
            base = rng.randrange(1, 51)
            e = records["EstatePile"](rank=rank, level=level, resource=resource, amount=base)
            interval = (7, 10, 7, 10, 10, 10, 6)[resource]
            extra = max(1, level // interval) * (100 if resource == 6 else 1)
            assert vm.send("EstatePile", e, amount=base).amount == base + (extra if rank >= 2 else 0)
        revived = [[6, 5, 4, 3, 2, 1, 1], [10, 7, 6, 5, 3, 2, 2], [20, 10, 10, 8, 5, 4, 3]]
        for rank, tier, roll in itertools.product(range(1, 4), range(7), range(100)):
            e = records["Treatment"](amount=40, hp=100, total=100, limit=120, tier=tier)
            e.plan.levels[8] = e.plan.levels[19] = rank
            e.rolls[:] = (roll, roll, roll)
            r = vm.send("Treatment", e, improve=-1)
            chance = (80, 75, 70, 65, 63, 58, 35)[tier] + (0, 10, 25)[rank - 1]
            assert r.extra == (revived[rank - 1][tier] if roll < chance else 0)
            assert r.reward == 40 * (1, 3, 5)[rank - 1]
            assert r.improve == ((0, 0, 1, 1, 2, 3, 4)[roll % 7] if rank == 3 and roll < 50 else -1)


def battle_spoils(vm, ref, rng, cases):
    script, = [p for p in ref.sources("advanced_classes") if p.name == "advanced classes skills.erm"]
    source = script.read_bytes().decode("latin1")
    # Read the active Tent_Capacity_Upgrade modifiers, not the displayed
    # percentages from war_machines_upgrades.json.
    line, = [s for s in source.splitlines() if s.startswith("!!SN:W^Tent_Capacity_Upgrade_%X1^")
             and "!!VRx2" in s]
    effects = [0] + [int(n) for n in re.findall(r"!!VRx2&y10=\d:\+(\d+);", line)]
    assert len(effects) == 4
    with vm.profile("advanced_classes"):
        for rank, draw, mithril, attacking in itertools.product(range(1, 6), range(10), (0, 1), (0, 1)):
            e = records["SkillLoot"](victory=1, attacking=attacking, mithril=mithril)
            e.leader.level = rng.randrange(1, 100)
            e.leader.career.skills[13] = rank
            e.roll[4:7] = [draw, rng.choice((0, 3, 4, 100)), rng.randrange(65536)]
            result = vm.send("SkillLoot", e, recruit=-1)
            expected = [0] * 8
            if attacking and draw < 8:
                bonus = e.leader.level // 10 + (0, 0, 1, 2, 3)[rank - 1]
                if mithril and e.roll[5] < 4:
                    expected[7] = 1
                elif draw >= 6:
                    expected[6] = 250 * bonus + e.roll[6] % (301, 401, 251, 251, 251)[rank - 1]
                else:
                    expected[draw] = bonus + (rank < 3) + e.roll[6] % min(3, rank)
            assert list(result.goods) == expected
            e.victory = 0
            assert not any(vm.send("SkillLoot", e, recruit=-1).goods)

        # Isolate finite hp pools on one stack, then exercise the slot
        # search separately. Each specialist or Druid pass rounds on its own.
        for _ in range(cases):
            e = records["SkillLoot"](victory=1)
            h = e.leader
            h.level = rng.choice((1, 19, 20, 50, 90))
            h.specialty = rng.choice((-1, 27))
            h.worn[5], h.worn[6] = rng.randrange(2), rng.randrange(2)
            h.career.path = rng.choice((0, 6))
            rank = h.career.skills[27] = rng.randrange(6)
            ballistics = h.career.skills[10] = rng.randrange(6)
            capacity = e.plan.levels[7] = rng.randrange(4)
            e.plan.maintained = rng.randrange(30)
            e.plan.resisted = rng.randrange(30)
            e.roll[8:11] = [rng.randrange(65536) for _ in range(3)]
            slot = rng.randrange(7)
            e.troops[slot].count = 1
            hp = e.vitality[slot] = rng.randint(1, 300)
            e.lost[slot] = rng.randint(1, 250)
            rate = 95 + effects[capacity] + ballistics * 5 + e.plan.maintained + e.plan.resisted
            passes = []
            if rank and h.worn[6]:
                passes.append(rank)
                if h.level >= 20 and h.specialty == 27:
                    passes.append(rank)
            if h.career.path == 6:
                passes.append(3 + max(0, rank - 3))
            cured = 0
            for index, skill in enumerate(passes, 8):
                factor = 1 + h.worn[5] + skill + (h.specialty == 27)
                pool = (5 + e.roll[index] % 36 + h.level * 2) * factor * rate // 100
                cured += (pool * (2 if capacity == 3 else 1)) // hp
            restored = vm.send("SkillLoot", e, recruit=-1).restore
            assert restored[slot] == sum(restored) == min(cured, e.lost[slot])
        e = records["SkillLoot"](victory=1)
        e.leader.career.path = 6
        e.leader.level = 5
        e.roll[8] = 36 * 6
        for slot, hp, survivors in ((6, 300, 1), (0, 5, 0), (1, 10, 4), (2, 10, 5)):
            e.troops[slot].count = survivors
            e.lost[slot] = 4
            e.vitality[slot] = hp
        assert list(vm.send("SkillLoot", e, recruit=-1).restore) == [0, 4, 0, 0, 0, 0, 0]

    for mode in (0, 256):
        with vm.profile(f"advanced_classes {mode}"):
            for _ in range(cases):
                e = records["SkillLoot"](attacking=1, victory=1)
                h = e.leader
                rank = h.career.skills[4] = rng.randrange(1, 6)
                h.level = rng.randint(1, 70)
                h.specialty = rng.choice((-1, 4))
                h.worn[66:69] = [rng.randrange(2) for _ in range(3)]
                full = all(h.worn[66:69])
                chance = (20, 24, 28, 32, 35)[rank - 1] + 10 * (h.worn[67] + full)
                factor = 100 - 15 * (h.worn[66] + full)
                if h.specialty == 4:
                    chance += 1 + h.level // 4
                    factor -= 1 + h.level // 2
                e.roll[0] = rng.choice((0, chance, chance + 1))
                e.roll[1] = rng.randrange(7)
                for i in range(7):
                    e.troops[i].unit, e.troops[i].count, e.troops[i].price = 13, 1, 5000
                slot = rng.randrange(7)
                t = e.troops[slot]
                t.count, t.level, t.price = rng.choice((1, 100, 100000)), 6, rng.randint(1, 8000)
                e.materials[slot].resource, e.materials[slot].units = 5, rng.randrange(5)
                r = vm.send("SkillLoot", e, recruit=-1)
                if t.count == 1 or e.roll[0] > chance:
                    assert r.recruit == -1 and not any(r.cost)
                    continue
                count = min(t.count // 50, 1000)
                gold = t.price * count * (250 if mode else 200) // 100
                gems = e.materials[slot].units * count
                assert (r.recruit, r.count, r.compensation) == (slot, count, 1500)
                assert list(r.cost) == [0] * 5 + [gems * factor // 100, gold * factor // 100]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("package", type=Path)
    parser.add_argument("release", type=Path)
    parser.add_argument("--seed", type=int, default=2306)
    parser.add_argument("--cases", type=int, default=256)
    parser.add_argument("--coverage", type=Path, help="Write per-handler evidence to this TSV")
    parser.add_argument("--engine-log", type=Path, help="Include the native integration trace")
    parser.add_argument("--play-dir", type=Path, help="Include traces from a run of play.py")
    args = parser.parse_args()
    if (args.engine_log or args.play_dir) and not args.coverage:
        parser.error("--engine-log and --play-dir require --coverage")
    if not __debug__ or args.cases < 1:
        parser.error("run with assertions enabled and a positive case count")
    exercise(args)


def exercise(args, before_event=None):
    ref = Reference(args.release)
    rng = random.Random(args.seed)
    print(f"Reference verified for {len(ref.files)} files, seed {args.seed}")
    with tempfile.TemporaryDirectory() as work:
        observations = set() if args.coverage else None
        vm = Engine(args.runtime, args.package, Path(work), observations, before_event)
        with vm.profile(*(ROOT / "tests/core.cfg").read_text().splitlines()):
            scenarios(vm, ref, rng, args.cases)
            awards(vm, ref, rng, args.cases)
            saving(vm, ref)
        limits(vm)
        creature_rules(vm, ref, rng, args.cases)
        combat(vm, ref, rng, args.cases)
        alliances(vm, rng, args.cases)
        hero_windows(vm, ref, rng, args.cases)
        map_rules(vm, ref, rng, args.cases)
        interactions(vm, ref, rng, args.cases)
        strikes(vm, ref, rng, args.cases)
        magic(vm, ref, rng, args.cases)
        training(vm, ref, rng, args.cases)
        movement(vm, ref, rng, args.cases)
        equipment(vm, ref)
        economy(vm, ref, rng, args.cases)
        cities(vm, ref, rng, args.cases)
        monsters(vm, ref, rng, args.cases)
        hero_meetings(vm, ref, rng, args.cases)
        stack_actions(vm, ref, rng, args.cases)
        sites(vm, ref, rng, args.cases)
        new_factions(vm, ref, rng, args.cases)
        random_rules(vm, ref, rng, args.cases)
        dragon_towns(vm, ref, rng, args.cases)
        bank(vm, ref, rng, args.cases)
        stack_experience(vm, ref, rng, args.cases)
        remagic(vm, ref, rng, args.cases)
        third_class(vm, ref, rng, args.cases)
        rebirth(vm, ref, rng, args.cases)
        bounties(vm, ref, rng, args.cases)
        achievements(vm, ref, rng, args.cases)
        night(vm, ref, rng, args.cases)
        input_rules(vm, ref, rng, args.cases)
        map_hints(vm, ref, rng, args.cases)
        framework(vm, ref, rng, args.cases)
        tobyn(vm, ref, rng, args.cases)
        training_and_magic(vm, ref, rng, args.cases)
        landmarks(vm, ref, rng, args.cases)
        commerce(vm, ref, rng, args.cases)
        preparation(vm, ref)
        shooting(vm, ref, rng, args.cases)
        mapped_spells(vm, ref, rng, args.cases)
        calendar(vm, ref, rng, args.cases)
        diplomacy(vm, ref, rng, args.cases)
        chests(vm,ref,rng,args.cases)
        party(vm,ref,rng,args.cases)
        actions(vm,ref,rng,args.cases)
        commanders(vm, ref, rng, args.cases)
        gear(vm, ref, rng, args.cases)
        henchmen(vm, ref, rng, args.cases)
        guarded_sites(vm, ref, rng, args.cases)
        surveys(vm,ref,rng,args.cases)
        workshops(vm,ref,rng,args.cases)
        caves(vm,ref,rng,args.cases)
        mithril(vm, ref, rng, args.cases)
        neutral_city(vm, ref, rng, args.cases)
        faction_balance(vm, ref, rng, args.cases)
        monster_perks(vm, ref, rng, args.cases)
        hero_specialization(vm,ref,rng,args.cases)
        war_machines(vm,ref,rng,args.cases)
        guilds_and_cards(vm,ref,rng,args.cases)
        garrisons(vm,ref,rng,args.cases)
        investments(vm,ref,rng,args.cases)
        espionage(vm,ref,rng,args.cases)
        sorcery(vm,ref,rng,args.cases)
        practice(vm,ref,rng,args.cases)
        field_skills(vm, ref, rng, args.cases)
        skill_text(vm, ref, rng, args.cases)
        charter(vm, ref, rng, args.cases)
        map_options(vm, ref, rng, args.cases)
        neutral_units(vm, ref, rng, args.cases)
        world_changes(vm,ref,rng,args.cases)
        cheat_controls(vm,ref,rng,args.cases)
        trainer_controls(vm,ref,rng,args.cases)
        formations(vm, ref, rng, args.cases)
        officer_classes(vm, ref, rng, args.cases)
        engineering(vm, ref, rng, args.cases)
        ensembles(vm, ref, rng, args.cases)
        exploration(vm, ref, rng, args.cases)
        spell_practice(vm, ref, rng, args.cases)
        specialists(vm, ref, rng, args.cases)
        magic_weeks(vm, ref, rng, args.cases)
        school_effects(vm, ref, rng, args.cases)
        career_visits(vm, ref, rng, args.cases)
        difficulty_turns(vm, ref, rng, args.cases)
        guard_growth(vm, ref, rng, args.cases)
        guard_battles(vm, ref, rng, args.cases)
        gem_controls(vm,ref,rng,args.cases)
        gem_objects(vm,ref,rng,args.cases)
        spell_research(vm,ref,rng,args.cases)
        town_commands(vm,ref,rng,args.cases)
        gem_shortcuts(vm,ref,rng,args.cases)
        festivals(vm,ref,rng,args.cases)
        artifact_work(vm,ref,rng,args.cases)
        gem_repairs(vm,ref,rng,args.cases)
        choices(vm, ref, rng, args.cases)
        computer_draft(vm, ref, rng, args.cases)
        studies(vm, ref, rng, args.cases)
        equipment_visits(vm, ref, rng, args.cases)
        map_rewards(vm, ref, rng, args.cases)
        dragon_cliffs(vm, ref, rng, args.cases)
        guard_options(vm, ref, rng, args.cases)
        interactive_rules(vm, ref, rng, args.cases)
        career_rewards(vm, ref, rng, args.cases)
        battle_spoils(vm, ref, rng, args.cases)
        event_cases.descriptions(vm, records, rng)
        event_cases.landmarks_and_factions(vm, records, rng)
        event_cases.creature_tables(vm, records, rng, args.cases)
        event_cases.initial_options(vm, records, rng)
        event_cases.mixed_rosters(vm, records, rng, args.cases)
        event_cases.stack_abilities(vm, records, rng)
        event_cases.weekly_and_map_rules(vm, records, rng, args.cases)
        event_cases.ai_economy(vm, records, rng, args.cases)
        event_cases.class_progression(vm, records, rng, args.cases)
        print(f"{vm.calls} event comparisons passed")
        if args.coverage:
            handlers.report(vm, args.coverage, observations, args.engine_log, args.play_dir)


if __name__ == "__main__":
    main()
