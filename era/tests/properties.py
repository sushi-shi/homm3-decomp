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
import inspect
import itertools
import math
import json
import os
from pathlib import Path
import pickle
import random
import re
import select
import sys
import tempfile
import time
import traceback
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import schema
import handlers
import event_cases
from officer_dialogs import officer_dialogs
from option_dialogs import option_dialogs
from reactions import mastery_reactions
from visit_messages import visit_messages
from fix_ranks import fix_ranks
from pregame import pregame
from fix_commanders import fix_commanders
from fix_visits import fix_visits
from fix_espionage import fix_espionage
from fix_neutral import fix_neutral
from fix_casting import fix_casting
from fix_strikes import fix_strikes
from fix_skills import fix_skills
from fix_workshop import fix_workshop
from fix_mastery import fix_mastery
from fix_economy import fix_economy
import wogify
import texts
import visits
import chests
import advanced
import difficulty
import erm


def ctype(t):
    if isinstance(t, schema.Array):
        return ctype(t.item) * t.length
    if isinstance(t, schema.Text):
        return c.c_char * t.capacity
    if isinstance(t, str):
        return records[t]
    return c.c_int32


DRAW = c.CFUNCTYPE(c.c_int, c.c_int, c.c_int)
NAME = c.CFUNCTYPE(c.c_void_p, c.c_int, c.c_int)
KINDS = ("unit", "units", "artifact", "spell", "skill")
records = {}
for key, fields in schema.records.items():
    records[key] = type(key, (c.Structure,), {
        # Reject misspelled test fields instead of leaving the game input at zero.
        "__slots__": (),
        "_pack_": 4,
        "_fields_": [(name, ctype(t)) for name, t in fields.items()],
    })
advanced.records = difficulty.records = records


class Reference:
    def __init__(self, path):
        self.root = path
        self.language = None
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

    def texts(self, name):
        """The original's texts of a script by number, and every named one."""
        path, = self.sources(name)
        if not hasattr(self, "named"):
            self.named = texts.language(self.root)
        numbered = path.with_suffix(".ert")
        return {**self.named, **{str(k): v for k, v in (texts.strings(numbered) if numbered.exists() else {}).items()}}

    def say(self, key, **values):
        """A text of the original's language files with its places filled."""
        if self.language is None:
            self.language = texts.language(self.root)
            for row in self.files:
                numbered = (self.root / row["source"]).with_suffix(".ert")
                if numbered.exists():
                    for number, text in texts.strings(numbered).items():
                        assert self.language.setdefault(str(number), text) == text, f"two texts {number}"
        text = self.language[key]
        for name, value in values.items():
            text, count = re.subn(f"@{name}@|%{name}(?!\\d)", lambda _: str(value), text)
            assert count, f"{key} has no {name}"
        assert not re.search(r"@\w+@|%[V-Z]-?\d", text), f"{key} needs more values"
        return text.replace("%%", "%").encode("cp1252")


class Engine:
    def __init__(self, lib, package, temp, observations=None, before_event=None):
        self.lib = c.CDLL(str(lib.resolve()))
        self.lib.EraOpenV1.argtypes = [c.c_uint, c.c_char_p, c.c_char_p, c.c_void_p, c.c_void_p]
        self.lib.EraOpenV1.restype = c.c_void_p
        self.lib.EraOpenSavedV1.argtypes = [c.c_uint, c.c_char_p, c.c_char_p, c.c_uint, c.c_void_p, c.c_void_p]
        self.lib.EraOpenSavedV1.restype = c.c_void_p
        self.lib.EraChangeSettingV1.argtypes = [c.c_void_p, c.c_char_p, c.c_int]
        self.lib.EraChangeSettingV1.restype = None
        self.lib.EraCloseV1.argtypes = [c.c_void_p]
        self.lib.EraCloseV1.restype = None
        self.lib.EraEmitV1.argtypes = [c.c_void_p, c.c_int, c.c_void_p, c.c_uint,
                                       c.c_void_p, c.c_uint, c.c_void_p]
        self.lib.EraEmitV1.restype = c.c_int
        self.lib.EraEmitOneV1.argtypes = [c.c_void_p, c.c_int, c.c_uint, c.c_void_p, c.c_uint,
                                          c.c_void_p, c.c_uint, c.c_void_p]
        self.lib.EraEmitOneV1.restype = c.c_int
        self.lib.EraHandlesV1.argtypes = [c.c_void_p, c.c_int]
        self.lib.EraHandlesV1.restype = c.c_int
        self.lib.EraListenerV1.argtypes = [c.c_void_p, c.c_int, c.c_uint]
        self.lib.EraListenerV1.restype = c.c_char_p
        self.lib.EraListenerV2.argtypes = [c.c_void_p, c.c_int, c.c_uint, c.POINTER(c.c_int)]
        self.lib.EraListenerV2.restype = c.c_char_p
        self.lib.EraDrawV1.argtypes = [c.c_void_p, DRAW]
        self.lib.EraDrawV1.restype = None
        self.lib.EraDrawApartV1.argtypes = [c.c_void_p, DRAW]
        self.lib.EraDrawApartV1.restype = None
        self.lib.EraNamesV1.argtypes = [c.c_void_p, NAME]
        self.lib.EraNamesV1.restype = None
        # A Name returns a borrowed const char*. ctypes cannot release bytes
        # returned from a c_char_p callback. Own each string until the VM closes.
        names = {}

        def name(kind, number):
            label = self.titles[KINDS[kind]].get(number)
            key = kind, number, label
            if key not in names:
                names[key] = c.create_string_buffer(label if label is not None else f"{KINDS[kind]} {number}".encode())
            return c.addressof(names[key])

        self.names = NAME(name)
        self.salt = self.turn = 0
        self.queue = None
        self.drawn = []
        self.apart = []     # which of the numbers drawn came from the generator of VR:T
        self.draw = DRAW(self.next_draw)
        self.draw_apart = DRAW(self.next_apart)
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
    def profile(self, *modules, saved=None):
        assert self.handle is None
        self.titles = {kind: {} for kind in KINDS}
        if saved is not None:
            assert not modules
            self.handle = self.lib.EraOpenSavedV1(self.version, bytes(self.package), saved,
                                                  len(saved), None, self.error)
        else:
            cfg = self.temp / "mods.cfg"
            cfg.write_text("\n".join(modules), encoding="utf-8")
            self.handle = self.lib.EraOpenV1(self.version, bytes(self.package), bytes(cfg), None, self.error)
        if not self.handle:
            raise RuntimeError(self.error.value.decode())
        try:
            self.lib.EraDrawV1(self.handle, self.draw)
            self.lib.EraDrawApartV1(self.handle, self.draw_apart)
            self.lib.EraNamesV1(self.handle, self.names)
            if self.log is not None:
                self.lib.EraTraceV1(self.handle, self.log)
            yield
        finally:
            self.lib.EraCloseV1(self.handle)
            self.handle = None

    def next_draw(self, low, high):
        self.turn += 1
        if self.queue is None:
            # The same event always draws the same numbers.
            value = low + zlib.crc32(struct.pack("<Iiii", self.salt, self.turn, low, high)) % (high - low + 1)
        elif self.queue:
            value = self.queue.pop(0) + low*self.above
        else:
            value = low - 1     # refused by the runtime: one draw too many
        self.drawn.append((low, high))
        return value

    def next_apart(self, low, high):
        self.apart.append(len(self.drawn))
        return self.next_draw(low, high)

    @contextmanager
    def draws(self, *values, above=False, about=None):
        """Feed these numbers to api.draw. Every one must be used. Yields the ranges asked for.

        With "above" a number counts from the low end of its range, as in "S1 R9" of a script."""
        assert self.queue is None
        self.queue, self.drawn, self.apart, self.above = list(values), [], [], above
        try:
            yield self.drawn
            assert not self.queue, (f"draws left over: {self.queue}, asked {self.drawn}", about)
        finally:
            self.queue = None

    def listeners(self):
        for event, name in enumerate(schema.events):
            index = 0
            while module := self.lib.EraListenerV1(self.handle, event, index):
                yield module.decode("ascii"), "on" + name
                index += 1

    def handlers(self):
        for i, name in enumerate(schema.events):
            if self.lib.EraHandlesV1(self.handle, i):
                yield "on" + name

    def order(self, name):
        """Actual resolved subscriptions, including implicit engine rules."""
        event = list(schema.events).index(name)
        priority = c.c_int()
        listeners = []
        while module := self.lib.EraListenerV2(self.handle, event, len(listeners), c.byref(priority)):
            listeners.append((module.decode("ascii"), priority.value))
        return listeners

    def subscribed(self, name, module):
        return any(current == module for current, _ in self.order(name))

    def send_one(self, module, name, event, result=None, **defaults):
        for index, (current, _) in enumerate(self.order(name)):
            if current == module:
                return self._send(name, event, result, defaults, index)
        raise AssertionError(f"{module} is not subscribed to on{name}")

    def send(self, name, event=None, result=None, **defaults):
        return self._send(name, event, result, defaults, None)

    def _send(self, name, event, result, defaults, index):
        if event is None:
            event = records[name]()
        if result is None:
            result = records[name + "Result"](**defaults)
        before = bytes(event)
        self.salt, self.turn = zlib.crc32(before), 0
        if self.before_event is not None:
            self.before_event(name, before, result)
        args = (c.byref(event), c.sizeof(event), c.byref(result), c.sizeof(result), self.error)
        number = list(schema.events).index(name)
        if index is None:
            ok = self.lib.EraEmitV1(self.handle, number, *args)
        else:
            ok = self.lib.EraEmitOneV1(self.handle, number, index, *args)
        if not ok or self.error.value:
            raise AssertionError(f"{name} #{self.calls}: {self.error.value.decode()}")
        assert bytes(event) == before
        self.calls += 1
        return result


def scenarios(vm, ref, rng, cases):
    # core.cfg selects both 881 and 733. Third Class disables custom
    # primary skills before the scripts see the active profile.
    for arriving in (False, True):
        for owner, human, here in ((0, True, True), (7, False, False), (1, True, False), (-1, False, False)):
            actor = records["CampaignActor"](hero=0, owner=owner, human=human, localPlayer=here, arriving=arriving)
            event = records["CampaignHero"](actor=actor)
            event.hench.campaign = event.hench.enhanced = event.hench.banners = 1
            for free, banner in ((1, 1), (1, 9), (0, 4), (1, 0), (1, 10)):
                event.hench.free, event.banner = free, banner
                result = vm.send("CampaignHero", event)
                active = not arriving or owner >= 0
                assert not result.primary
                assert (result.scholar, result.commander, result.henchman) == (active,) * 3
                assert not result.mastery and result.reborn == (not arriving)
                assert result.banner == (active and (arriving or free) and 1 <= banner <= 9)
            tools = records["CampaignEquipment"](actor=actor)
            for levels, numbers in ((0, 0), (1, 0), (0, 1), (1, 1)):
                tools.levels, tools.numbers = levels, numbers
                for kept in range(8):
                    tools.retained[:] = [(kept >> i) & 1 for i in range(3)]
                    tools.worn[:] = [1, 1, 0]
                    tools.equipped[:] = [1, 0, 1]
                    plan = vm.send("CampaignEquipment", tools)
                    assert plan.upgrades == (active and levels)
                    movable = active and numbers
                    assert list(plan.copies) == [movable and (not arriving or kept & 1),
                                                 movable and not arriving, 0]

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
                expected[i, attr] = base + int(amount)
        vm.send("NewGame", e, r)
        for (i, attr), value in expected.items():
            assert getattr(r.bonuses[i], attr) == value, (i, attr, value)
    script = ref.script("es_advanced_stones")
    increment = int(re.search(r"S\(lvl\)\s+-1\s+\*(\d+)\s+\+e1;", script)[1])
    for _ in range(cases):
        level, base = rng.randint(1, 255), rng.randint(1, 100000)
        stone = records["AdventureQuery"](purpose=3)
        stone.offer.visit.object, stone.offer.visit.level = 100, level
        r = vm.send_one("es_advanced_stones", "AdventureQuery", stone, value=base)
        assert r.value == base + (level - 1) * increment
        stone.offer.used = 1
        assert vm.send_one("es_advanced_stones", "AdventureQuery", stone, value=base).value == base


def saving(vm, ref):
    source, = (ref.root / "Mods/Quick Savings/Lang").glob("*.json")
    text = json.loads(source.read_text(encoding="utf-8-sig"))["eqs"]
    names = [text["end_turn_autosave_name"], text["this_day_savegame_name"], text["quicksave_name"]]
    notices = ["", text["saved_msg"], text["quicksaved_msg"]]
    for key, day, color in itertools.product(range(3), range(1, 8), range(8)):
        r = vm.send("Save", records["Save"](key, day, color))
        assert r.slot == names[key].replace("@day@", str(day)).encode()
        # Quick Savings 73 and 79 enclose the translated message in {~w}...{~}.
        assert r.notice == (f"\x13{notices[key]}\x1f" if key else "").encode()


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
    with vm.profile("es_randomizer", "es_conflux_balance"):
        assert [m for m, e in vm.listeners() if e == "onVaryGrowth"] == ["es_randomizer", "es_conflux_balance"]
        for creature, delta in changes.items():
            for roll in (0, 400, 800):
                with vm.draws(roll):
                    r = vm.send("VaryGrowth", records["VaryGrowth"](creature, 10), growth=10)
                assert r.paired and r.growth == max(1, 10 + (roll - 400) // 100 + delta)
    with vm.profile("es_non_neutrals", "es_conflux_balance", "es_additional_upgrades", "es_demonic_rage"):
        assert "onVaryGrowth" not in set(vm.handlers())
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
            action = records["BattleAction"](order=6)
            action.actor.unit, action.actor.count, action.actor.life = creature, 7, 1
            action.actor.attack, action.actor.defense = power, armor
            r = vm.send_one("es_demonic_rage", "BattleAction", action)
            times = int(creature == constants["MON_HORNED_DEMON"] and armor > 0)
            assert (r.frenzy, power + r.attack, armor + r.defense) == (times, power + 3 * times, armor - times)
            action.order = 7
            assert not any(bytes(vm.send_one("es_demonic_rage", "BattleAction", action)))


def combat(vm, ref, rng, cases):
    necro = [0] + [int(v) for v in re.findall(r"!!VRe[1-3]:S(\d+) :100;", ref.script("es_necromancy"))]
    assert len(necro) == 4
    with vm.profile("es_necromancy", "es_creature_specialists", "es_siege_mastery"):
        assert vm.order("BattleResult") == [("engine_combat", 500), ("es_necromancy", 490)]
        for stage, eligible, attempt in itertools.product(range(3), range(2), (1, 2, 20)):
            ready = records["BattleResult"](stage=stage, eligible=eligible, attempt=attempt)
            assert vm.send_one("engine_combat", "BattleResult", ready).replay == (stage == 2 and eligible)
            assert vm.send_one("es_necromancy", "BattleResult", ready).raiseFrom == (stage == 0)
        for rank, kind in itertools.product(range(4), range(2)):
            assert vm.send("Necromancy", records["Necromancy"](rank)).percent == necro[rank]
            for damage in (0, 1, 9, 10, 99, 100, rng.randint(0, 500000)):
                r = vm.send("FortificationDamage", records["FortificationDamage"](kind, rank), damage=damage)
                assert r.damage == damage + rank * damage // 10
        for level in range(1, 101):
            for machine in (False, True):
                r = vm.send("CreatureSpecialty", records["CreatureSpecialty"](level, 5, machine))
                assert r.attack + r.defense == level and r.attack - r.defense == level % 2
                assert r.replace and r.speed == (not machine)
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
            e = records["Turn"](phase=2, player=rng.randrange(8))
            e.wallet.player = e.player
            for ally in e.players:
                ally.alive, ally.human, ally.team = rng.randrange(2), rng.randrange(2), rng.randint(-1, 2)
                for j in range(8):
                    ally.capacity[j] = 2147483647
            for j in range(8):
                e.wallet.resources[j] = rng.randint(-50, 100000)
            result = vm.send_one("es_team_ai", "Turn", e)
            eligible = [i for i, p in enumerate(e.players) if p.alive and not p.human
                        and p.team == e.players[e.player].team and p.team >= 0]
            target = -1
            if len(eligible) > 1 and e.player in eligible:
                target = eligible[(eligible.index(e.player) + 1) % len(eligible)]
            order = result.transfer
            assert bool(order.enabled) == (target >= 0)
            if target >= 0:
                assert order.to == target
                assert list(order.amount) == [max(0, v) for v in e.wallet.resources]
                # One overflowing balance cancels gold and all other resources.
                e.wallet.resources[7] = 2
                e.players[target].capacity[7] = 1
                assert not vm.send_one("es_team_ai", "Turn", e).transfer.enabled
            e.phase = rng.choice((0, 1, 3, 4))
            assert not vm.send_one("es_team_ai", "Turn", e).transfer.enabled


def check_skill_pages(vm, request, visible):
    # Secondary skills scrolling, lines 74-81. The page width changes with
    # 10SSkills. Requests past the last page wrap back to the beginning.
    for width in (8, 10):
        request.places = width
        request.ranks[:] = request.mastery[:]
        pages = max(1, (len(visible) + width - 1) // width)
        page = pages - 1 if request.requested < 0 else (request.requested if request.requested < pages else 0)
        reply = vm.send("HeroSheet", request, pages=1)
        assert (reply.page, reply.pages, reply.total) == (page, pages, len(visible))
        start = page * width
        expected = visible[start:start + width]
        assert [slot.skill for slot in reply.slots] == expected + [-1] * (10 - len(expected))
        assert [slot.rank for slot in reply.slots] == [request.ranks[s] for s in expected] + [0] * (10 - len(expected))


def hero_windows(vm, ref, rng, cases):
    assert "sss_SetUpSSArray" in ref.script("secondary_skills_scrolling")
    with vm.profile("secondary_skills_scrolling", "wog_rename_town", "wog_rename_hero"):
        for count in range(max(29, cases)):
            e = records["HeroSheet"]()
            learned = sorted(rng.sample(range(28), count % 29))
            for skill in learned:
                e.mastery[skill] = rng.randrange(1, 4)
            pages = max(1, (len(learned) + 7) // 8)
            e.requested = rng.randint(-1, pages)
            check_skill_pages(vm, e, learned)
        for kind, player, owner in itertools.product(range(2), range(8), range(-1, 8)):
            e = records["Rename"](kind, b"First", owner, player)
            r = vm.send("Rename", e)
            assert bool(r.prompt) == bool(r.title) == (player == owner)
            # WoG 169 line 24 shows the hint without asking whose town it is.
            assert bool(r.hint) == (kind == 1)
            if owner == player:
                subject = b"town" if kind else b"hero"
                assert subject in r.prompt and b"First" in r.title


def map_scan(vm, module, stage, *objects):
    for index in range(len(schema.siteStage.names.split())):
        with vm.draws():
            query = vm.send_one(module, "MapScan", records["MapScan"](stage=index))
        assert tuple(query.kinds[:query.count]) == (objects if index == stage else ()), (module, index)


def map_rules(vm, ref, rng, cases):
    amounts = dict((int(level) - 87, int(mana)) for level, mana in re.findall(
        r"!\$OB(\d+);.*?!!FU7978.*?/v1000/(\d+);", ref.script("es_mana_shrines"), re.S))
    assert amounts == {1: 5, 2: 10, 3: 15}
    rules = re.findall(r"\(random\)([<>])(\d+):B(\d+);", ref.script("wog_treasure_chests"))
    assert len(rules) == 2
    with vm.profile("es_mana_shrines", "wog_monolith_toll", "wog_treasure_chests",
                    "es_artifact_market", "wog_no_forts"):
        map_scan(vm, "wog_treasure_chests", 0, 101)
        for roll in range(100):
            expected = 0
            for sign, value, units in rules:
                if (roll < int(value)) if sign == "<" else (roll > int(value)):
                    expected = 500 * int(units)
            with vm.draws(roll) as ranges:
                r = vm.send_one("wog_treasure_chests", "MapSite", records["MapSite"](object=101))
            assert ranges == [(0, 99)] and r.action == (5 if expected else 0) and r.gold == expected
        markets = schema.turnWalk.names.split().index("markets")
        offer = schema.turnSubject.names.split().index("offer")
        accept = schema.offerOrder.names.split().index("accept")
        for day, phase, first in itertools.product((1, 2, 7, 8, 29), range(5), range(2)):
            e = records["Turn"](day=day, weekday=(day - 1) % 7 + 1, phase=phase, first=first)
            with vm.draws():
                r = vm.send_one("es_artifact_market", "Turn", e)
            opening = (phase == 0) if day == 1 else (phase == 3 and first)
            assert r.walk == (markets if opening and e.weekday == 1 else 0)
        for roll, place in itertools.product(range(5), (-1, 0, 1)):
            e = records["Turn"](day=8, weekday=1, phase=3, first=1, subject=offer)
            e.offer.market, e.offer.item = place, -1
            with vm.draws(roll) as draws:
                quality = vm.send_one("es_artifact_market", "Turn", e).offer
            assert draws == [(0, 4)] and 1 << quality == roll // 4 * 2 + 2
            e.offer.quality, e.offer.item = quality, 62
            with vm.draws():
                for attempt, price in ((1, 0), (2, -1), (10000, 50)):
                    e.offer.attempt, e.offer.price = attempt, price
                    order = vm.send_one("es_artifact_market", "Turn", e)
                    assert order.offer == (quality if price <= 0 else accept)
        for _ in range(cases):
            level, day = rng.randint(1, 3), rng.randint(1, 6000)
            last, points = rng.choice([day, day - 1, 0]), 10 * rng.randint(0, 100)
            mastery, specialist = rng.randint(0, 3), rng.randint(0, 1)
            extra = (0, points // 4, points // 2, points)[mastery]
            hero_level = rng.randint(1, 70)
            maximum = points + (extra * (20 + hero_level) // 20 if specialist else extra)
            mana = rng.randint(0, maximum * 2)
            e = records["AdventureEnd"](sameObject=1, lastDay=last, mana=mana, knowledge=points // 10,
                                        intelligence=mastery, specialist=specialist)
            e.visit.object, e.visit.day, e.visit.level = level + 87, day, hero_level
            r = vm.send_one("es_mana_shrines", "AdventureEnd", e)
            reward = 0 if last == day or mana >= maximum else min(amounts[level], maximum - mana)
            assert r.change.mark == (3 if last != day else 0) and r.change.mana == reward
            week, ai = (day + 6) // 7, rng.randrange(2)
            cost = (100 - 50 * ai) * week
            gold = rng.choice([0, cost - 1, cost, rng.randrange(100000)])
            e = records["AdventureUse"]()
            v = e.offer.visit
            v.object, v.week, v.human = 45, week, 1 - ai
            v.wallet.resources[6] = gold
            r = vm.send_one("wog_monolith_toll", "AdventureUse", e)
            allow = bool(ai or gold >= cost)
            assert r.mode == (3 if ai else 4 if allow else 2)
            assert r.pick == r.options[0].id == r.options[0].proceed == allow
            assert r.options[0].change.payment.change[6] == (-min(gold, cost) if allow else 0)
            assert bool(r.text) != bool(ai)
            if not ai:
                assert r.pictures[0].kind == 6 and r.pictures[0].id == cost
            assert vm.send("StartingTown", records["StartingTown"](ai, 1 - ai, 0)).removeForts
    with vm.profile("wog_no_forts 1"):
        for owner in range(-1, 8):
            for human in range(2):
                r = vm.send("StartingTown", records["StartingTown"](owner, human, 0))
                assert r.removeForts == (owner == -1 or human)

    constants = {key: int(value) for key, value in
                 re.findall(r"!#DC\((\w+)\)\s*=\s*(-?\d+);", ref.script("ids"))}
    with vm.profile("es_neutral_neighborhood", "wog_upgraded_dwellings"):
        map_scan(vm, "es_neutral_neighborhood", 4, 17)
        map_scan(vm, "wog_upgraded_dwellings", 0, 17)
        rows = re.findall(r"\(type\)=\((MON_\w+)\):C([^;]+);", ref.script("es_neutral_neighborhood"))
        assert len(rows) == 16
        for key, data in rows:
            expected = [constants[s[1:-1]] if s.startswith("(") else int(s) for s in data.split("/")]
            e = records["MapSite"](object=17, stage=4, expanded=True)
            r = records["MapSiteResult"]()
            r.recruits[0].unit = constants[key]
            vm.send_one("es_neutral_neighborhood", "MapSite", e, r)
            assert r.action == 7
            for i in range(3):
                assert r.recruits[i + 1].count == expected[i + 3] and r.guards[i + 1].count == expected[i + 6]
                if expected[i + 3]:
                    assert r.recruits[i + 1].unit == expected[i]
                if expected[i + 6]:
                    assert r.guards[i + 1].unit == expected[i]
            e.expanded = False
            r = records["MapSiteResult"]()
            r.recruits[0].unit = constants[key]
            vm.send_one("es_neutral_neighborhood", "MapSite", e, r)
            assert all(slot.unit < 150 for slot in r.recruits[1:] if slot.count)
        # Script 133 draws 0 to 3 for every dwelling before it looks at the unit.
        for roll, level, target, fight in itertools.product(range(4), range(7), range(7), (11999, 12000)):
            e = records["MapSite"](object=17, upgrade=1, level=level, upgradeLevel=target, upgradeFight=fight)
            r = records["MapSiteResult"]()
            r.guards[0].unit, r.guards[0].count = 3, 10
            with vm.draws(roll) as ranges:
                vm.send_one("wog_upgraded_dwellings", "MapSite", e, r)
            replace = roll == 0 and level == target and fight < 12000
            assert ranges == [(0, 3)] and r.action == (7 if replace else 0)
            assert r.recruits[0].unit == int(replace) and r.guards[0].count == 10
            assert r.guards[0].unit == (1 if replace and target >= 4 else 3)
        with vm.draws(0):
            e = records["MapSite"](object=17, upgrade=-1)
            assert not vm.send_one("wog_upgraded_dwellings", "MapSite", e).action


def interactions(vm, ref, rng, cases):
    with vm.profile("es_study_scrolls", "es_disable_necromancy", "es_divest_dwellings",
                    "wog_universal_upgrades", "wog_list_reordering"):
        for level, guild, known in itertools.product(range(1, 6), range(6), range(2)):
            cost = rng.randrange(1, 60)
            e = records["GuildQuote"](view=schema.guildView.names.split().index("scroll"), hero=6, hasBook=True)
            e.student.guild = guild
            e.student.spells[12] = records["StudyScroll"](slot=4, known=known, level=level, mana=cost)
            r = vm.send("GuildQuote", e).lesson
            assert bool(r.offer) == (not known and level <= guild)
            if r.offer:
                assert r.spell == 12 and r.price == cost * cost * 5 and str(r.price).encode() in r.ask
        for skill, rank, disabled in itertools.product(range(28), range(4), range(2)):
            for view in (0, 2):
                press = records["HeroCommand"](view=view, skill=skill, mastery=rank, disabled=disabled,
                                               control=0, down=True, ctrl=True, held=-1)
                r = vm.send_one("es_disable_necromancy", "HeroCommand", press)
                assert bool(r.prompt) == (skill == 12 and rank > 0)
                if r.prompt:
                    assert r.disable != disabled
                    press.phase = 1
                    reply = vm.send_one("es_disable_necromancy", "HeroCommand", press)
                    assert reply.action == 6 and reply.disable == r.disable
        for target, candidate, built in itertools.product((-1, 7), (-1, 8), range(2)):
            e = records["TownUpgrade"](2, candidate, 1, built)
            r = vm.send("TownUpgrade", e, target=target)
            assert r.target == (candidate if built and target < 0 else target)
        for _ in range(cases):
            kind, shift, alt = rng.randrange(2), rng.randrange(2), rng.randrange(2)
            first = rng.randrange(68 if kind else 4)
            selected = rng.randint(first, first + 4)
            # Lines 21-55: only the places below the first visible one. Both go to the head of
            # the whole list: Alt trades places (30-41), Shift moves the others down
            # (OW:O and OW:N with action 1, wog-erm.cpp 3505).
            r = vm.send("Reorder", records["Reorder"](kind, selected, first, shift, alt))
            assert r.action == (0 if first == selected else 1 if alt else 2 if shift else 0)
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
            stats = [rng.randrange(1, 500) for _ in range(4)]
            hp, shots, defense, speed = stats
            r = vm.send("HardBattle", records["HardBattle"](i, level, *stats),
                        hitPoints=hp, shots=shots, defense=defense, speed=speed)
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
        words = (ref.root / "Mods/ERA Scripts/Lang/era scripts.json").read_text("utf-8-sig")
        growth = json.loads(re.search(r'"766": \{\s*"desc": (".*")', words).group(1))
        logs = ref.texts("es_flesheaters")
        for rank, percent in enumerate((2, 4, 6), 1):
            r = vm.send("Description", records["Description"](kind=2, id=6, rank=rank), text=b"Old.")
            assert r.text.decode() == "Old." + growth.replace("@percent@", str(percent))
        ordered = [module for module, _ in vm.order("BattleStrike") if module in
                   ("es_stunning_boars", "es_battle_dwarves", "es_flesheaters")]
        assert ordered == ["es_stunning_boars", "es_battle_dwarves", "es_flesheaters"]

        def stunned(event, chance, roll):
            with vm.draws(*([roll] if chance else [])) as asked:
                r = vm.send_one("es_stunning_boars", "BattleStrike", event).target
                assert asked == ([(0, 99)] if chance else [])
            assert r.endTurn == r.clearAnswers == (roll < chance)
            assert r.cue.effect == (49 if roll < chance else 0)

        hit = records["BattleStrike"](stage=1)
        source, target = hit.impact.source, hit.impact.target
        source.stack.unit, target.stack.unit = mon("BOAR"), mon("PIKEMAN")
        source.active = target.living = 1
        for attack, defense, chance in ((1,101,0),(1,100,1),(50,100,50),(99,100,99),(100,100,100)):
            source.hp, target.hp = attack, defense
            for target.acted, target.retaliations in itertools.product((0,1), (0,1)):
                expected = 0 if target.acted and not target.retaliations else chance
                for roll in sorted({0, max(0, chance-1), min(99, chance), 99}):
                    stunned(hit, expected, roll)
        for i in range(cases):
            e = records["BattleStrike"](stage=1)
            source, target = e.impact.source, e.impact.target
            source.stack.unit, target.stack.unit = mon("BOAR"), mon("BATTLE_DWARF")
            target.hp = rng.randint(1, 150000)
            source.hp = rng.randrange(2 * target.hp)
            source.active, e.impact.ranged = rng.randrange(2), rng.randrange(2)
            target.acted, target.living = rng.randrange(2), rng.randrange(2)
            e.targetMarked = rng.randrange(2)
            target.retaliations = rng.randrange(3)
            r = vm.send_one("es_battle_dwarves", "BattleStrike", e).target
            assert r.defense == (2 if source.active and not e.targetMarked else 0)
            assert r.mark == bool(r.defense) and r.cue.effect == (27 if r.mark else 0)
            amount = source.hp * 100 // target.hp
            eligible = source.active and not e.impact.ranged and target.living and (not target.acted or target.retaliations)
            for roll in (0, 99, rng.randrange(100)):
                stunned(e, min(100, amount) if eligible else 0, roll)
            source.stack.unit = mon("ZOMBIE")
            source.stack.count = 1 + i % 2
            source.name = b"Flesheater" if source.stack.count == 1 else b"Flesheaters"
            e.consumed = rng.randrange(500000)
            source.maximum = source.hp + rng.randrange(500000)
            assert not vm.send_one("es_flesheaters", "BattleStrike", e).source.restore
            target.hp = 0
            r = vm.send_one("es_flesheaters", "BattleStrike", e).source
            expected = min(source.maximum, source.hp + e.consumed) - source.hp
            assert r.restore == (expected if source.hp else 0)
            if r.restore:
                text = logs[f"es.762.battleLog{i % 2}"].replace("@flesheater@", source.name.decode())
                assert r.cue.message == text.replace("@hp@", str(r.restore)).encode("cp1252")
                assert r.cue.effect == 74 and r.cue.sound == b"ANIMDEAD.wav"
            dmg = rng.randrange(1, 40000)
            enemy = rng.choice(["WIGHT", "WRAITH", "ARCTIC_SHARPSHOOTER", "LAVA_SHARPSHOOTER", "PIKEMAN"])
            hit = records["DamageContext"](step=1, base=dmg)
            hit.impact.source.stack.unit = mon("ZOMBIE")
            hit.impact.target.stack.unit = mon(enemy)
            hit.impact.ranged = e.impact.ranged
            reduction = {"ARCTIC_SHARPSHOOTER": 15, "LAVA_SHARPSHOOTER": 20}.get(enemy, 0)
            amount = rng.randrange(2*dmg)
            expected = max(0, amount - dmg * reduction // 100)
            with vm.draws():
                estimate = vm.send("BattleEstimate", records["BattleEstimate"](hit=hit), damage=amount)
                assert estimate.damage == expected
            ghost = enemy in ("WIGHT", "WRAITH")
            for roll in (29, 30):
                with vm.draws(*([roll] if ghost else [])) as asked:
                    r = vm.send_one("es_ghost_block", "BattleDamage", records["BattleDamage"](hit=hit), damage=amount)
                    assert asked == ([(0, 99)] if ghost else [])
                    assert r.pose == (ghost and roll < 30)
                    assert r.damage == (0 if r.pose else expected)
                    assert r.cue.effect == (84 if r.pose else 0) and not r.stop
            hit.step = 2
            hit.impact.kind = rng.randrange(6)
            prey = hit.impact.target
            prey.stack.unit, prey.hp = mon("PIKEMAN"), rng.randint(1, 35000)
            prey.living, prey.clone = rng.randrange(2), rng.randrange(2)
            for hit.stopped in (0, 1):
                r = vm.send_one("es_flesheaters", "BattleDamage", records["BattleDamage"](hit=hit), damage=dmg)
                assert r.consume == (hit.impact.kind in (0, 2) and prey.living
                                     and not prey.clone and not hit.stopped and r.damage >= prey.hp)
            rank, week, count = rng.randrange(4), rng.randint(1, 20), rng.randrange(1, 32768)
            turn = records["Turn"](phase=3, player=0, week=week, weekday=1)
            assert vm.send_one("es_leadership", "Turn", turn).walk == (week > 1)
            turn.subject = 1
            turn.hero.skills[6] = rank
            counts = (0, 1, 49, 50, count, 2147483646, 2147483647)
            for i, size in enumerate(counts):
                slot = turn.army[i]
                slot.unit, slot.count, slot.living = (1 if size else -1), size, target.living
            r = vm.send_one("es_leadership", "Turn", turn)
            assert not r.walk
            for i, size in enumerate(counts):
                extra = size * rank * 2 // 100 if week > 1 and target.living else 0
                assert r.army[i].count == min(2147483647 - size, extra)
            turn.weekday = 2
            assert not any(t.count for t in vm.send_one("es_leadership", "Turn", turn).army)

        for flags in itertools.product(range(2), repeat=8):
            ranged, blocked, machine, hero, disabled, count, alive, target = flags
            e = records["BattleStrike"]()
            e.impact.ranged = ranged
            source, victim = e.impact.source, e.impact.target
            source.freeAttack, source.siege = blocked, machine
            source.stack.life, victim.stack.life = (1 if alive else 2), (1 if target else 2)
            victim.hero, victim.disabled, victim.retaliations = (0 if hero else -1), disabled, count
            victim.stack.unit = mon("LIZARD_WARRIOR" if ranged else "GNOLL_MARAUDER")
            shoot = vm.send_one("es_lizard_warriors", "BattleStrike", e).response
            preempt = vm.send_one("es_gnoll_marauders", "BattleStrike", e).response
            ok = alive and target and count and not disabled
            assert shoot == (ok and ranged and (not blocked or hero))
            assert preempt == (ok and not ranged and not blocked and not machine)
            source.stack.unit = victim.stack.unit
            assert not vm.send_one("es_gnoll_marauders", "BattleStrike", e).response
        dwellings = schema.turnWalk.names.split().index("dwellings")
        stock = schema.turnSubject.names.split().index("stock")
        for phase, day in itertools.product(range(5), range(1, 8)):
            e = records["Turn"](phase=phase, weekday=day)
            r = vm.send_one("es_military_duty", "Turn", e)
            assert (r.walk, r.compare) == ((dwellings, mon("BLOOD_DRAGON"))
                                           if day == 7 and phase == 3 else (0, 0))
        for flags in itertools.product(range(2), repeat=5):
            upgraded, original, faction, base, better = flags
            for value, limit in ((11999, 12000), (12000, 12000), (12000, 12001), (11999, -1)):
                e = records["Turn"](phase=3, weekday=7, subject=stock)
                slot = e.stock
                slot.basic, slot.upgraded = 30, 31
                slot.unit = (30 + upgraded) if original else 80
                slot.townType, slot.faction = 1, faction
                slot.basicBuilt, slot.upgradeBuilt = base, better
                slot.fight, slot.comparison = value, limit
                slot.count = 8
                allowed = original and faction and value < (12000 if limit < 0 else limit)
                allowed = allowed and (better or base and not upgraded)
                for population in (0, 32759, 32760):
                    slot.basicCount = slot.upgradedCount = population
                    r = vm.send_one("es_military_duty", "Turn", e)
                    expected = "upgraded" if better else "basic"
                    if population > 32759:
                        expected = "hold"
                    assert schema.stockOrder.names.split()[r.send] == (expected if allowed else "none")


def magic(vm, ref, rng, cases):
    # Component tooltips in 2.306 differ from the actual commands.
    chances = list(map(int, re.findall(r"!!VRy9&y1[1-4]>0:\+(\d+);",
                                       ref.script("es_critical_sorcery"))))
    assert chances == [5, 10, 15, 50]
    with vm.profile("es_mana_arrow", "es_critical_sorcery",
                    "es_enhanced_resistance", "es_elemental_suppression"):
        items = (76, 77, 78, 139)

        def resolve(hit, amount, roll):
            order = vm.order("BattleDamage")
            assert [name for name, _ in order] == ["es_critical_sorcery", "es_enhanced_resistance"]
            with vm.draws():
                estimate = vm.send("BattleEstimate", records["BattleEstimate"](hit=hit), damage=amount).damage
            crit = False
            draws = [roll] if amount > 0 and hit.caster.hero >= 0 else []
            with vm.draws(*draws) as asked:
                for name, _ in order:
                    r = vm.send_one(name, "BattleDamage", records["BattleDamage"](hit=hit), damage=amount)
                    amount = r.damage
                    if r.cue.effect:
                        assert r.cue.effect == 82 and r.cue.delay == 100 and not crit
                        crit = True
                assert asked == [(0, 99)] * len(draws)
            return amount, crit, estimate

        for item, bonus in zip(items, chances):
            title = records["Description"](kind=1, id=item)
            text = vm.send("Description", title, text=b"{Item}").text
            assert text.startswith(b"{Item}") and re.findall(rb"(\d+)%", text) == [str(bonus).encode()]
            for roll in (bonus-1, bonus):
                hit = records["DamageContext"](spell=17, base=13)
                hit.caster.worn[0] = hit.caster.worn[18] = item
                assert resolve(hit, 13, roll) == ((19, True, 13) if roll < bonus else (13, False, 13))
        for i in range(cases):
            e = records["BattleCast"]()
            c = e.cast
            c.spell, c.mastery = 15, 3
            c.mana, c.power, learned = rng.randrange(500), rng.randrange(100), i % 4
            c.schools[(i//4) % 4] = learned
            c.factor, c.effect[learned] = 10, rng.randrange(1000)
            c.level, c.spellSpecialty = rng.randint(1, 74), rng.choice((-1, 15))
            r = vm.send_one("es_mana_arrow", "BattleCast", e, creature=-1)
            proposed = (c.power * c.mana) // 2 + max(learned, 1) * c.mana
            standard = c.power * c.factor + c.effect[learned]
            if c.spellSpecialty == 15:
                proposed += (proposed * c.level) // 20
                standard = standard * 3 // 2
            assert r.charge == (proposed if proposed > standard else 0)
            assert not r.prompt if r.charge == 0 else str(proposed).encode() in r.prompt
            assert (r.effect, r.flashes) == ((64, 2) if r.charge else (0, 0))

            hit = records["DamageContext"](spell=rng.randrange(70), base=rng.randrange(12000))
            h, g = hit.caster, hit.guard
            h.hero, g.hero = rng.randrange(-1, 1), rng.randrange(-1, 1)
            h.skills[25], g.skills[26] = rng.randrange(4), rng.randrange(4)
            h.specialty, g.specialty = rng.choice((-1, 25)), rng.choice((-1, 26))
            for side, choices in ((h, items), (g, (57, 58, 59))):
                for slot, item in enumerate(choices):
                    side.worn[slot] = rng.choice((-1, item))
            amount, roll = rng.randrange(1 + hit.base * 2), rng.randrange(100)
            chance = (h.skills[25] + (h.specialty == 25)) * 10 + sum(
                c for item, c in zip(items, chances) if item in h.worn)
            critical = bool(amount and h.hero >= 0 and roll < chance)
            raw = (amount * 3 // 2) if critical else amount
            rank = g.skills[26] + (g.specialty == 26) + sum(i for i, item in enumerate((57, 58, 59), 1) if item in g.worn)
            block = rank * hit.base // 20 if g.hero >= 0 else 0
            assert resolve(hit, amount, roll) == (max(0, raw - block), critical, max(0, amount - block))
        for args in itertools.product(range(4), *([range(2)] * 4)):
            e = records["BattleDeploy"](stage=3)
            hero, other = e.leaders
            hero.id, other.id = 1, 2
            hero.specialty = 11 if args[1] else -1
            hero.skills[11] = args[0]
            hero.worn[63:66] = args[2:]
            hero.skills[14:18] = (3, 2, 1, 0)
            other.skills[14:18] = (1, 2, 3, 0)
            # Vary the second hero's strength to expose all bonuses, including
            # those above the highest school rank, and reverse the advantage.
            for opposing in range(9):
                other.skills[11] = min(3, opposing)
                other.specialty = 11 if opposing > 3 else -1
                other.worn[63:66] = (opposing in (5, 6, 7, 8), opposing in (6, 8), opposing >= 7)
                difference = sum(args) + args[-1] - opposing
                expected = [0] * 56
                side = int(difference > 0)
                for school in range(14, 18):
                    expected[side * 28 + school] = -min(e.leaders[side].skills[school], abs(difference))
                r = vm.send_one("es_elemental_suppression", "BattleDeploy", e)
                assert list(r.skillChanges) == expected
        other.id = -1
        assert not any(vm.send_one("es_elemental_suppression", "BattleDeploy", e).skillChanges)
        other.id, e.stage = 2, 1
        assert not any(vm.send_one("es_elemental_suppression", "BattleDeploy", e).skillChanges)

    # A shield that removes all damage precludes a later critical hit.
    # Santa replaces the surviving amount after both, even if loaded first.
    with vm.profile("ac_santa_guards", "es_enhanced_resistance", "es_critical_sorcery"):
        order = vm.order("BattleDamage")
        assert [name for name, _ in order] == ["es_enhanced_resistance", "es_critical_sorcery", "ac_santa_guards"]
        hit = records["DamageContext"](spell=16, base=120, selection=-1)
        hit.guard.skills[26] = 3
        hit.impact.source.stack.unit, hit.impact.source.stack.count = 173, 11
        hit.caster.hero = -1
        for amount, expected in ((18, 0), (19, 55)):
            with vm.draws():
                estimate = vm.send("BattleEstimate", records["BattleEstimate"](hit=hit), damage=amount)
                for name, _ in order:
                    amount = vm.send_one(name, "BattleDamage", records["BattleDamage"](hit=hit), damage=amount).damage
                assert amount == estimate.damage == expected
        hit.caster.hero, hit.impact.source.stack.unit = 0, -1
        with vm.draws():
            amount = 18
            for name, _ in order:
                amount = vm.send_one(name, "BattleDamage", records["BattleDamage"](hit=hit), damage=amount).damage
            assert amount == 0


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
        # Without Third Class, the victory record and its new owner both
        # use 881. Experience exchange and Commanders are absent here.
        for arriving, owner in ((False, 0), (True, 5)):
            actor = records["CampaignActor"](hero=0, owner=owner, human=not arriving,
                                            localPlayer=not arriving, arriving=arriving)
            transfer = vm.send("CampaignHero", records["CampaignHero"](actor=actor))
            assert transfer.primary and not transfer.scholar and not transfer.commander
        title = records["Description"](kind=2, id=8, rank=1, rankName=b"Apprenti")
        assert vm.send("Description", title).text.startswith(b"{Apprenti skill 8}")
        for (index, draw), stat in gains.items():
            for difficulty, gate in itertools.product(range(5), range(4)):
                e = records["HeroLevel"](phase=2, profession=index, level=10, difficulty=difficulty, owned=1)
                e.room[:] = (99,)*4
                with vm.draws(gate, *[draw] * (gate < difficulty)) as asked:
                    result = vm.send_one("es_trained_ai", "HeroLevel", e)
                assert asked == [(0, 3), (0, 5)][:1 + (gate < difficulty)]
                assert list(result.gains) == [int(i == stat and gate < difficulty) for i in range(4)]
                assert result.credit == 0
                if gate < difficulty:
                    e.room[stat] = 0
                    with vm.draws(gate, draw):
                        capped = vm.send_one("es_trained_ai", "HeroLevel", e)
                    assert capped.action == 0 and not any(capped.gains)
        for n in range(4):
            e = records["HeroLevel"](phase=2, human=1, level=10, scholar=n, difficulty=4, owned=1)
            result = vm.send_one("es_custom_primary", "HeroLevel", e)
            assert not any(result.gains) and result.credit == (100, 125, 150, 200)[n]
        for i in range(cases):
            e = records["StudyMovement"](rng.randrange(5000), rng.randrange(4),
                                          rng.randrange(2), rng.randrange(7), rng.randrange(1, 9),
                                          rng.randrange(1, 30), rng.randrange(20))
            allow = (e.survivors > 1 and (not e.limit or e.level < e.limit)
                     and e.movement > 0 and (e.learning > 0 or bool(e.inTown and e.buildings)))
            award = 10 * e.learning + (5 + e.learning) * e.inTown * e.buildings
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
        r = vm.send("Combination", records["Combination"](3), product=-1)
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
        def claim(hall, total, human, difficulty):
            e = records["TownClaim"](name=b"Town", hall=hall, human=human, difficulty=difficulty)
            e.former.player, e.incoming.player = 5, 0
            e.halls[hall-1] = 1
            rest, single = divmod(total-hall, 4)
            e.halls[3] += rest
            if single:
                e.halls[single-1] += 1
            return e

        def spoils(e):
            return vm.send_one("es_treasuries", "TownClaim", e)

        # The calculation keeps its full precision on both sides of the
        # ERM signed product limit, including a full treasury at 100 percent.
        for gold in (21474836, 21474837, 2147483647):
            e = claim(4, 4, 1, 0)
            e.former.resources[6] = gold
            assert spoils(e).transfer.amount[6] == gold
        for difficulty, ratio in enumerate(ratios):
            for bars in (-3, -2, -1, 0, 1, 2, 3):
                e = claim(4, 4, 1, difficulty)
                e.former.resources[6], e.former.resources[7] = 100, bars
                taken = spoils(e).transfer.amount
                assert taken[6] == ratio and taken[7] == max(0, bars) * ratio // 100
        e = claim(2, 6, 1, 2)
        e.former.resources[6], e.visible = 1001, 1
        for blocker in ("gift", "tyrant", "recapture", "allied"):
            setattr(e, blocker, 1)
            assert not spoils(e).transfer.enabled
            setattr(e, blocker, 0)
        e.former.player = -1
        assert not spoils(e).transfer.enabled
        e.former.player = 5
        e.incoming.resources[6] = 2147483647 - 189
        assert not spoils(e).transfer.enabled
        e.incoming.resources[6] -= 1
        r = spoils(e)
        assert r.transfer.enabled and r.transfer.amount[6] == 190 and b"Town" in r.message
        e.visible = 0
        assert not spoils(e).message
        def recruit(unit, fight, count):
            e = records["Workforce"]()
            e.defenders.slots[3].unit = unit
            e.defenders.slots[3].count = count
            e.defenders.fight[3] = fight
            e.defenders.names[3].value = b"units"
            r = vm.send_one("es_peons", "Workforce", e)
            assert all(not choice.label for index, choice in enumerate(r.offers) if index != 3)
            assert r.source == (2 if count else 1)
            return r.offers[3].wage

        for count in (1000, 1001, 42949, 42950):
            wages = recruit(132, 50000, count)
            assert wages == 1000 * count
            town = records["TownIncome"](2, 0, wages, 2, 1000)
            income = vm.send("TownIncome", town, total=town.base)
            assert income.total == (1000 + wages) * 11 // 10
        for i in range(cases):
            total = rng.randint(4, 192)
            e = claim(rng.randint(1, 4), total, rng.randrange(2), rng.randrange(5))
            for j in range(8):
                e.former.resources[j] = rng.randrange(1 << 31)
            r = spoils(e)
            portion = (100 * e.hall) // total
            if e.human:
                portion = portion * ratios[e.difficulty] // 100
            assert list(r.transfer.amount) == [n * portion // 100 for n in e.former.resources]
            assert all(0 <= n <= have for n, have in zip(r.transfer.amount, e.former.resources))

            unit = 139 if i % 2 else rng.randrange(139)
            fight, count = rng.randrange(5000), rng.randrange(1000)
            wages = recruit(unit, fight, count)
            assert wages == fight * (5 if unit == 139 else 1) * count // 50
            e = records["TownIncome"](rng.randint(1, 4), rng.randrange(2), wages,
                                      rng.randrange(36), 0)
            r = vm.send("TownIncome", e, total=e.base)
            assert r.total == (e.base + e.workers) * (100 + 5 * e.estates) // 100
        for width, underground in itertools.product(range(36, 253, 36), range(2)):
            r = vm.send("MineReserve", records["MineReserve"](width, underground))
            base = (width // 36 + underground) * 10
            assert (r.minimum, r.maximum) == (base, 2 * base)
        for resource, rate in enumerate([2, 1, 2, 1, 1, 1, 1000]):
            assert vm.send("MineInfo", records["MineInfo"](resource, 29)).amount == 29 * rate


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
        source = ref.script("es_hostile_ai")
        only, _, near = re.search(r"!!AI:S-1/(\d)/.*?!!UN:S\(x\)/\(y\)/\(z\)/(\d)/(\d);", source, re.S).groups()
        assert only == "3"  # the release assigned every target to Green
        for neutral, human, player, rival in itertools.product(range(2), range(2), range(8), range(2)):
            if neutral and human: continue
            r = vm.send("AITown", records["AITown"](neutral, human, player, rival))
            value = 500000 if neutral else 5000000 if human else 0
            if not rival: value = 0
            assert (r.value, r.radius) == (value, int(near) if value else 0)
        for i in range(cases):
            e = records["CityCapacity"](rng.randrange(7), rng.randrange(9), rng.randint(1, 90),
                                        *(rng.randrange(2) for _ in range(4)))
            factor = 4 if e.castle else 3 if e.citadel else 2
            limit = (e.growth * factor // 2) * 3
            secondary = (e.town, e.tier) in {(1, 4), (3, 2)}
            if e.secondHorde if secondary else e.horde:
                limit += horde.get((e.town, e.tier), 0)
            result = vm.send("CityCapacity", e, limit=32767)
            assert result.limit == limit


def monster_loot(mon, total, fled, hero, mithril, draw):
    """Option 768, lines 118 to 191 and 244 to 246, one after another."""
    y = dict.fromkeys(range(1, 24), 0)
    y[14] = {38: 1, 111: 5, 60: 3, 94: 4}.get(hero, 6 if hero in (15, 70, 52, 79, 84, 18, 47, 142, 143) else -1)
    if 0 <= y[14] < 6:
        y[15] = draw(1, 10)
    if fled:
        total //= 2
    y[4] = total // 24
    if mon in (16, 17) or y[14] == 6:
        y[4] = total // 18
    if mon == 116:
        y[4] = total // 10
    if mon in (26, 27, 68, 69, 82, 83, 132, 133, 134, 135, 151, 154, 155, 196):
        y[4] = total // 12
    y[11] = draw(0, 4)
    if total < 4000:
        y[11] = draw(0, 3)
    if total < 2000:
        y[11] = draw(0, 2)
    if y[15] >= 4:
        y[11] = 3
    if y[11] == 0 and mon != 116:
        y[4] = total // 18
    if y[11] == 4:
        y[12] = draw(1, 2)
    if mon in (22, 23):
        y[11] = 1
    if mon in (32, 33):
        y[11] = 2
    if mon == 116:
        y[11] = 0
    if mon in (34, 35, 36, 37, 52, 53, 82, 83, 117, 120, 121, 130, 131, 133, 134, 135, 136, 151, 155, 158, 193):
        y[11] = 3
    if y[11] == 4 and y[12] == 2 or y[11] == 2:
        y[5] = 2
    y[7] = total // 1000
    for least, part, more in ((5, 4000, 4), (9, 8000, 7), (15, 16000, 11), (20, 32000, 16), (30, 64000, 23),
                              (50, 128000, 37), (100, 256000, 69), (200, 512000, 135)):
        if y[7] >= least:
            y[7] = total // part + more
    if mon in (22, 23, 32, 33):
        y[7] = y[7] * 2 + 1
    y[7] = min(y[7], 250)
    if y[11] == 4:
        y[7] //= 2
    if y[11] in (0, 3) or y[7] < 1:
        y[5] = -1
    if y[11] >= 3:
        y[8] = draw(1, 5) if mithril else draw(1, 4)
        if total < 10000:
            y[8] = draw(1, 4)
        y[8] += y[8] >= 2
        y[8] += y[8] >= 6
    if y[11] == 3 and y[15] >= 4 and 0 <= y[14] < 6:
        y[8] = y[14]
    y[13] = {52: 1, 53: 1, 130: 1, 131: 1, 158: 1, 82: 3, 83: 3, 135: 3, 155: 3, 133: 4, 117: 5, 151: 5}.get(mon, 0)
    if y[11] >= 3 and y[13] > 0:
        y[8] = y[13]
    if y[11] >= 3 and y[8] < 7:
        y[9] = y[7] // 2
    if y[11] >= 3 and y[13] > 0:
        y[9] = y[7] + 1
    if y[14] >= 0 and y[8] == y[14]:
        y[9] += y[9] // 5 + 1
    if mithril:
        magic = mon in (34, 35, 36, 37, 120, 121, 134, 136, 193)
        if magic:
            y[8] = 7
        if y[8] == 7:
            y[9] = y[7] // 10
        if magic:
            y[9] = y[7] // 8 + 1
    if y[9] < 1 or y[11] < 3:
        y[8] = -1
    given = [0] * 8
    if y[4] < 1:
        return given
    given[6] += y[4]
    if y[5] >= 0 and y[7] > 0:
        given[y[5]] += y[7]
    if y[8] >= 0 and y[9] > 0:
        given[y[8]] += y[9]
    return given


def monsters(vm, ref, rng, cases):
    # Read the exceptional Fortress/Conflux paths separately from the port.
    source = ref.script("es_high_level_monsters")
    rules = [(int(a), int(b), int(c)) for a, b, c in re.findall(
        r"VR\(newMon\)&\(mon\)=(\d+)/\(newMon\)=(\d+):S(\d+);", source)]
    assert len(rules) >= 40
    with vm.profile("es_high_level_monsters", "es_monster_artifacts"):
        loot_module = "es_monster_artifacts"
        upgrade_module = "es_high_level_monsters"
        map_scan(vm, loot_module, 2, 54)
        for day, first, phase in ((1, True, 3), (2, True, 3), (1, False, 3), (1, True, 1)):
            with vm.draws():
                task = vm.send_one(upgrade_module, "Turn", records["Turn"](day=day, first=first, phase=phase))
            if day == 1 and first and phase == 3:
                selector = task.objects.rows[0]
                assert task.walk == 4 and task.objects.count == 1 and task.objects.replace
                assert (selector.kind, selector.subtype, selector.exposedOnly) == (54, -1, True)
            else:
                assert not task.walk

        def promotion(unit, stack):
            turn = records["Turn"](day=1, first=True, phase=3, subject=3, monster=stack)
            turn.site.kind, turn.site.subtype = 54, unit
            return vm.send_one(upgrade_module, "Turn", turn)

        def quote(unit, stack):
            answer = promotion(unit, stack)
            assert answer.monster.action in (0, 1) and not answer.monster.keepLoot
            return answer.compare if answer.monster.action else -1

        def scaled(unit, count, value, target, other):
            band = records["TurnMonster"](count=count, fight=value, target=target, comparison=other)
            with vm.draws():
                answer = promotion(unit, band)
            assert answer.monster.action == 2 and answer.monster.keepLoot
            return answer.monster.count

        relic = schema.siteQuality.names.split().index("relic")
        action = schema.siteAction.names.split().index("artifact")
        for i in range(cases):
            mon, tier = rng.randrange(145), rng.randrange(7)
            roll = 1 + i % 100
            e = records["TurnMonster"](count=rng.randint(1, 4095), tier=tier, mood=i % 11,
                                       noGrowth=i % 4 == 0, custom=i % 13 == 0, target=-1)
            limit = min(6 - tier, 3)
            eligible = (roll <= 25 and not e.custom and not (e.noGrowth and e.count == 1)
                        and 0 < e.mood < 10 and mon <= 129 and mon not in (116, 117))
            values, ranges = [roll], [(1, 100)]
            if eligible:
                values.append(rng.randint(0, limit))
                ranges.append((0, limit))
            offset = 2 * values[-1] if eligible else 0
            with vm.draws(*values) as asked:
                proposed = quote(mon, e)
                assert asked == ranges
            target = -1
            if offset:
                target = mon + offset
                for creature, old, new in rules:
                    if creature == mon and target == old:
                        target = new
            assert proposed == target, (mon, offset, target, proposed)

            band = records["SiteMonster"](e.count, rng.randint(1, 5000), e.mood)
            drop = records["MapSite"](stage=2, object=54, monster=band, artifact=0 if i % 7 == 0 else -1)
            loot = 1 + (i * 13) % 100
            with vm.draws(loot) as asked:
                r = vm.send_one(loot_module, "MapSite", drop)
                assert asked == [(1, 100)]
            quality = sum(band.count * band.gold >= n for n in (1000, 3000, 12000, 40000))
            if loot > 25 or not band.mood or drop.artifact >= 0:
                quality = 0
            assert r.quality == (relic if quality == 4 else quality)
            assert r.action == (action if quality else 0)
            n, fv, bigger = rng.randint(1, 4095), rng.randint(1, 30000), rng.randint(1, 60000)
            result = scaled(mon, n, fv, target if target >= 0 else (mon + 1) % 145, bigger)
            assert result == (3 * n * fv + 2 * bigger) // (3 * bigger) % 4096
        # 745:35-48. The initial roll precedes all eligibility checks. Only
        # a fixed single creature is protected by its quantity (9000:1909).
        for count, fixed, mood, roll, target in ((0, True, 4, 25, 6), (1, True, 4, 25, -1),
                                                  (1, False, 4, 25, 6), (9, False, 4, 26, -1),
                                                  (9, False, 0, 25, -1), (9, False, 10, 25, -1)):
            e = records["TurnMonster"](count=count, mood=mood, noGrowth=fixed, target=-1)
            with vm.draws(*([roll, 3] if target >= 0 else [roll])) as asked:
                assert quote(0, e) == target
                assert asked == ([(1, 100), (0, 3)] if target >= 0 else [(1, 100)])
        for mood, roll, item, quality in ((0, 25, -1, 0), (10, 25, -1, relic), (4, 26, -1, 0),
                                          (4, 25, 0, 0), (4, 25, 123, 0)):
            e = records["MapSite"](stage=2, object=54, artifact=item,
                                   monster=records["SiteMonster"](200, 200, mood))
            with vm.draws(roll) as asked:
                assert vm.send_one(loot_module, "MapSite", e).quality == quality
                assert asked == [(1, 100)]
        # The conditional round-up (745:101) and twelve-bit quantity written by MO:G.
        for n, fv, bigger, count in ((1, 1, 4, 0), (1, 1, 3, 1), (2048, 2, 1, 0), (2049, 2, 1, 2)):
            assert scaled(0, n, fv, 6, bigger) == count
        assert scaled(1, 4095, 0, 3, 5) == 4095 and scaled(1, 4095, 5, 3, 0) == 4095
        for land in (0, 1):
            with vm.draws():
                r = vm.send_one(loot_module, "MapScan", records["MapScan"](stage=2, land=land))
            # 769, lines 125 and 129. The class is chosen by the game's own draw.
            assert r.attempts == 100
            assert {art for art, excluded in enumerate(r.excluded) if excluded} == (
                {70, 72, 90, 98} | ({71, 123, 136} if land else set()))
    ini, = ref.sources("es_letting_go")
    percentages = dict((int(k), int(v)) for k, v in re.findall(
        r"^(\d+)=(\d+)", ini.with_suffix(".ini").read_text(), re.M))
    with vm.profile("es_letting_go"):
        for i in range(cases):
            e = records["AdventureEnd"](specialty=21 if i % 2 else -1, experienceRoom=2147483647)
            band = e.encounter
            band.outcome, band.count, band.hp = 3, rng.randint(1, 400), rng.randint(1, 1000)
            band.learning, e.progress.difficulty = i % 4, i % 5
            e.visit.level, e.visit.human = rng.randint(1, 45), True
            words = [rng.randint(1, 3) for _ in range(3)]
            # Lines 55 to 75 (0x63EA58 holds 5, 10 and 15 percent) and 77 to 83.
            xp = band.count * band.hp * percentages[1 + e.progress.difficulty] // 100
            learning = 5 * band.learning
            if e.specialty == 21:
                learning = learning * (100 + 5 * e.visit.level) // 100
            with vm.draws(*(words if xp else ())) as ranges:
                r = vm.send_one("es_letting_go", "AdventureEnd", e)
            assert r.change.experience == xp * (100 + learning) // 100
            if xp:
                assert (r.picture.kind, r.picture.id) == (17, r.change.experience)
                assert ranges == [(1, 3)] * 3
                parts = {k: ref.say(f"es.878.{k}{n}").decode("cp1252")
                         for k, n in zip(("person", "enemy", "exp"), words)}
                assert r.text == ref.say("es.878.dlg", **parts)
                e.experienceRoom = r.change.experience - 1
                with vm.draws():
                    assert not vm.send_one("es_letting_go", "AdventureEnd", e).change.experience
    ids = {key: int(value) for key, value in re.findall(r"!#DC\((\w+)\)\s*=\s*(-?\d+);", ref.script("ids"))}
    with vm.profile("es_monster_resources"):
        def encounter(creature, count, price, hero=0, human=True):
            e = records["AdventureEnd"](name=b"Hero%1")
            e.visit.hero, e.visit.human = hero, human
            e.encounter.outcome, e.encounter.creature = 1, creature
            e.encounter.count, e.encounter.price = count, price
            e.encounter.name, e.encounter.artifact = b"Golem", -1
            return e

        def reward(e):
            return vm.send_one("es_monster_resources", "AdventureEnd", e)

        # 768:98 skips free troops before any roll. At 191 the script has
        # rolled everything but awards no bonus resource without gold.
        for outcome, price, artifact in ((1, 0, -1), (0, 100, -1), (2, 100, -1), (1, 100, 7)):
            free = encounter(22, 1, price, 38)
            free.encounter.outcome, free.encounter.artifact = outcome, artifact
            with vm.draws() as ranges:
                empty = reward(free)
            assert not ranges and not any(empty.change.payment.change) and not empty.search.mode
        for unit, values in ((22, (0, 0, 1)), (82, (0, 0, 1, 1, 1))):
            cheap = encounter(unit, 1, 1)
            with vm.draws(*values) as ranges:
                empty = reward(cheap)
            assert ranges == [(0, 4), (0, 3), (0, 2)] + ([(1, 4)] * 2 if unit == 82 else [])
            assert not any(empty.change.payment.change) and not empty.search.cost and not empty.search.mode
        names = re.findall(r"y-2=(\d+)", ref.script("es_monster_resources"))
        heroes = sorted({int(n) for n in names})
        assert len(heroes) == 13
        rich = [16, 17, 22, 23, 26, 27, 32, 33, 34, 52, 68, 82, 116, 117, 120, 130, 132, 133, 134, 151, 154, 158, 193, 196]
        for i in range(4 * cases):
            mon = rng.choice(rich) if i % 3 else rng.randrange(197)
            e = encounter(mon, rng.randint(1, 400), rng.randint(1, 7000),
                          rng.choice(heroes) if i % 5 else 0, i % 4 != 0)
            e.movement, e.mithril = rng.choice((0, 499, 500, 1500)), rng.randrange(2)
            band = e.encounter
            band.outcome = 3 if i % 2 else 1
            wanted, values = [], []
            def draw(low, high):
                wanted.append((low, high))
                values.append(rng.randint(low, high))
                return values[-1]
            fled = band.outcome == 3
            loot = monster_loot(mon, band.count * band.price, fled, e.visit.hero, e.mithril, draw)
            with vm.draws(*values) as ranges:
                r = reward(e)
            actual = list(r.change.payment.change)
            assert ranges == wanted and actual == loot, (mon, e.visit.hero, loot, actual)
            offer = r.search
            if not any(loot):
                assert not offer.cost and not offer.mode
                continue
            # Lines 197 to 236. The computer takes it when that costs less than 500 points.
            assert offer.cost == min(500, e.movement)
            if e.visit.human:
                assert offer.mode == 3 and offer.prompt == ref.say("es.768.ask", mon="Golem")
                options = offer.options
                assert options[0].label == ref.say("es.768.opt1", movement=e.movement)
                assert [x.label for x in options][1:] == [ref.say(f"es.768.opt{n}") for n in (2, 3, 4)]
                assert [(x.accept, x.preference) for x in options] == [(1, 0), (0, 2), (1, 1), (0, -1)]
                assert r.text == ref.say("es.768.fled" if fled else "es.768.defeated", mon="Golem", hero="Hero%1")
                for e.preference, mode, focus in ((1, 1, 0), (-1, 2, 0), (2, 3, 1)):
                    with vm.draws(*values):
                        remember = reward(e).search
                    assert (remember.mode, remember.focus) == (mode, focus)
            else:
                assert offer.mode == (1 if e.movement < 500 else 2) and not offer.prompt and not r.text
    calls = [args.split("/") for args in re.findall(r"!!FU7912&\(wogOption\):P([^;]+);",
                                                     ref.script("es_neutral_exchange"))]
    assert len(calls) == 6
    with vm.profile("es_neutral_exchange", "es_bargaining"):
        def exchange(event):
            with vm.draws() as drawn:
                proposal = vm.send_one("es_neutral_exchange","AdventureUse",event)
            assert not drawn
            return proposal

        kinds = schema.visitOperation.names.split()
        for i in range(2 * cases):
            args = [ids[n[1:-1]] if n[0] == "(" else int(n) for n in calls[i % 6]]
            subtype, created = args[0], args[7]
            sources = [(args[k], args[k + 1], args[8 + k // 2]) for k in (1, 3, 5) if args[k] >= 0]
            e = records["AdventureUse"](name=b"Rion")
            visit = e.offer.visit
            visit.object, visit.subtype, visit.human = 17, subtype, i % 2
            for slot in visit.army:
                slot.unit = rng.choice([s[0] for s in sources] + [12, 144, -1])
                slot.count = rng.randrange(1, 60)
            r = exchange(e)
            # Lines 38 to 47 with the engine's 32 bit floats.
            totals = [sum(t.count for t in visit.army if t.unit == s[0]) for s in sources]
            f = lambda x: c.c_float(x).value
            total = f(0)
            for n, (_, per, given) in zip(totals, sources):
                total = f(total + f(f(n * given) / per))
            if total < 1:
                assert not r.mode
                continue
            assert r.mode == schema.adventureMode.names.split().index("confirm")
            yes, no = r.options
            assert r.pick == yes.id == 1 and no.id == 2 and yes.proceed and no.proceed
            assert not any(t.kind for t in no.change.army)
            last = [max((k for k in range(7) if visit.army[k].unit == s[0]), default=-1) for s in sources]
            target = next(k for k in last if k >= 0)
            incoming = yes.change.army[target]
            assert incoming.unit == created and incoming.count == int(total), (subtype, totals, incoming.count, total)
            hero = {} if subtype in (79, 98) else {"hero": "Rion"}
            form = "unit" if incoming.count == 1 else "units"
            assert r.text == ref.say(f"es.775.dwell{subtype}", num=incoming.count, mon=f"{form} {created}", **hero)
            for j, slot in enumerate(visit.army):
                matched = slot.unit in [s[0] for s in sources]
                assert kinds[yes.change.army[j].kind] == ("convert" if j == target else "dismiss" if matched else "unchanged")
            # Lines 70 to 76: the troops given away are the pictures.
            given = [(s[0], n) for s, n in zip(sources, totals) if n]
            assert [(p.id & 65535, p.id >> 16) for p in r.pictures if p.kind == 21] == given

        e = records["AdventureUse"](name=b"Rion")
        visit = e.offer.visit
        visit.object, visit.subtype = 17, 79
        for count, result, form in [(3, 1, "unit"), (8, 3, "units")]:
            visit.army[0].unit, visit.army[0].count = ids["MON_BOAR"], count
            r = exchange(e)
            incoming = r.options[0].change.army[0]
            assert incoming.count == result and r.text == ref.say("es.775.dwell79", num=result, mon=f"{form} {incoming.unit}")
        # A Troll Bridge rounds 786427 + 55/56 up in e1 before copying to y10.
        visit.army[0].count = 2097139
        visit.army[1].unit, visit.army[1].count = ids["MON_NOMAD"], 2
        r = exchange(e)
        assert r.options[0].change.army[0].count == 786428
        assert r.pictures[0].id == c.c_int32((2097139 << 16) | ids["MON_BOAR"]).value
        visit.army[0].banners = 1
        assert not exchange(e).mode
        visit.army[1].count = 7
        r = exchange(e)
        assert not r.options[0].change.army[0].kind and r.options[0].change.army[1].count == 3
        assert r.pictures[0].id == (7 << 16) | ids["MON_NOMAD"]
        visit.object = 20
        assert not exchange(e).mode
        for rank, artifacts in itertools.product(range(4), repeat=2):
            e = records["AdventureQuery"](purpose=schema.queryPurpose.names.split().index("terms"),
                                          mastery=rank,artifacts=artifacts)
            with vm.draws():
                r = vm.send_one("es_bargaining","AdventureQuery",e)
                assert r.handled and r.value == 10 * (rank + artifacts) and not r.mood
                e.offer.visit.object = 54
                for e.disposition in (0,1,7,31):
                    r = vm.send_one("es_bargaining","AdventureQuery",e)
                    assert r.mood == (10 if e.disposition else 0)
                e.purpose = 1
                assert not vm.send_one("es_bargaining","AdventureQuery",e).handled


def hero_meetings(vm, ref, rng, cases):
    exchange, upgrades, army = "es_experience_exchange", "es_external_upgrades", "es_balanced_army"
    multiplier = int(re.search(r"VRy2:\*(\d+) \*y1;", ref.script(exchange))[1])
    budget = int(re.search(r"VRy10:S(\d+);", ref.script(army))[1])
    assert "VR(coef:y):S(diff) -1;" in ref.script(upgrades)
    assert "UN:P764/(FALSE)" in ref.script("es")
    with vm.profile(exchange, upgrades, army):
        assert not vm.send("StartingArmy", records["StartingArmy"]()).budget
        for i in range(cases):
            e = records["HeroLevel"](phase=2, scholar=i % 4, level=rng.randint(1, 74))
            bank = vm.send_one("es_experience_exchange", "HeroLevel", e).lessons
            assert bank == multiplier * e.level * e.scholar
            e = records["ShareExperience"](credit=bank, mastery=rng.randrange(4),
                movement=rng.randrange(2500), available=rng.randrange(2500), human=i % 2)
            result = vm.send("ShareExperience", e)
            factor = (2 - e.human) * e.mastery
            value = min(bank, factor * min(e.movement, e.available))
            assert result.experience == value and result.cost == value // max(1, factor)
            e = records["AdventureQuery"](purpose=schema.queryPurpose.names.split().index("upgrade"),
                                           discount=i % 7 * 10, difficulty=rng.randrange(5))
            visit = e.offer.visit
            visit.human = i % 2
            offers = rng.choices(range(-1, 6), k=4)
            for slot, unit in enumerate(offers):
                e.stock.recruits[slot].unit = unit
            for slot, unit in enumerate((-1, 0, 0, 1, 2, 4, 0)):
                visit.army[slot].unit, visit.army[slot].count = unit, max(0, slot - 1)
            e.upgrades[:] = (-1, 1, 1, 1, 3, 5, 1)
            with vm.draws():
                r = vm.send_one(upgrades, "AdventureQuery", e)
                assert r.handled and r.value == (90 + e.difficulty * 10 - e.discount if visit.human else 0)
                assert tuple(r.upgrades) == (0, 0, 1 in offers, 0, 3 in offers, 5 in offers, 1 in offers)
                e.purpose = 1
                assert not vm.send_one(upgrades, "AdventureQuery", e).handled
            e = records["StartingArmy"](ability=1, subject=8, tier=4, generated=1,
                                       aid=i % 2, artillery=i // 2 % 2, siege=i // 4 % 2)
            defaults = records["StartingArmyResult"]()
            defaults.creatures[:] = (0, 2, 4)
            roster = vm.send("StartingArmy", e, defaults)
            assert list(roster.creatures) == [0, 0, 9]
            assert roster.budget == budget - 750 * e.aid - 1500 * e.artillery - 500 * e.siege
            draw = records["ArmyBudget"](budget=roster.budget)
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
        clone = records["StackAction"](creature=55, count=1, initial=3, hp=200, health=200, casts=1,
            name=b"Arch Devil", target=40, number=1, targetHp=150, remaining=150,
            targetName=b"Giant", living=True, summoned=True)
        assert vm.send("StackAction", clone).action == 0
        clone.summoned = False
        r = vm.send("StackAction", clone)
        assert r.action == 2 and r.hover == advanced.drawn(ref.say("es.759.hint", victim="Giant").decode("cp1252"))
        assert r.log == ref.say("es.759.battleLog", victim="units 40", devil="units 55")
        for clone.creature in (55, 153):
            for clone.remaining in (199, 200, 201, 400, 401):
                r = vm.send("StackAction", clone)
                assert r.action == 2 and 0 <= r.lost < 200
                assert r.count * 200 - r.lost == min(600, 200 + clone.remaining)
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
            e = records["StackAction"](creature=55, count=rng.randrange(1, 101), name=b"Arch Devils", targetName=b"Giants",
                initial=100, hp=200, casts=i % 2, living=True, targetHp=rng.randint(1, 500),
                remaining=rng.randint(1, 20000), computer=i % 5 != 0, tier=i % 7, fight=rng.randrange(15000))
            e.health = 200 * e.count - rng.randrange(200)
            loss = 20000 - e.health
            valid = e.casts and e.count < 100 and (not e.computer or
                (e.count <= 70 and 200 <= e.remaining < loss * 11 // 10 and e.tier < 6))
            r = vm.send("StackAction", e)
            assert r.action == (2 if valid else 0)
            if valid:
                hint = ref.say("es.759.hint", victim="Giants").decode("cp1252")
                assert r.hover == advanced.drawn(hint)
                devil = "units 55" if e.count == 1 else "Arch Devils"
                assert r.log == ref.say("es.759.battleLog", victim="Giants", devil=devil)
                assert r.lost < 200 and r.count * 200 - r.lost == min(20000, e.health + e.remaining)
            if e.computer and valid:
                assert r.rank == e.fight // e.targetHp
            e = records["BattleAction"](order=10 if i%2 else 1)
            e.battle.controller, e.target.side, e.target.life = 1, 0, 1
            e.target.unit = 169 if i % 7 == 0 else 0
            guard = e.guards[1]
            guard.generation, guard.unit, guard.count = 8, 169, rng.randint(1, 150)
            guard.mirror, guard.chance = i % 4 != 0, rng.randint(1, 100)
            e.receivers[3] = 9
            eligible = e.target.unit != 169 and guard.mirror
            for first, second in [(1, 1), (100, 100), (min(100, guard.count), guard.chance)]:
                takes = eligible and first <= guard.count
                draws = [first] * eligible + [second] * takes
                with vm.draws(*draws) as ranges:
                    r = vm.send_one("es_interceptors", "BattleAction", e)
                assert ranges == [(1, 100)] * len(draws)
                assert r.redirect == takes and r.through == int(takes)
                assert r.reflect == (takes and second <= guard.chance)
                assert r.destination == 3 * r.reflect
            e = records["BattleReward"](winner=0, step=i % 4, siege=i % 4,
                artillery=i // 4 % 4, aid=i // 16 % 4, subject=20, ability=i % 2)
            slot = (3, 0, 1, 2)[e.step]
            e.machines[slot].lost = 1
            e.machines[slot].cost = rng.randint(1, 4000)
            e.wallet.resources[6] = rng.randrange(8000)
            points = e.siege + e.artillery + e.aid + (e.ability == 0)
            rate = 220 - 20 * points
            fee = e.machines[slot].cost * rate // 100
            r = vm.send_one("es_field_repairs", "BattleReward", e)
            assert r.more == (points > 0 and e.step < 3)
            assert r.equip == (points > 0 and e.wallet.resources[6] >= fee)
            if r.equip:
                assert r.slot == slot and r.time == 2 * rate and r.payment.change[6] == -fee
        for direct, disabled in itertools.product(range(2), repeat=2):
            assert vm.send("AvoidSpell", records["AvoidSpell"](138, 1-direct, disabled)).evade == 1-direct
        for distance, human, prior in itertools.product(range(3), range(2), range(2)):
            e = records["Maneuver"](19, True, True, human, distance, prior)
            assert vm.send("Maneuver", e).extra == (distance == 1 and human and not prior)
            e.creature = 192
            assert vm.send("Maneuver", e).extra == (distance == 1 and human and not prior)
    for mods, upgrade, centaurs in event_cases.grand_elf_upgrades():
        with vm.profile("es_grand_maneuver", *mods):
            if upgrade is not None:
                assert vm.send("HillFort", records["HillFort"](19), upgrade=-1).upgrade == upgrade, mods
            for unit, able in (18, 0), (19, 1), (192, centaurs):
                assert vm.send("Maneuver", records["Maneuver"](unit, True, True, True, 1, False)).extra == able, (mods, unit)


def sites(vm, ref, rng, cases):
    skeleton = "es_skeleton_artifacts"
    scholar = "es_scholars"
    source = ref.script(skeleton)
    base = list(map(int, re.search(r"VRy10:C([0-9/]+);", source)[1].split("/")))
    assert "VRy2&y1<50:" in source and "VRy2&y1>=85:" in source
    assert "VRy9:Sy4 +1 *500 *y15 :10" in ref.script(scholar)
    with vm.profile(skeleton, scholar, "es_mills_and_gardens"):
        assert vm.send("Guardian", records["Guardian"](1, 2, 10)).hp == 360
        map_scan(vm, skeleton, 3, 22)
        map_scan(vm, scholar, 2, 57)
        for i in range(100):
            with vm.draws(i) as ranges:
                r = vm.send_one(skeleton, "MapSite", records["MapSite"](object=22, stage=3))
            assert ranges == [(0, 99)] and r.action == 6 and r.quality == 1 + (i >= 50) + (i >= 85)
        for land, roll in itertools.product(range(2), range(32)):
            with vm.draws(roll) as ranges:
                r = vm.send_one(scholar, "MapSite", records["MapSite"](object=57, stage=2, land=land))
            assert ranges == [(0, 31)] and r.action == 4 and r.lesson == (6 if land and roll == 9 else roll)
        for i in range(cases):
            e = records["Guardian"](1 + i % 3, i % 5, rng.randrange(1, 1501))
            r = vm.send("Guardian", e)
            stats = [v * (100 + e.day * e.difficulty) // 100 for v in base]
            stats[6] = min(stats[6], 5)
            assert [r.attack, r.defense, r.speed, r.hp, r.minimum, r.maximum, r.spells, r.counters] == stats
            assert r.monster == 57 and r.free and r.twice == (e.quality > 1) and r.around == (e.quality > 2)
            # option 882, lines 173 to 188: each new ability with its full stop.
            named = [b"No retaliation. ", b"Strikes twice. ", b"Attack all around. "][:e.quality]
            assert r.description == b"\n\n{Skeleton guardian}: " + b"".join(named)
            hp = rng.randint(1, r.hp)
            summoned = vm.send("Reinforce", records["Reinforce"](hp, r.spells))
            assert summoned.count == hp // 5 and summoned.creature == 56
            e = records["AdventureUse"]()
            offer, lesson = e.offer, e.offer.lesson
            offer.visit.object, offer.visit.human, lesson.human = 81, 1, 1
            lesson.kind, lesson.mastery, lesson.full = 1+i%3, i%4, i%7 == 0
            spell = offer.spells[0]
            spell.level, offer.book, offer.wisdom = rng.randrange(1,6), i%5 != 0, rng.randrange(4)
            spell.known, offer.visit.wallet.resources[6] = i%11 == 0, rng.randrange(5001)
            lesson.discount = 10*rng.randrange(7)
            r = vm.send_one(scholar,"AdventureUse",e)
            price = (250, (lesson.mastery+1)*500, spell.level**2*200)[i%3] * (10-lesson.discount//10)//10
            eligible = (not lesson.full, lesson.mastery < 3 and (lesson.mastery != 0 or not lesson.full),
                        offer.book and offer.wisdom >= spell.level-2 and not spell.known)[i%3]
            normal = lesson.kind == 2 and lesson.mastery == 3
            purchased = eligible and offer.visit.wallet.resources[6] >= price
            assert r.see and r.mode == (1 if normal else 4 if purchased else 2)
            effect = r.options[0].change
            assert effect.payment.change[6] == (-price if purchased else 0)
            assert bool(effect.primary[0]) == (purchased and lesson.kind==1)
            assert bool(effect.promote) == (purchased and lesson.kind==2)
            assert bool(effect.teach) == (purchased and lesson.kind==3)
            query = records["AdventureQuery"](purpose=2)
            query.offer = offer
            query.offer.used = 1
            with vm.draws():
                hint = vm.send_one(scholar,"AdventureQuery",query)
            assert hint.handled and hint.hint and hint.picture.kind == (31,20,9)[i%3]
            if lesson.kind == 2:
                assert hint.picture.id == 5
            mill = "es_mills_and_gardens"
            visitor = rng.randrange(8)
            owner = rng.randrange(-1,8)
            cached = i % 4 == 0
            e = records["AdventureUse"]()
            e.offer.visit.wallet.player = visitor
            e.harvest = records["HarvestView"](True,owner,owner >= 0 and owner != visitor and i%5 == 0,
                                                i%2,7 if cached else 6,3 if cached else 500,cached)
            claim = owner != visitor and (owner < 0 or e.harvest.defeated or not e.harvest.allied)
            with vm.draws():
                r = vm.send_one(mill,"AdventureUse",e)
                assert r.mode == (3 if claim or cached else 0)
                assert r.options[0].change.harvest.owner == int(claim)
                assert bool(r.options[0].change.harvest.collect) == cached
                assert bool(r.options[0].proceed) == (claim and not cached)
                for phase in ("weekly","defeat"):
                    turn = records["Turn"](phase=schema.turnPhase.names.split().index(phase),player=-1)
                    walk = vm.send_one(mill,"Turn",turn)
                    assert walk.objects.count == 4
                    assert [row.kind for row in walk.objects.rows[:4]] == [55,109,112,142]
                    assert [bool(row.together) for row in walk.objects.rows[:4]] == [False,True,True,True]
                    turn.subject = schema.turnSubject.names.split().index("object")
                    turn.harvest = e.harvest
                    order = vm.send_one(mill,"Turn",turn).harvest
                    assert order.owner == (2 if e.harvest.defeated else 0)
                    assert bool(order.collect) == (owner >= 0 and not e.harvest.defeated)


def new_factions(vm, ref, rng, cases):
    kingdom = "es_tyrant"
    hidden = "es_hidden_enemies"
    cover = "es_cover_of_darkness"
    assert "VR(gold:y):S(coef) *10000" in ref.script(kingdom)
    assert "VRy4:+1 *5;" in ref.script(hidden) and "VRx4&y2=0:*2" in ref.script(hidden)
    with vm.profile(kingdom, hidden, cover):
        for used, remaining, known, seen in itertools.product(range(2), range(3), range(2), range(2)):
            visit = records["AdventureUse"]()
            visit.offer.visit.object = 15
            visit.offer.used, visit.offer.remaining = used, remaining
            visit.offer.known, visit.offer.seen = known, seen
            with vm.draws():
                r = vm.send_one(cover,"AdventureUse",visit)
                assert r.mode == 3 and r.pick == r.options[0].id == 1
                change = r.options[0].change
                assert change.mark == schema.adventureMark.names.split().index("weekly")
                assert change.duration == (2 if not used and remaining < 2 else 0)
                for purpose in (1, 2):
                    e = records["AdventureQuery"](offer=visit.offer,purpose=purpose)
                    hint = vm.send_one(cover,"AdventureQuery",e)
                    assert hint.handled and hint.hint.endswith(b"(Visited)" if used and seen else b"(Not Visited)")
                    assert (b"once per week" in hint.hint) == bool(known)
                    assert (b"\n\n" in hint.hint) == (purpose == 2)
                e.purpose = 0
                assert not vm.send_one(cover,"AdventureQuery",e).handled
        for towns, diff, limit in itertools.product((0, 1, 7, 72), range(5), (1, 2, 5, 8)):
            e = records["Tyrant"](diff, towns, limit, b"Blue")
            r = vm.send("Tyrant", e)
            assert r.take == bool(towns)
            if r.take:
                assert r.heroes == min(limit, diff + 2)
                assert r.resources.gold == (diff + towns) * 10000 and b"Blue" in r.message
                assert r.resources.wood == r.resources.ore == (diff + towns) * 5
                assert r.resources.sulfur == r.resources.crystal == (diff + towns) * 3
        for diff, human, neutral, fort in itertools.product(range(5), range(2), range(2), range(2)):
            e = records["Raid"](29, human, neutral, fort, diff)
            frequency = 0
            for roll in range(100):
                e.roll = roll
                r = vm.send("Raid", e)
                frequency += r.invade
                assert r.chance == (5 * (1 + diff) if human or neutral else 10) * (2 - fort)
                if r.invade:
                    assert r.experience == 7250 and r.weeks == r.tier == 5
            assert frequency == (5 * (1 + diff) if human or neutral else 10) * (2 - fort)
        # A town check must be independent of earlier forts, owners and rolls.
        order = [(1,0,1,25), (0,0,0,20), (0,1,0,50), (0,0,1,10)]
        for sequence in (order, list(reversed(order))):
            for human, neutral, fort, rate in sequence:
                for roll in (rate-1, rate):
                    e = records["Raid"](29,human,neutral,fort,4,roll)
                    r = vm.send("Raid",e)
                    assert r.chance == rate and bool(r.invade) == (roll < rate)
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
            army.upgradeGrowth[:] = [12, 9, 7, 6, 4, 2, 1]
            result = vm.send("RaiderArmy", army)
            for slot in range(7):
                if slot <= raid.tier:
                    assert result.creatures[slot] // 2 == slot
                    assert 0 <= result.counts[slot] <= army.growth[slot] * raid.weeks
                else:
                    assert result.counts[slot] == 0


def artifact_click(item, **fields):
    control = schema.records["HeroCommand"]["control"].names.split().index("artifact")
    e = records["HeroCommand"](control=control, down=1, held=-1, skill=-1, **fields)
    e.artifact.item, e.artifact.spell = item, -1
    return e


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
    mines = {(int(a), int(b)): [(int(u), int(n)) for u, n in re.findall(r"M\d/(\d+)/y(\d)", row)]
             for a, b, row in re.findall(r"!!MN1&y2=(\d)/y6=(\d):([^;]+);", ref.script(randomizer))}
    assert len(mines) == 10 and all(len(row) == 3 for row in mines.values())
    pools = {1: [1, 6, 10, 19, 20, 22, 23, 9, 27], 2: [0, 2, 3, 4, 5, 11, 13, 18, 21],
             3: [7, 8, 15, 16, 14, 17, 24, 25, 26]}
    # First Aid, Eagle Eye and Resistance are drawn in one group and counted in another.
    group = lambda skill: 1 if skill in (1, 6, 10, 19, 20, 22, 23, 9, 26) else (
        3 if skill in (7, 8, 11, 15, 16, 14, 17, 24, 25) else 2)
    with vm.profile(sacrifice, randomizer):
        def exchange(item, manual, difficulty=1, hero_level=1, mana=0, learning=0, spell=-1, level=0,
                     step=0, haste=0, quality=0, component=False, slot=63):
            if manual:
                e = artifact_click(item, ctrl=1, slot=slot)
                e.artifact.packed, e.artifact.level, e.artifact.spell = 1, level, spell
                e.artifact.quality, e.artifact.learning = quality, learning
                r = vm.send_one(sacrifice, "HeroCommand", e)
                if r.use.gain:
                    assert r.action == 3 and r.prompt and not r.mask
                    e.phase = 1
                    answer = vm.send_one(sacrifice, "HeroCommand", e)
                    assert schema.records["HeroCommandResult"]["action"].names.split()[answer.action] == "consumeItem"
                    assert not answer.prompt and bytes(r.use) == bytes(answer.use)
                else:
                    assert not r.action
            else:
                e = records["Turn"](phase=3, day=2, subject=1, difficulty=difficulty, step=step)
                h = e.hero
                h.inspected, h.level, h.mana, h.maxMana, h.haste = 1, hero_level, mana, 100, haste
                h.inventory.pack[:] = [-1]*64
                h.inventory.pack[slot], h.inventory.packSpells[slot] = item, spell
                h.skills[21], h.details.level[slot] = learning, level
                h.details.quality[slot], h.details.component[slot] = quality, component
                r = vm.send_one(sacrifice, "Turn", e)
                assert r.step == {0:0, 1:1, 2:0, 3:2}[r.use.gain]
            if r.use.gain:
                assert r.use.packed and r.use.slot == slot
            return r.use

        start = records["Turn"](phase=3, day=1)
        assert not vm.send_one(sacrifice, "Turn", start).walk
        start.day = 2
        walk = vm.send_one(sacrifice, "Turn", start).walk
        assert schema.turnWalk.names.split()[walk] == "inventories"
        start.players[0].human = 1
        assert not vm.send_one(sacrifice, "Turn", start).walk

        # The ID guards at 796:64–65 leave 157–160 out, but 63 has
        # already kept their classes. Gate Key is major in Advanced
        # Classes and a relic in WoG. A player can sacrifice either one.
        for item, quality in ((157, 8), (158, 16), (159, 16), (160, 16), (160, 8)):
            assert not exchange(item, False, quality=quality).gain
            reward = exchange(item, True, quality=quality)
            assert reward.gain == 2 and reward.amount == amounts[quality]
        assert not exchange(1, True, spell=-1, level=1).gain
        assert exchange(1, True, spell=0, level=1).amount == 15
        for i in range(cases):
            opponent = rng.randrange(1, 40)
            manual, difficulty, hero_level = i % 2 == 0, i % 5, i % 25
            mana, learning, level, step = rng.randrange(101), i % 4, 1 + i % 5, i // 3 % 3
            r = exchange(1, manual, difficulty, hero_level, mana, learning, 19, level, step, slot=i % 64)
            valid = manual or (step == 0 and mana < 20)
            factor = 100 if manual else rates[difficulty]
            assert r.gain == valid and r.amount == (15 * level * factor // 100 if valid else 0)
            prep = records["BattlePrepare"](stage=1, difficulty=difficulty, level=hero_level,
                opponentLevel=opponent, rival=0, enemyHuman=1, mana=mana, capacity=100, step=step)
            prep.scrolls[i % 64] = level
            plan = vm.send_one("es_sacrifice", "BattlePrepare", prep)
            possible = hero_level <= opponent + 10 - step * 5
            consumes = possible and mana < (40 + 20 * step)
            assert plan.more == (possible and step < 2)
            assert plan.consume == consumes
            assert plan.mana == (15 * level * rates[difficulty] // 100 if consumes else 0)
            if consumes:
                assert plan.slot == i % 64
            prep.human = 1
            assert not vm.send_one("es_sacrifice", "BattlePrepare", prep).consume
            haste = i % 4 * 250
            r = exchange(156, manual, difficulty, step=step, haste=haste)
            # Line 26: a computer's hero with 500 more points of movement keeps the banner.
            assert r.gain == (3 if manual or (step <= 1 and haste < 500) else 0)
            if r.gain:
                assert r.amount == factor * 5 and r.days == 3 * factor // 100
            quality, component = 2 << (i % 4), i % 7 == 0
            r = exchange(35, manual, difficulty, hero_level, learning=learning, step=step,
                         quality=quality, component=component)
            assert r.gain == (2 if manual or (hero_level < 15 and not component and quality <= 4) else 0)
            if r.gain:
                xp = amounts[quality] * (100 + 5 * learning) // 100
                assert r.amount == xp * factor // 100
            # Lines 149 to 157: the change is rounded towards the old number.
            size, spread = rng.randint(1, 90), defaults[6]
            change = rng.randint(0, 2 * spread)
            with vm.draws(*([change] if size * spread >= 1000 else [])) as ranges:
                r = vm.send("VaryGrowth", records["VaryGrowth"](0, size), growth=size)
            offset = int(size * (change - spread) / 1000)
            assert r.paired and r.growth == size + (offset if ranges else 0)
            assert ranges in ([], [(0, 2 * spread)])
            # Lines 75 to 82 and 103 to 123.
            e = records["TownBan"](i % 2, i % 5, i % 9)
            chance = defaults[3] * defaults[100] * rates[e.difficulty] // 100 if e.human else defaults[4]
            hit, pick = rng.choice((chance - 1, chance, rng.randrange(1000))), i // 9 % 9
            with vm.draws(hit, *([pick] if hit < chance else [])) as ranges:
                r = vm.send("TownBan", e, building=-1)
            assert ranges == [(0, 999), (0, 8)][:len(ranges)]
            building = {0: {0: 3, 6: 2, 7: 2}.get(e.town, 4), 1: 22 if e.town == 7 else 15}.get(pick, 35 + pick)
            assert r.building == (building if hit < chance else -1)
            # Lines 125 to 147, the guards of the original's own lines.
            e = records["MineGuard"](i % 7, 36 * (1 + i % 4), 1 + i % 2)
            size = e.layers * e.width // 32
            hit, more, kind = rng.randrange(600), [rng.randint(0, size * n) for n in (8, 4, 2)], rng.randrange(2)
            guarded = hit < defaults[5] and (e.resource, 0) in mines
            with vm.draws(hit, *([*more, kind] if guarded else [])) as ranges:
                r = vm.send("MineGuard", e)
            if guarded:
                assert ranges == [(0, 999), (0, 8 * size), (0, 4 * size), (0, 2 * size), (0, 1)]
                y = {3: 8 * size + more[0], 4: 4 * size + more[1], 5: 2 * size + more[2]}
                assert list(zip(r.units, r.counts)) == [(unit, y[n]) for unit, n in mines[e.resource, kind]]
            else:
                assert ranges == [(0, 999)] and not any(r.counts)
        for ability, faction, turn in itertools.product(range(28), range(9), range(9)):
            e = records["StartSkills"](ability=0, subject=ability, faction=faction)
            with vm.draws(turn, 8 - turn, turn) as ranges:
                r = vm.send("StartSkills", e)
            assert ranges == [(0, 8)] * 3
            # The second skill is of the same group, lines 171 to 209.
            second = pools[group(ability)][turn]
            assert r.first == ability and r.second == (12 if faction == 4 and second in (4, 6, 7) else second)
            assert r.book == (18 in (r.first, r.second))
    # The other ways to pick a skill: key 7 of the ini file.
    def first(e):
        """Lines 235 to 267: the skill and its group for the other specialties."""
        if e.ability in (1, 4, 6):
            if e.unit in (146, 147):
                return 20 if e.unit == 146 else 27, 1
            return 1 if e.ranged else 22 if e.attack > e.defense else 23 if e.attack < e.defense else 19, 1
        if e.ability == 3:
            for bit, skill in ((4, 16), (2, 14), (1, 15), (8, 17)):
                if e.schools & bit:
                    return skill, 3
        return None, 2
    for mode in (1, 2, 3):
        with vm.profile(f"{randomizer} {mode}"):
            for i in range(cases):
                e = records["StartSkills"](ability=rng.choice((0, 1, 2, 3, 4, 5, 6)), subject=rng.randrange(28),
                    faction=rng.randrange(9), unit=rng.choice((3, 146, 147)), attack=rng.randrange(4),
                    defense=rng.randrange(4), ranged=rng.randrange(2), schools=1 << rng.randrange(4))
                pick, kinds, coin, last = rng.randrange(9), [rng.randint(1, 3) for _ in range(2)], rng.randrange(2), rng.randrange(9)
                own = e.ability in (0, 1, 3, 4, 6)
                # Lines 220, 221, 225, 227 to 232 and 277.
                draws, asked = [pick], [(0, 8)]
                def ask(value, low, high):
                    draws.append(value)
                    asked.append((low, high))
                if mode == 3:
                    ask(kinds[0], 1, 3)
                if e.ability == 0:
                    ask(pick, 0, 8)
                if own and mode == 2:
                    ask(coin, 0, 1)
                if own and mode == 3:
                    ask(kinds[1], 1, 3)
                ask(last, 0, 8)
                with vm.draws(*draws) as ranges:
                    r = vm.send("StartSkills", e)
                assert ranges == asked
                skill, kind = first(e)
                if e.ability == 0:
                    skill = e.subject
                    kind = group(skill)
                if skill is None:
                    skill = pools[2][pick]
                    if e.faction == 4 and skill in (4, 6, 7):
                        skill = 12
                if mode == 3:
                    kind = kinds[own]
                elif mode == 2 and own and coin:
                    kind = 2
                other = pools[kind][last]
                if e.faction == 4 and other in (4, 6, 7):
                    other = 12
                assert (r.first, r.second) == (skill, other), (mode, e.ability, e.subject)


def dragon_towns(vm, ref, rng, cases):
    module = "es_dragon_towns"
    prices = [list(map(int, row.split("/"))) for row in re.findall(
        r"SN:V\(requiredResourcesList\)/0/([0-9/]+);", ref.script(module))]
    assert len(prices) == 4
    with vm.profile(module):
        used, names = 0, set()
        for i in range(max(144, cases)):
            e = records["DragonTown"](i % 9, rng.randrange(48), True, used=used)
            cost = prices[[3, 2, 3, 0, 0, 1, 2, 1, 0][e.faction]]
            e.stock[:] = cost
            r = vm.send("DragonTown", e)
            assert r.build and list(r.price) == cost and r.fort == r.guild == 3 and not r.name
            assert r.message == ref.say("es.757.dlg2") + ref.say("es.757.ask")
            # Lines 191 to 199: a name that was not used, and all sixteen again after the last.
            free = [n for n in range(16) if not used >> n & 1] or list(range(16))
            pick, e.accepted = rng.randrange(len(free)), True
            with vm.draws(pick) as ranges:
                r = vm.send("DragonTown", e)
            assert ranges == [(0, len(free) - 1)] and r.name == ref.say(f"es.757.name{free[pick]}")
            if len(names) == 16:
                names.clear()
                assert used == 65535
            assert r.name not in names
            names.add(r.name)
            used = r.names
            assert used.bit_count() == len(names)
            e.accepted = False
            if i % 3 == 0:
                e.towns = rng.randint(48, 72)
                e.clear = rng.randrange(2)
                text = ref.say("es.757.dlg1") + ref.say("es.757.tooManyTowns")
            elif i % 3 == 1:
                e.clear = False
                text = ref.say("es.757.dlg1") + ref.say("es.757.tooNarrow")
            else:
                e.stock[rng.randrange(7)] -= 1
                text = ref.say("es.757.dlg2") + ref.say("es.757.notEnoughRes")
            r = vm.send("DragonTown", e)
            assert not r.build and r.message == text


def bank(vm, ref, rng, cases):
    script = ref.script("es_leprechaun_bank")
    assert "VRy3:*-1 +6;" in script and "VRx6:Sx7 :10;" in script
    assert "VR(debt:y):S(amount) *30 :100 +(amount);" in ref.script("wog_bank")
    # Data/Buttons/bank.btn and peons.btn, 724:203-211 and 785:10-17.
    # Both listen for release. Only the bank suppresses modifiers and right-click help.
    expected = {
        b"Bank": (b"opt724bb.def", 163, 412, 64, 21, b"Bank", b""),
        b"Peons": (b"peons.def", 214, 434, 18, 18, b"Add Peons", b"Add Peons"),
    }
    town = schema.screen.names.split().index("town")
    modules = {b"Bank": "es_leprechaun_bank", b"Peons": "es_peons"}
    for buttons in ((b"Bank",), (b"Peons",), (b"Bank", b"Peons")):
        with vm.profile(*(modules[name] for name in buttons)):
            assert not vm.send("ScreenControls", records["ScreenControls"](screen=0)).count
            query = records["ScreenControls"](screen=town, width=800, height=600, room=16)
            result = vm.send("ScreenControls", query)
            for name in buttons:
                one = vm.send_one(modules[name], "ScreenControls", query)
                assert one.count == 1 and one.items[0].name == name
            assert result.count == len(buttons)
            actual = {b.name: (b.sprite, b.x, b.y, b.width, b.height, b.hint, b.help)
                      for b in result.items[:result.count]}
            assert actual == {name: expected[name] for name in buttons}
            for name, device, down, keys in itertools.product(expected, (1, 2), (0, 1), range(8)):
                click = screen_event(screen=town, device=device, down=down, button=name,
                                     shift=keys & 1, ctrl=bool(keys & 2), alt=bool(keys & 4))
                for receiver in buttons:
                    active = receiver == name and device == 1 and not down and (not keys or name == b"Peons")
                    assert requested(issue(vm, modules[receiver], click)) == (name.decode().lower() if active else "none")
    with vm.profile("es_leprechaun_bank", "wog_bank"):
        for bars in (-3, -2, -1, 0, 1, 2):
            account = records["Account"](lender=1, day=8, resource=7, debt=6)
            account.wallet.resources[7] = bars
            r = vm.send_one("wog_bank", "Account", account)
            assert r.post and r.payment.change[7] == -int(bars == 2)
            assert bool(r.notice) == (bars == 2)
            visit = records["BankVisit"](phase=5, choice=5, recipient=5, market=1, day=8)
            visit.names[5].value = b"Blue"
            visit.wallet.resources[6], visit.wallet.resources[7] = 123, bars
            transfer = vm.send_one("wog_bank", "BankVisit", visit).transfer
            assert transfer.enabled and transfer.to == 5
            assert transfer.amount[6] == 123 and transfer.amount[7] == max(0, bars)
            visit.phase, visit.choice, visit.resource, visit.amount = 4, 0, 6, 190
            single = vm.send_one("wog_bank", "BankVisit", visit).transfer
            assert single.enabled and single.to == 5 and single.amount[6] == 123 and not single.amount[7]
            visit.choice = -1
            canceled = vm.send_one("wog_bank", "BankVisit", visit)
            assert canceled.claimed and not canceled.transfer.enabled and not canceled.receive
        for _ in range(cases):
            day, difficulty = rng.randint(1, 2000), rng.randrange(5)
            e = records["Account"](lender=2, day=day, difficulty=difficulty)
            for arr in (e.halls, e.mines, e.silos, e.items, e.producers):
                arr[:] = [rng.randrange(10) for _ in arr]
            e.grails, e.estates = rng.randrange(4), rng.randrange(25)
            c = vm.send_one("es_leprechaun_bank", "Account", e)
            assert c.post and all(line.divisor == 6 - difficulty for line in c.lines)
            gold = 8 - difficulty + day // 14 + (e.mines[6] + e.producers[6]) * 2
            gold += sum(a*b for a, b in zip(e.halls, (2, 2, 4, 8))) + e.estates + 20*e.grails
            assert c.lines[6].limit == 500*(gold + sum(a*b for a, b in zip(e.items[6:], (8, 6, 4))))
            resource, offer = rng.randrange(7), rng.randrange(7)
            limit, rate = c.lines[resource].limit, rng.randint(1, 9)
            debt, stock, cost = (rng.randrange(2*limit+1) for _ in range(3))
            book = records["LoanBook"]()
            book.wallet.resources[resource] = stock
            book.lines[resource] = records["AccountLine"](limit, debt, 0, rate)
            # Let the town consider the next hall, short of just this resource.
            book.projects[10].available = 1
            book.projects[10].cost[resource] = cost
            with vm.draws() as rolls:
                offers = vm.send("LoanBook", book)
            assert not rolls
            payment = offers.cash[resource].payoff
            assert payment == (rate + int(2*debt >= limit) if 0 < debt <= stock else 0)
            project = offers.targets[0]
            assert bool(project.ready) == (0 < cost-stock <= limit-debt)
            assert project.rows[resource].receive == ((cost-stock) if project.ready else 0)
            emergency = offers.targets[3].rows[resource]
            assert emergency.receive == ((2*limit-debt)//500*500 if resource == 6 else 0)
            row = offers.cash[resource].rows[offer]
            assert 0 <= row.receive <= max(0, limit-debt)
            if resource == 6:
                assert row.receive % 500 == 0
            for r, multiplier in ((row, 1), (project.rows[resource], 1), (emergency, 2)):
                assert r.owe == r.receive + (r.receive*multiplier + rate-1)//rate
                assert r.daily == (r.owe + 9)//10
            cash = stock if resource == 6 else rng.randrange(5000)
            due = rng.randrange(limit+1)
            e.lines[resource] = records["AccountLine"](limit, debt, due, rate)
            e.wallet.resources[resource], e.wallet.resources[6] = stock, cash
            charged = vm.send_one("es_leprechaun_bank", "Account", e)
            r = charged.lines[resource]
            assert charged.post and r.pay == min(stock, debt, due)
            fine = (min(debt, due)-r.pay) * (50 if resource in (0, 2) else 100)
            assert r.fine == min(fine, cash-r.pay*(resource == 6))
            assert r.divisor == max(1, rate-int(fine > r.fine))
            assert charged.payment.change[6] == -r.fine - r.pay*(resource == 6)
            assert sum(charged.payment.change) == -r.fine - r.pay
            cap = (day+49)*100 if resource == 6 else 5 + day//14
            amount = rng.randint(1, cap+2)
            visit = records["BankVisit"](phase=8, amount=amount, market=1, day=day, lending=1, resource=resource)
            for n in range(8):
                visit.resources[n].value = visit.names[n].value = b"some"
            r = vm.send_one("wog_bank", "BankVisit", visit)
            assert r.receive == (amount if amount <= cap else 0) and r.action == int(amount > cap)
            assert r.debt == 13*r.receive//10 and r.pictures[0].id == min(amount, cap)
            account = records["Account"](lender=1, day=day, resource=resource, debt=debt)
            account.wallet.resources[resource] = stock
            r = vm.send_one("wog_bank", "Account", account)
            assert r.post and r.payment.change[resource] == -min(stock//2, debt)
            assert sum(r.payment.change) == r.payment.change[resource]


def stack_experience(vm, ref, rng, cases):
    script = ref.script("es_battle_experience")
    assert "VRy3:-v1 *20;" in script and "VRy3::y18 :y4;" in script
    assert "M500;" in ref.script("wog_seventh_experience")
    assert "/4/?" in ref.script("wog_banner_orders")
    assert "!!SN&y1=5:W^opt736.surrend^/?y4;" in script
    for bounty in (False, True):
        mods = ("es_bounty_hunting",) if bounty else ()
        with vm.profile("es_battle_experience", *mods):
            for hero in (0, 5):
                for owner in (-1, 0, 1, 2):
                    for surrender in (0, 1):
                        for wanted in (0, 1):
                            for human in (0, 1):
                                e = records["BattleReward"](attacker=hero, surrendered=surrender,
                                    bounty=wanted, human=human, training=1)
                                e.wallet.player = owner
                                r = vm.send_one("es_battle_experience", "BattleReward", e)
                                assert r.ranks == (2 if surrender else 1)
            assert not vm.send_one("es_battle_experience", "BattleReward", records["BattleReward"]()).ranks
    with vm.profile("es_battle_experience", "wog_seventh_experience", "wog_basic_ranks", "wog_banner_orders"):
        setup = vm.send("Scenario", portrait=-1, maxHeroes=8, maxSkills=8)
        assert setup.halfSeventh and setup.basicRanks and setup.persistentRanks and setup.battleTraining
        assert not setup.temporaryRanks
        def profile(unit, tier, xp, half=False, original=0):
            with vm.draws():
                return vm.send("StackProfile", records["StackProfile"](unit, tier, half, original, xp))
        for mode, value, xp, expected in ((0, 40000, 0, 29750), (1, 2**31-1, 500, 29750),
                                            (2, 11, 0, 29750), (3, -1, 3200, 2000),
                                            (3, -1, 4599, 3199), (4, -1, 3201, 2000),
                                            (5, 600, 200, 800), (6, 25000, 0, 13125),
                                            (7, 25000, 0, 8750)):
            e = records["StackTraining"](mode, profile(0, 1, xp), value, xp, 5, 100)
            with vm.draws():
                assert vm.send("StackTraining", e).experience == expected
        assert profile(0,1,-1).rank == profile(0,1,29751).rank == 10
        # A tier-six Metamorph borrows a Pikeman's gain but keeps its
        # own promotion thresholds and reserve.
        for start, defeated, points, rank, promoted in (
                (60000, 0, 60000, 7, False), (900, 5, 1000, 0, False),
                (5900, 5, 6000, 1, True), (125950, 5, 126000, 11, False)):
            p = profile(0, 1, start, original=6)
            e = records["BattleExperience"](0, 1, 1, defeated, 1, 100, 0, start, -1, 0, p)
            r = vm.send("BattleExperience", e)
            assert (p.steps[11], r.experience, r.rank, r.promoted) == (126000, points, rank, promoted)
        for value in (107374, 107375, 2**31 - 1, 2**31, 2**31 + 1, 2**40 + 123457):
            count = 100 if value < 2**30 else 2**31 - 1
            shares, loss = divmod(value, count)
            for banner in (-1, 5):
                p = profile(0, 1, 0)
                e = records["BattleExperience"](0, 1, count, loss, 1, 100, 0, 0, banner, shares, p)
                r = vm.send("BattleExperience", e)
                assert r.experience == min(p.steps[11], value * (30 if banner == 5 else 20) // count)
        for _ in range(cases):
            unit = rng.choice([56, 57, 132, 150, 196, rng.randrange(145)])
            tier, count, value = rng.randint(1, 7), rng.randint(1, 900), rng.randint(0, 250000)
            human, rate = rng.randrange(2), rng.choice((0, 50, 100, 200, 300, 400, 500, 10000))
            elite, half = rng.randrange(2), rng.randrange(2)
            start, standard = rng.randint(0, 17500), rng.choice([5, rng.randrange(-1, 9)])
            p = profile(unit, tier, start, half)
            shares, loss = divmod(value, count)
            e = records["BattleExperience"](unit, tier, count, loss, human, rate, elite,
                                            start, standard, shares, p)
            r = vm.send("BattleExperience", e)
            advanced = unit in {*range(132, 136), *range(150, 159), *range(160, 164), 196}
            limit = 147000 if advanced else tier*17500
            reserve = 14700 if advanced else (12250, 21000, 26250, 28000, 26250, 21000, 12250)[tier-1]
            assert p.steps[11] == limit + reserve
            factor = 500 if unit in (56, 57) or (tier == 7 and half) else 1000
            raw = value * 20
            if standard == 5:
                raw = raw * 3 // 2
            raw = raw * rate // 100
            level = 7 if advanced else tier - 1
            assert (p.share, p.single) == (factor//10, limit * (50, 45, 40, 35, 30, 25, 20, 20)[level] // 100)
            gained = raw * factor // 1000 // (8 if elite else tier) // count
            assert r.experience == min(p.steps[11], start+gained)
            thresholds = [x*limit//17500 for x in itertools.accumulate(
                [1000, 1000, 1200, 1400, 1600, 1800, 2000, 2200, 2500, 2800])] + [p.steps[11]]
            assert r.rank == sum(step <= r.experience for step in thresholds)
            assert r.promoted == (min(r.rank, 10) > sum(step <= start for step in thresholds[:10]))
            assert list(p.steps) == [0] + thresholds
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
            for absent in (0, 1):
                h = vm.send("HeroPreset", records["HeroPreset"](i, absent), mana=101)
                assert [*h.primary, h.mana] == initial.get(i, [0,0,0,0,101])
        for i in range(81):
            t = vm.send("SpellDefinition", records["SpellDefinition"](i))
            assert 0 <= t.level <= 5 and t.damage == (i in (11, 13))
            if i == 9:
                assert list(t.effect) == [100, 80, 60, 40] and list(t.cost) == [40, 35, 30, 25]
            elif i == 55:
                assert list(t.effect) == [20, 30, 40, 50]
        for level, effect in enumerate((100, 80, 60, 40)):
            magic = records["AdventureMagic"](spell=9, purpose=2, maxMobility=1827, mastery=level, effect=effect)
            assert vm.send("AdventureMagic", magic, movement=300).movement == 300
            magic.human = True
            assert vm.send("AdventureMagic", magic, movement=300).movement == 1827*effect//100

        def quantity(cast, ordinary, unit):
            live = records["BattleCast"](step=1, cast=cast)
            query = records["BattleEstimate"](cast=cast)
            query.hit.step = 3
            with vm.draws():
                actual = vm.send_one("es_remagic", "BattleCast", live, quantity=ordinary, creature=unit)
                estimate = vm.send("BattleEstimate", query, quantity=ordinary, creature=unit)
            assert (actual.quantity, actual.creature) == (estimate.quantity, estimate.creature)
            assert not actual.charge and not actual.effect and not actual.prompt
            return actual

        # Air at zero power gives 120 HP. The first F1 in line 273
        # follows the terminator, so the minimum applies after rounding.
        for hp, count in ((121, 1), (120, 1), (119, 2), (60, 2), (59, 3)):
            summon = records["CastContext"](spell=69, factor=60, messenger=166, messengerHp=hp)
            summon.effect[0] = 120
            r = quantity(summon, 0, 112)
            assert (r.quantity, r.creature) == (count, 166)
        for _ in range(cases):
            school, power, level = rng.randrange(66, 70), rng.randrange(100), rng.randrange(4)
            factor, effect, hp, orb = 120, 120*(level+2), rng.randint(1, 200), rng.randrange(2)
            e = records["CastContext"](spell=school, power=power, mastery=level, factor=factor,
                                       orb=orb, messenger=164, messengerHp=hp)
            e.effect[level] = effect
            r = quantity(e, power * effect, 114)
            total = power*factor + effect
            if orb:
                total += total//2
            assert r.quantity == (total+hp-1)//hp and r.creature == 164
            count = rng.randrange(1, 120)
            health, damage = hp*count-rng.randrange(hp), rng.randrange(count*hp+10)
            skill, specialist = rng.choice([20, 30, 40, 50]), rng.randrange(2)
            hit = records["DamageContext"](step=2, base=damage, slayer=skill)
            hit.impact.kind = rng.randrange(6)
            hit.impact.target.stack.health, hit.impact.target.hp = hp, health
            hit.caster.spellSpecialty = 55 if specialist else -1
            r = vm.send_one("es_remagic", "BattleDamage", records["BattleDamage"](hit=hit), damage=damage)
            left = max(health-damage, 0) % hp
            extra = left if hit.impact.kind < 2 and left*100//hp <= skill+10*specialist else 0
            assert bool(r.cue.effect) == bool(extra)
            assert r.damage == damage+extra


def class_offer(groups, rate, e, own, forbidden, draw):
    """Option 733, lines 161 to 171, 192 to 330 and 361 to 392, one after another."""
    y3, primary = draw(0, 99) // 5 + 1, 3
    for n in range(3):
        if y3 <= rate[n]:
            primary = n
            break
        y3 -= rate[n]
    v11, picked = 0, False

    def scan(level, group, first, second, nth):
        nonlocal v11
        v11 = 0
        for skill in range(28):
            if level == 0 and (skill == (6 if (e.profession // 2) == 4 else 12) or skill == forbidden
                               or skill == 5 and e.land):
                continue
            if skill in (first, second) or picked and skill in (10, 20, 27):
                continue
            if group >= 0 and groups["ss types"][skill] != group:
                continue
            if e.levels[skill] != level:
                continue
            v11 += 1
            if v11 == nth:
                return skill
        return -1

    def choose(found, allowed, level, group, first=-1, second=-1):
        nonlocal v11
        allowed = allowed and found < 0
        if allowed:
            scan(level, group, first, second, 0)
        v11 -= 1
        if v11 >= 0:
            nth = 1 + draw(0, v11)
            if allowed:
                found = scan(level, group, first, second, nth)
        return found

    def kind():
        n = draw(0, 99) // 5 + 1
        return 0 if n <= rate[4] else 1 if n - rate[4] <= rate[5] else 2

    # ES_GetNumberOfSecSkills counts the three ranks of Warfare once.
    occupied = {10 if e.warfare and i in (10, 20, 27) else i
                for i, rank in enumerate(e.levels) if rank}
    room = len(occupied) < e.limit
    y4 = kind()
    y5 = choose(-1, True, 2, -1)
    y5 = choose(y5, True, 1, -1)
    y5 = choose(y5, room, 0, y4)
    y5 = choose(y5, room, 0, -1)
    if draw(0, 99) < groups["class skills"][1]:
        excluded = {forbidden, 6 if (e.profession // 2) == 4 else 12, 5 if e.land else -1}
        if 0 < e.levels[own] < 3 or e.levels[own] == 0 and room and own not in excluded:
            y5 = own
    picked = e.warfare and y5 in (10, 20, 27)
    y4 = kind()
    y6 = choose(-1, True, 1, -1, y5)
    y6 = choose(y6, room, 0, y4, y5)
    y6 = choose(y6, True, 2, -1, y5)
    y6 = choose(y6, room, 0, -1, y5)
    picked = picked or e.warfare and y6 in (10, 20, 27)
    y7 = choose(-1, room, 0, kind(), y5, y6)
    y7 = choose(y7, True, 1, -1, y5, y6)
    y7 = choose(y7, True, 2, -1, y5, y6)
    y7 = choose(y7, room, 0, -1, y5, y6)
    options = [y5, y6, y7]
    selected = 0
    if not e.human:
        wish = draw(0, 2)
        selected = wish if options[wish] >= 0 else 0
    return primary, options, selected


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
            r = vm.send("ClassIdentity", records["ClassIdentity"](subject=i))
            assert r.path == groups["ss types"][i] and r.removeBook == (i == 27)
        # Six Expert skills and the three parts of Warfare leave one free
        # place. Without Warfare or with another skill, none remain.
        e = records["HeroLevel"](phase=2, human=True, land=True, warfare=True)
        e.limit = 8
        for skill in (0, 1, 2, 3, 4, 6, 10, 20, 27):
            e.levels[skill] = 3
        offered = list(vm.send_one("es_third_class", "HeroLevel", e).options)
        assert len(set(offered)) == 3 and all(i >= 0 and not e.levels[i] for i in offered)
        e.warfare = False
        assert list(vm.send_one("es_third_class", "HeroLevel", e).options) == [-1] * 3
        e.warfare = True
        e.levels[7] = 3
        assert list(vm.send_one("es_third_class", "HeroLevel", e).options) == [-1] * 3
        for _ in range(cases):
            faction, path = rng.randrange(9), rng.randrange(3)
            key = (faction+1)*10 + path
            area = [int(c) for c in str(groups["rates"][faction])]
            rate = [a+int(b) for a,b in zip(area, str(groups["rates"][9+path]))]
            e = records["HeroLevel"](phase=2, profession=2*faction, path=path, human=rng.randrange(2),
                                     land=rng.randrange(2), warfare=rng.randrange(2))
            e.limit = rng.randint(3, 28)
            for i in rng.sample(range(28), rng.randint(0, e.limit)):
                e.levels[i] = rng.randrange(1, 4) if i % 2 else 1
            wanted, values = [], []
            def draw(low, high):
                wanted.append((low, high))
                values.append(rng.randint(low, high))
                return values[-1]
            offer = class_offer(groups, rate, e, groups["class skills"][key], groups["forbidden skills"][key], draw)
            with vm.draws(*values) as ranges:
                r = vm.send_one("es_third_class", "HeroLevel", e)
            assert ranges == wanted
            assert (r.primary, list(r.options), r.selected) == offer


def rebirth(vm, ref, rng, cases):
    script = ref.script("es_mortal_heroes")
    assert "VRy11:R0/1/2 -y2;" in script and "VRy3:Sy2 *l *5 :100 +y2;" in script
    masters = {-1: [1, 22, 23, 27], 0: [2, 5, 11, 13], 1: [8, 24, 25, 26]}
    spells = [15, 16, 17, 20, 21, 23, 22, 18, 19, 26, 25]
    trainers = {8: 169, 28: 173, 32: 116, 58: 141, 10: 67, 24: 172, 26: 151, 82: 154}
    with vm.profile("es_mortal_heroes"):
        # A restrictive destination can invalidate the saved specialty.
        # The bounded fallback always has a replayable legal result.
        e = records["Rebirth"](3, 0, 1, again=True)
        e.draws[:] = (2, 0, 0, 0)
        e.banned[:] = [True] * 28
        e.unavailable[:] = [True] * 27
        with vm.draws():
            assert vm.send("Rebirth", e).retry
            e.draws[3] = 15
            assert vm.send("Rebirth", e).retry
            e.fallback = True
            r = vm.send("Rebirth", e)
            assert not r.retry and (r.ability, r.subject, r.path) == (2, 6, 0)
            e.draws[:] = r.draws
            e.fallback = False
            again = vm.send("Rebirth", e)
            assert not again.retry and (again.ability, again.subject) == (2, 6)
        lesson = records["RebornSkills"](3, 0, 2, 6)
        lesson.banned[:] = [True] * 28
        with vm.draws(0):
            assert list(vm.send("RebornSkills", lesson, skill=(-1, -1)).skill) == [-1, -1]
        lesson.banned[21] = False
        with vm.draws(0):
            assert list(vm.send("RebornSkills", lesson, skill=(-1, -1)).skill) == [21, -1]
        for i in range(2 * cases):
            e = records["Rebirth"](rng.randrange(18), rng.randrange(2), rng.randrange(2))
            town = e.profession // 2
            e.units[:] = [town * 14 + j * 2 for j in range(7)]
            e.banned[:] = [rng.random() < 0.1 for j in range(28)]
            e.unavailable[:] = [rng.random() < 0.1 for j in range(27)]
            # Lines 58 to 104: what the hero becomes, his primary skills, the two
            # coins and the number of the specialty, in this order.
            kind, coins = rng.randrange(3), [rng.randrange(2), rng.randrange(2)]
            path = 0 if kind == 2 else e.profession % 2 * 2 - 1
            low = [rng.randint(1, 2), rng.randint(1, 2), rng.randint(2, 3), rng.randint(2, 3)]
            top = 3 if not coins[0] else {-1: 7, 0: 6, 1: 10}[path]
            pick = rng.randint(0, top)
            with vm.draws(kind, *low, *coins, pick) as ranges:
                r = vm.send("Rebirth", e, second=-1, upgrade=-1, spell=-1)
            assert ranges == [(0, 2), (1, 2), (1, 2), (2, 3), (2, 3), (0, 1), (0, 1), (0, top)]
            assert r.path == path and list(r.draws) == [kind, *coins, pick]
            assert list(r.primary) == [low[0] - path, low[1] - path, low[2] + path, low[3] + path]
            # Lines 270 to 420.
            made, spell, more = None, -1, (-1, -1)
            if not coins[0]:
                skill = masters[path][pick]
                skill = 12 if skill == 27 and town == 4 else 2 if skill == 5 and e.land else skill
                made = None if e.banned[skill] else (0, skill)
            elif path == -1:
                unit = 146 if pick == 7 else e.units[pick]
                made = 1, unit
                if coins[1] and unit in trainers and (trainers[unit] < 145 or e.expanded):
                    made, more = (6, unit), (unit + 1, trainers[unit])
            elif path == 0:
                made = 2, pick
            elif coins[1] and pick >= 7:
                made = 3, pick - 7
            else:
                spell = 24 if pick == 10 and town == 4 else spells[pick]
                made = None if e.unavailable[spell] else (3, spell)
            assert r.retry == (made is None)
            if made:
                assert (r.ability, r.subject) == made and (r.second, r.upgrade) == more
                assert r.spell == spell
                # Lines 565 to 568: the same specialty again, without a draw.
                e.again = True
                e.draws[:] = r.draws
                with vm.draws():
                    again = vm.send("Rebirth", e, second=-1, upgrade=-1, spell=-1)
                assert (again.ability, again.subject, again.second, again.upgrade, again.spell) == (*made, *more, spell)
                # Lines 120 to 182.
                flags, school = rng.randrange(8), rng.randrange(16)
                extras = {-1: [6, 9, 10, 20, 23, 27], 0: [0, 2, 3, 4, 11, 18, 21], 1: [7, 8, 24, 25, 26]}[path]
                n = rng.randrange(len(extras))
                if made[0] == 0:
                    want = [made[1], -1]
                else:
                    if made[0] == 2:
                        first = 13
                    elif made[0] == 3:
                        first = next((k for bit, k in ((4, 16), (8, 17), (2, 14), (1, 15)) if school & bit), 4)
                    else:
                        first = 1 if flags & 4 else 19 if flags & 2 else 22
                    want = [first, 12 if town == 4 and extras[n] in (6, 7) else extras[n]]
                with vm.draws(*([n] if made[0] else [])) as ranges:
                    r = vm.send("RebornSkills", records["RebornSkills"](e.profession, path, *made, flags, school),
                                skill=(-1, -1))
                assert list(r.skill) == want and r.mastery == (1 if made[0] else 2) and ranges == ([(0, len(extras) - 1)] if made[0] else [])
            aura, unit = rng.randrange(-1, 4), rng.choice((3, 149))
            values = dict(attack=rng.randrange(3), defense=rng.randrange(24), low=rng.randrange(6),
                          high=rng.randrange(5, 9), speed=rng.randrange(10))
            r = vm.send("BattleTraits", records["BattleTraits"](unit, aura), **values)
            # Lines 470 to 509. The arrow towers (149) are left out.
            if unit != 149 and aura >= 0:
                key = ("attack", "defense", "high", "speed")[aura]
                values[key] = (values["attack"] // 2, values["defense"] // 2, min(values["low"], values["high"]),
                               values["speed"] // 2 if values["speed"] >= 2 else values["speed"])[aura]
            assert {key: getattr(r, key) for key in values} == values
            level, damage = rng.randrange(1, 75), rng.randrange(100000)
            hit = records["DamageContext"](spell=17, base=damage)
            hit.caster.level, hit.caster.spellSpecialty, hit.caster.reborn = level, 17, True
            for event in ("BattleDamage", "BattleEstimate"):
                result = vm.send_one("es_mortal_heroes", event, records[event](hit=hit), damage=damage)
                assert result.damage == damage + level*damage//20


def bounties(vm, ref, rng, cases):
    script = ref.script("es_bounty_hunting")
    assert "VRy2:Sy1 *1300;" in script and "VRy3:Sy1 -1 :7 +1 *750;" in script
    assert "VRy2:Sy1 *300;" in script and "VRy2:Sy1 -1 :28 +1;" in script
    with vm.profile("es_bounty_hunting"):
        # The last day of a map is bounded by the unsigned month, not by the
        # backpack, gold, or the signed short returned by get_current_turn().
        last = 65535 * 28
        for day in (1792, 1793, 3333, 3334, 9331, 9332, 32767, 32768, last):
            with vm.draws(25):
                r = vm.send("Bounty", records["Bounty"](day, day))
            assert r.spawn and r.experience == 300*day and r.nextDay == day + 3
            assert r.equipment == math.ceil(day/28) and r.reward == 750*math.ceil(day/7)
            e = records["BattleReward"](winner=0, loser=1, finishHeroes=1, human=1,
                                        level=1, loserLevel=1, bounty=r.reward)
            claim = vm.send_one("es_bounty_hunting", "BattleReward", e)
            assert claim.claim and claim.payment.change[6] == r.reward

        # HE:C0 stores a full integer for each slot. Try both sides of
        # VR's signed overflow and let a subtraction wrap it back again.
        overflow = (1 << 31) // 1300 + 1
        for day in (12000, overflow-1, overflow, overflow+1, last):
            army = records["RogueArmy"](day)
            fight = 1000 if day == overflow else 100
            army.fight[0] = fight
            with vm.draws(*([0] * 8)):
                r = vm.send("RogueArmy", army)
            remaining = c.c_int32(day*1300).value
            for i in range(4):
                count = max(1, remaining//((4-i)*fight))
                assert r.counts[i] == count
                remaining = c.c_int32(remaining - count*fight).value
        # An ordinary leader can use a book already held or granted at four Knowledge.
        for knowledge, book, specialist, learns in ((3, 0, 0, False), (3, 1, 0, True),
                                                    (4, 0, 0, True), (2, 0, 3, True)):
            e = records["RogueKit"](8, knowledge, 0, specialist, 1, book)
            r = vm.send("RogueKit", e)
            assert bool(r.learns) == learns
            assert r.spells == (knowledge//3 + 1 if learns else 0)

        assert not vm.send("RogueKit", records["RogueKit"](8, 2, 0, 3, -1, 0)).learns
        assert vm.send("RogueKit", records["RogueKit"](8, 2, 0, 3, 0, 0)).learns
        for knowledge in (149, 150, 249):
            e = records["RogueKit"](last, knowledge, 3, 3, 1, 1)
            assert vm.send("RogueKit", e).spells == knowledge//3 + 1

        for _ in range(cases):
            tiles = rng.randint(1296, 80000)
            assert vm.send("BountyBoard", records["BountyBoard"](tiles), slots=1).slots == min(8, tiles // 5000 + 1)
            day = rng.randint(1, 1500) if rng.randrange(3) else rng.randint(6, 9)
            cooldown, roll = max(0, day+rng.randint(-6, 2)), rng.randint(1, 50)
            # Lines 217 to 227: the days first, then the draw.
            open_, spawn = day >= 8 and day >= cooldown, roll <= 25
            with vm.draws(*([roll] if open_ else [])) as ranges:
                r = vm.send("Bounty", records["Bounty"](day, cooldown))
            assert ranges == ([(1, 100)] if open_ else []) and r.spawn == (open_ and spawn)
            if r.spawn:
                assert r.reward == (day+6)//7*750 and r.nextDay == day + 3
                assert r.equipment == (day+27)//28 and r.patrol == 10 and r.experience == day*300
                # Line 346.
                assert [getattr(r.grant, k) for k in ("wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold")
                        ] == [30, 15, 30, 15, 15, 15, 30000]
            army = records["RogueArmy"](day)
            army.fight[:] = [rng.randint(30, 20000) for _ in army.fight]
            draws = [rng.randrange(10) for _ in range(8)]
            with vm.draws(*draws) as ranges:
                r = vm.send("RogueArmy", army)
            assert ranges == [(0, 9)] * 8
            remaining = 1300 * day
            for i in range(4):
                town, slot = draws[2 * i:2 * i + 2]
                unit = 14*town+slot + 11*(town == 9)
                unit = {120:123, 121:127, 145:125, 146:129}.get(unit, unit)
                assert r.units[i] == unit
                number = max(1, remaining//((4-i)*army.fight[unit]))
                assert r.counts[i] == number
                remaining -= number*army.fight[unit]
            # Lines 288 to 306.
            e = records["RogueKit"](day, rng.randrange(1, 40), rng.randrange(4), rng.randrange(5),
                                    rng.randrange(3), rng.randrange(2))
            r = vm.send("RogueKit", e)
            assert r.book == (e.knowledge > 3)
            assert r.learns == (e.book or r.book or (e.specialty == 3 and 0 <= e.subject < 70))
            if r.learns:
                assert (r.spells, r.maxLevel) == (e.knowledge//3 + 1, max(2, min(e.wisdom + 2, e.knowledge)))
            # Lines 566 to 588.
            human = rng.randrange(2)
            room = rng.randrange(2)
            e = records["BattleReward"](winner=0, loser=1, finishHeroes=1, bounty=750,
                room=room, canHire=room, human=human, interactive=human,
                level=rng.randint(1, 50), loserLevel=rng.randint(1, 50))
            r = vm.send_one("es_bounty_hunting", "BattleReward", e)
            assert r.claim and r.offer == (0 if not human else 2 if room else 3)
            assert r.hire == (not human and room and (e.loserLevel > e.level or e.loserLevel >= 15))
            assert r.payment.change[6] == (750 if (human or room) and not r.hire else 0)


def achievements(vm, ref, rng, cases):
    script = ref.script("es_achievements")
    effects = {int(i): int(v) for i, v in re.findall(r"VRx3&x1=(\d+):S(\d+) \*x2;", script)}
    assert len(effects) == 15 and "VRy1:S20000;" in script and "VRy1:*2;" in script
    intervals = (3, 5, 1, 3, 3, 2, 20000, 20000, 20000, 1, 1, 1, 2, 2, 3)
    with vm.profile("es_achievements", "es_field_repairs", "es_battle_experience", "es_bounty_hunting"):
        assert vm.order("BattleReward") == [("es_bounty_hunting", 400), ("es_battle_experience", 390),
                                             ("es_field_repairs", 380), ("es_achievements", 370)]
    with vm.profile("es_achievements"):
        for progress in (0, 15, 18, 24, 27):
            for human in (0, 1):
                e = records["Achievement"](14, b"Catherine", progress, 3, human, 4, 8, 0)
                scholar = vm.send("Achievement", e)
                assert scholar.rank == min(9, progress // 3 + 1)
                assert scholar.progress == min(27, progress + 3)
                assert scholar.trigger == (progress >= 27 or (progress >= 15 and not human))
        event = records["Achievement"](10, b"Cath%{y}", 0, 1, 1, 0, 0, 0)
        assert vm.send("Achievement", event).title == b"{Cath%{y}} Achievement Obtained!"
        for progress in (0, 1, 4, 5, 9):
            for roll in (0, 9, 10, 49, 50, 89, 90):
                event = records["Achievement"](10, b"Catherine", progress, 0, 0, 4, roll, 0)
                result = vm.send("Achievement", event)
                assert result.trigger == (progress > 0 and roll < min(9, progress + 4) * 10)
        # Lines 665-690. The human check guards the change to the stacks.
        # A visible AI attack still gets the Frenzy cue. The test in
        # find_evasion.h checks which squares actually change.
        for kind in (6, 7, 8):
            for human in (0, 1):
                for points, rank in ((19999, 0), (20000, 1), (20000 * 256, 9)):
                    e = records["Achievement"](kind, b"Catherine", points, 0, human, 3, 0, 1)
                    result = vm.send("Achievement", e)
                    effective = min(9, rank + 3) if rank and not human else rank
                    assert result.rank == rank and result.effect == effective * effects[kind]
        for i, interval in enumerate(intervals):
            targets = [interval * (2**j if 6 <= i <= 8 else j+1) for j in range(9)]
            for n in range(1, max(10, cases//8)+1):
                progress = targets[n-1]-1 if n <= 9 else rng.randint(0, targets[-1])
                gain = 1 if n <= 9 else rng.randint(0, interval)
                roll, human, level = rng.randrange(100), rng.randrange(2), rng.randrange(5)
                # Each merit has its own draw: 1 to 4 for the collector (line 284), 0 to 9 for the
                # scholar of the map (line 1194), a percentage for the others.
                roll %= {1: 4, 14: 10}.get(i, 100)
                e = records["Achievement"](i, b"Catherine", progress, gain, human, level, roll, 1)
                r = vm.send("Achievement", e)
                before = sum(progress >= target for target in targets)
                rank = sum(progress + gain >= target for target in targets)
                assert r.rank == rank and r.increase == (rank > before)
                assert r.progress == max(0, min(progress+gain, targets[-1]))
                # Line 721 adds the points of one rank to a courier with each new one.
                active = before + (level if before and not human and i != 9 else 0)
                if i != 5:  # line 568 knows no limit
                    active = min(9, active)
                effect = effects[i] * (1 if i == 9 else active)
                assert r.effect == effect and bool(r.title) and b"@Effect@" not in r.message
                if i == 1:
                    quote = records["AdventureQuote"](progress=progress, computer=not human, difficulty=level)
                    quote.goods.kind, quote.goods.unit = 2, 1
                    with vm.draws(roll) as ranges:
                        pickup = vm.send_one("es_achievements", "AdventureQuote", quote)
                    assert ranges == [(0,3)] and pickup.atPickup == (active//4 + int(roll < active%4))
                if i >= 10:
                    assert r.trigger == (roll < (active if i == 14 else effect))

        @c.CFUNCTYPE(c.c_void_p, c.c_char_p)
        def translated(key):
            return c.addressof(template) if key == b"opt760.Header2" else None

        vm.lib.EraTranslateV1.argtypes = [c.c_void_p, type(translated)]
        vm.lib.EraTranslateV1.restype = None
        template = c.create_string_buffer(b"@HeroName@")
        vm.lib.EraTranslateV1(vm.handle, translated)
        for text, expected in ((b"{@HeroName@} gagne!}", b"{Gem} gagne!"),
                               (b"Victoire de {@HeroName@}", b"Victoire de {Gem}"),
                               (b"{Victoire de @HeroName@}", b"{Victoire de Gem}")):
            template = c.create_string_buffer(text)
            e = records["Achievement"](10, b"Gem", 0, 1, 1, 0, 0, 0)
            assert vm.send("Achievement", e).title == expected


def night(vm, ref, rng, cases):
    script = ref.script("es_nightly_scouting")
    dx, dy = [0]*25, [0]*25
    for axis, index, value in re.findall(r"VRy([12])&x16=(\d+):([+-]\d+);", script):
        (dx if axis == '1' else dy)[int(index)-1] = int(value)
    assert len(set(zip(dx,dy))) == 25
    assert "VR(maxEvents:y):S(level) +1 *(size) *(size) :36;" in script
    ref.texts("es_nightly_scouting")
    with vm.profile("es_nightly_scouting"):
        # Final settlement follows bounty, repairs and Slayer credit. The
        # original participants may include hero zero in either position.
        assert ("es_nightly_scouting", 360) in vm.order("BattleReward")
        def transfer(**changes):
            facts = dict(winner=0, loser=5, defeated=True, finishHeroes=True, followers=3, interactive=True)
            reward = records["BattleReward"](**{**facts, **changes})
            return vm.send_one("es_nightly_scouting", "BattleReward", reward)

        for excluded in (dict(stage=1), dict(surrendered=True), dict(retreated=True), dict(defeated=False),
                         dict(finishHeroes=False), dict(winner=-1), dict(loser=-1), dict(loser=0), dict(followers=0)):
            assert not any(bytes(transfer(**excluded))), excluded
        for ai in (dict(simulated=True), dict(interactive=False)):
            result = transfer(**ai)
            assert result.followers == 1 and not result.prompt and not any(result.payment.change)
        for n in (1, 3, 1000000):
            result = transfer(winner=5, loser=0, followers=n)
            assert result.followers == 2 and result.payment.change[6] == 200 * n
            assert result.prompt == ref.say("es.795.assassins.capture")
            name = ref.say("es.795.assassins." + ("singName" if n == 1 else "plurName"))
            assert result.hints[0].value == str(n).encode() + b" " + name[:12]
        for n in (1, 2, 3, 5, 6, 8, 9, 15, 101):
            e = records["BattleDeploy"](stage=2, enemies=n, groups=1)
            r = vm.send_one("es_nightly_scouting", "BattleDeploy", e)
            assert r.groups == max(i for i in (1, 2, 3) if n % i == 0) and r.rescueHex == 94
        for level, scope, glass in itertools.product(range(4), range(2), range(2)):
            area = rng.choice((36,72,108,144))**2 * rng.choice((1,2))
            query = records["MapScan"](stage=5, squares=area)
            scan = vm.send_one("es_nightly_scouting", "MapScan", query)
            assert scan.scatter == area//36 and not scan.count
            patrol = records["Turn"](phase=3, day=2)
            patrol.players[0].alive = True
            first = vm.send_one("es_nightly_scouting", "Turn", patrol)
            assert (first.scatter, first.step, first.walk) == (1, 1, 0)
            patrol.step, patrol.reply = 1, 1
            assert vm.send_one("es_nightly_scouting", "Turn", patrol).walk == 2
            patrol.subject, patrol.step, patrol.reply = 1, 0, 0
            patrol.hero.skills[3] = level
            patrol.hero.inventory.body[9] = 52 if scope else -1
            patrol.hero.inventory.body[10] = 53 if glass else -1
            r = vm.send_one("es_nightly_scouting", "Turn", patrol).search
            n = 5 + (level+scope+glass)*4
            assert r.count == n
            assert list(r.dx[:n]) == dx[:n] and list(r.dy[:n]) == dy[:n]
        for phase, day, alive in ((1,2,True), (3,1,True), (3,2,False)):
            rest = records["Turn"](phase=phase, day=day)
            rest.players[0].alive = alive
            assert not vm.send_one("es_nightly_scouting", "Turn", rest).scatter
            rest.subject = 1
            assert not vm.send_one("es_nightly_scouting", "Turn", rest).search.count
        assert ("es_nightly_scouting", 2200) in vm.order("Turn")
        for stage in range(5):
            inactive = records["MapScan"](stage=stage, squares=3600)
            assert not vm.send_one("es_nightly_scouting", "MapScan", inactive).scatter
            assert not vm.send_one("es_nightly_scouting", "MapSite", records["MapSite"](stage=stage)).action
        undead = {(int(a), int(b)): int(u) for a, b, u in re.findall(
            r"VRy5&y4=(\d)/x9=(\d):S(\d+);", script)}
        assert len(undead) == 21
        for k in range(max(18, cases)):
            e = records["MapSite"](day=rng.randint(2, 650), stage=5, artifact=-1)
            for i in range(126):
                e.troops[i] = i
            wanted, values = [], []

            def draw(low, high):
                wanted.append((low, high))
                values.append(rng.randint(low, high))
                return values[-1]
            # Lines 315 to 365. The numbers of the parts are those of "y11" to "y15".
            wanted.append((1, 9))
            kind = k % 9
            values.append(kind + 1)
            s = records["NightSite"](kind=kind, unit=-1, other=-1)
            twice = lambda n: 200 if n == 6 else 2 if n in (0, 2) else 1
            if kind == 0:
                s.resource, s.quantity = draw(0, 6), draw(5, 13)
                s.unit, s.subtype = draw(0, 7) * 14 + s.quantity - 5, draw(15, 25)
                s.quantity *= twice(s.resource)
            elif kind == 2:
                s.subtype, s.variant, s.quantity = draw(0, 3), draw(0, 4), draw(0, 1)
            elif kind == 3:
                s.subtype, s.variant, s.resource = draw(0, 3), draw(1, 3), draw(0, 6)
                s.quantity = s.variant * 5 * twice(s.resource)
            elif kind == 4:
                s.quantity = draw(1, 5)
            elif kind == 5:
                s.subtype, s.quantity, s.variant = draw(0, 3), draw(1, 3), draw(0, 2)
            elif kind == 6:
                s.quantity = draw(75, 125)
            elif kind == 7:
                town = draw(0, 8)
                foe = (town + 3 + draw(0, 3)) % 9
                level, better = draw(0, 6), draw(0, 1)
                other = min(6, level + 1 + draw(0, 2))
                s.unit = town * 14 + level + 7 * better
                s.other = foe * 14 + other + 7 * draw(0, 1)
                s.quantity = draw(4, 12)
            elif kind == 8:
                s.subtype = e.day + draw(10, 30)
                s.quantity, s.resource = draw(50, 100) * s.subtype // 500 * 500, 6
            if kind == 1:
                # The game draws the artifact (line 326) and asks again, line 327 to 331.
                with vm.draws(2):
                    placed = vm.send_one("es_nightly_scouting", "MapSite", e)
                assert schema.siteAction.names.split()[placed.action] == "artifact"
                assert schema.siteQuality.names.split()[placed.quality] == "common"
                e.artifact, e.rarity = 9, rng.choice((2, 4))
                wanted, values = [], []
                s.subtype, s.resource = 9, draw(0, 6)
                s.quantity = e.rarity * 1000 // {6: 1, 0: 250, 2: 250}.get(s.resource, 500)
            with vm.draws(*values) as ranges:
                placed = vm.send_one("es_nightly_scouting", "MapSite", e)
            fields = lambda t: {name: getattr(t, name) for name, _ in t._fields_}
            assert schema.siteAction.names.split()[placed.action] == "encounter"
            assert ranges == wanted and fields(placed.site) == fields(s)

            event = records["AdventureUse"]()
            visitor, fight = event.offer.visit, event.search
            visitor.origin = schema.visitOrigin.names.split().index("search")
            visitor.human, visitor.day = k // 9 % 2, e.day
            fight.site = s
            fight.mana, fight.movement = rng.randrange(150), rng.randrange(2600)
            item = rng.choice((73, 73, 73, -1))
            fight.inventory.pack[3] = item
            fight.prices[3], fight.quality[3] = rng.randrange(8000), rng.choice((2, 4, 8, 16))
            fight.wearing, fight.mithril = rng.randrange(2), rng.randrange(2)
            fight.inventory.body[3], fight.fits[3] = -1, True
            fight.tier, fight.value = rng.randrange(7), rng.randrange(3000)
            funds = visitor.wallet.resources
            fight.names[0].value, fight.names[1].value, fight.names[2].value = b"Wolf", b"Wolves", b"Imps"
            for i in range(197):
                fight.fight[i] = 100+i
                fight.hp[i] = 20+i
            for i in range(8):
                funds[i] = rng.randrange(80 if i!=6 else 40000)
            for i in range(7):
                if rng.randrange(4):
                    most = rng.choice((5000, 9000))
                    fight.troops[i] = records["Company"](i, rng.randint(1, 60), rng.randrange(7), 100+i, 10, 100,
                        rng.randrange(1000) * 9, most, *(rng.randrange(2) for _ in range(4)))
                else:
                    fight.troops[i].unit = -1
            wanted, values = [], []
            take, give, more = [0] * 8, [0] * 8, dict(buy=-1, primary=-1, exchange=-1, slot=-1, guards=-1, ally=-1)

            def weigh(rule, by, least):
                """FU8098, lines 176 to 211."""
                found = -1
                for i, t in enumerate(fight.troops):
                    if t.unit < 0 or t.count < 1 or (rule == 1 and (t.shooter or t.flyer)) or (
                            rule == 2 and not t.shooter) or (rule == 3 and not t.flyer) or (rule == 4 and not t.living):
                        continue
                    n = (t.level, t.fight, t.count, t.count * t.fight, t.experience)[by]
                    if found < 0 or (n < best if least else n > best):
                        found, best = i, n
                return found
            human, used, wish = visitor.human, True, True
            if kind == 0:       # lines 378 to 408
                give[s.resource] = s.quantity
                if human:
                    draw(0, 7)
                    if s.resource == 6:
                        draw(0, 1200)
                    draw(0, 11)
                    more.update(guards=s.unit, count=s.subtype)
            elif kind == 1:     # lines 410 to 452
                used = funds[s.resource] >= s.quantity
                take[s.resource], more["buy"], wish = s.quantity, s.subtype, not fight.wearing
            elif kind == 2:     # lines 454 to 505
                at = weigh(s.subtype, s.variant, s.quantity)
                t = fight.troops[at]
                used = at >= 0 and t.experience < t.tenth
                if used:
                    cost = max(100, t.fight * t.count * (100 - t.experience * 100 // t.tenth) // 500)
                    used, take[6] = cost <= funds[6], cost
                    wish = cost <= funds[6] // 2 and t.count >= (7 - t.level)**2 * 4
                    more.update(slot=at, train=1, spendMovement=fight.movement)
            elif kind == 3:     # lines 507 to 547
                used, wish = funds[s.resource] >= s.quantity, s.quantity <= funds[s.resource] // 2
                take[s.resource] = s.quantity
                more.update(primary=s.subtype, points=s.variant, spendMovement=300 * s.variant)
            elif kind == 4:     # lines 549 to 593
                used = fight.mana >= 20 * s.quantity
                wish = human or fight.mana >= 40 * s.quantity
                if used and wish:
                    for i in range(7 + fight.mithril):
                        give[i] = draw(1, 1 + s.quantity) * (100 if i == 6 else 1)
                more["spendMana"] = 20 * s.quantity if wish else 0
            elif kind == 5:     # lines 596 to 659
                at = weigh(4, (0, 2, 3, 4)[s.subtype], s.subtype != 1)
                used, t = at >= 0, fight.troops[at]
                if used:
                    tier = min(7, t.level + s.quantity)
                    if tier == 0:
                        continue    # a troop of level 0 and no tier: line 611 on know no answer
                    made = undead[tier, s.variant]
                    if made == 196 and t.hp * t.count < fight.hp[196]:
                        made = 154
                    wish = tier >= 3
                    more.update(slot=at, exchange=made, amount=min(t.count, t.count * t.fight // fight.fight[made] + 1))
            elif kind == 6:     # lines 661 to 730
                used, wish, rarity = item >= 0, s.quantity >= 100, fight.quality[3]
                resource, least = 0, funds[0] // 2
                for i in range(1, 7):
                    n = funds[i] // (2 if i == 2 else 1000 if i == 6 else 1)
                    if n < least:
                        resource, least = i, n
                if used:
                    draw(0, 0)
                n = fight.prices[3] * s.quantity // 100 * {2: 4, 4: 5, 8: 6, 16: 7}[rarity] // 4
                give[resource] = n // 500 * 500 if resource == 6 else n // (400 if resource in (0, 2) else 800)
                more["sell"] = 3
            elif kind == 7:     # lines 733 to 848
                saved = e.day * 3 // (fight.tier + 1)**2 + 1
                foes = saved * fight.fight[s.unit] * s.quantity // 3 // fight.fight[s.other] + 1
                danger, bounty = foes * fight.fight[s.other], fight.value // 2
                more.update(ally=s.unit, aided=saved, gold=bounty)
                if human:
                    draw(0, 2)
                    draw(0, 2)
                    more.update(guards=s.other, count=foes)
                else:
                    power = sum(t.count * t.fight for t in fight.troops)
                    wish = power // 2 >= danger
                    if wish and power // 5 < danger:
                        give[6] = saved // 2 * bounty
                    elif wish:
                        room = next((i for i, t in enumerate(fight.troops) if t.unit < 0), -1)
                        weak = weigh(0, 3, True)
                        t = fight.troops[weak]
                        if room < 0 and t.count * t.fight * 3 < saved * fight.fight[s.unit]:
                            room = weak
                        if room < 0:
                            give[6] = saved * bounty
                        else:
                            more.update(slot=room, exchange=s.unit, amount=saved)
            else:               # lines 928 to 965
                used = funds[6] >= s.quantity
                take[6], more["hire"] = s.quantity if human else s.quantity // 2, s.subtype
            with vm.draws(*values) as ranges:
                response = vm.send_one("es_nightly_scouting", "AdventureUse", event)
            r = response.cards
            assert schema.adventureMode.names.split()[response.mode] == ("cards" if used else "pass"), (kind, fields(s))
            if not used:
                assert not any(r.payment.change) and not wanted
                continue
            delta = [credit-debit for credit,debit in zip(give,take)]
            assert ranges == wanted and list(r.payment.change) == delta, (kind, delta, list(r.payment.change))
            assert r.revise == (kind in (2, 5))
            assert r.large == (kind == 4) and r.refresh == (kind not in (5, 7))
            assert {key: getattr(r, key) for key in more} == more, (kind, more)
            if not human:
                assert response.pick == wish, kind
            else:
                assert r.question == ref.say(f"es.795.events.{kind + 1}.question")
                shown = ref.named[f"es.795.events.{kind + 1}.{ {1: s.resource, 2: s.subtype, 3: s.subtype}.get(kind, 0)}"]
                assert r.text.decode("cp1252") == shown.replace("@defenders@", "Wolves").replace("@attackers@", "Imps")
        # Lines 974–1184. Slot 20 has a landing, slot 1 is surrounded,
        # the tent and the empty slots have no place in the shuffled list.
        for side in (0, 1):
            order = records["BattleAction"](stage=12)
            order.actor.side, order.actor.count = side, 1
            order.raid.count = 8
            for slot, unit in ((0,147), (1,0), (20,13)):
                enemy = order.raid.targets[slot]
                enemy.unit, enemy.generation = unit, slot+1
            reachable = order.raid.targets[20]
            reachable.count, reachable.landings[0], reachable.landings[1] = 2, 87, 90
            def activate(*numbers):
                with vm.draws(*numbers):
                    return vm.send_one("es_nightly_scouting", "BattleAction", order)
            for miss in (1, 2, 3):
                assert not any(bytes(activate(miss)))
            for draws, hex_ in (((0, 1, 0), 87), ((0, 0, 0, 1), 90)):
                r = activate(*draws)
                assert r.raid.strike and (r.raid.slot, r.raid.hex, r.raid.unit) == (20, hex_, 143)
                assert (r.raid.attack, r.raid.defense, r.raid.hp, r.raid.low, r.raid.high) == (10, 10, 20, 5, 7)
                mine, other = (r.left, r.right) if side == 0 else (r.right, r.left)
                assert mine[0].write and mine[0].value == 1 and not other[0].write
            reachable.count = 0
            assert not any(bytes(activate(0, 1, 0)))
            order.raid.idle = True
            assert not any(bytes(activate()))
            order.raid.idle, order.battle.placement = False, True
            assert not any(bytes(activate()))
            order.battle.placement, order.raid.count = False, 0
            assert not any(bytes(activate()))
            order.raid.count = 1
            (order.left if side == 0 else order.right)[0] = 1
            assert not any(bytes(activate()))
            order.stage = 4
            r = activate()
            assert r.left[0].write == (side == 0) and r.right[0].write == (side == 1)
            assert not (r.left[0].value or r.right[0].value)


def screen_event(*, key="none", role="none", digit=-1, slot=-1, **fields):
    """Use logical input names. The hardware-to-role adapter is exercised in the game."""
    if fields.get("button"):
        role = "button"
    return records["ScreenCommand"](key=schema.screenKey.names.split().index(key), digit=digit, slot=slot,
                                    role=schema.screenRole.names.split().index(role), **fields)


def issue(vm, module, event):
    return vm.send_one(module, "ScreenCommand", event, picture=-1, clicks=event.clicks)


def requested(result):
    action = schema.screenAction.names.split()[result.action]
    if action in ("panel", "save", "mode", "navigate", "order"):
        field = "move" if action == "navigate" else action
        return schema.records["ScreenCommandResult"][field].names.split()[getattr(result, field)]
    return action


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
            key = rng.choice(["S", "F5", rng.choice(schema.screenKey.names.split())])
            device, screen = rng.choice([0, rng.randrange(3)]), rng.choice([0, rng.randrange(8)])
            modifiers = rng.randrange(8)
            e = screen_event(screen=screen, device=device, down=i % 2, key=key, shift=modifiers & 1,
                             ctrl=modifiers >> 1 & 1, alt=modifiers >> 2)
            result = issue(vm, "quick_savings", e)
            active = not (modifiers or device or screen) and i % 2
            assert requested(result) == (key if active and key in ("S", "F5") else "none")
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
        # {~C9C9C9} is 0x19, {~F20202} 0x1c and {~} 0x1f, see scripts/text.luau.
        assert command(b"mouse").notice == b"\x19Execute commands by click\x1f ON"
        click = screen_event(screen=0, device=1, role="mapBack", down=1)
        assert requested(issue(vm, "easy_cheats", click)) == "repeatCommand"
        assert command(b"mouse").notice == b"\x19Execute commands by click\x1f \x1cOFF\x1f"
        assert requested(issue(vm, "easy_cheats", click)) == "none"

        # Select the shipped Russian dictionary through the game's translation callback.
        source = ref.root / "Mods/Easy Cheats/Lang/ru/easy cheats.json"
        ru = json.loads(source.read_text("utf-8-sig"))
        aliases = ru["easy_cheats"]["cheat"]
        assert command(aliases["angels"].encode("cp1251")).action == 0
        words = {key.encode(): c.create_string_buffer(value.encode("cp1251"))
                 for key, value in texts.flatten(ru)}

        @c.CFUNCTYPE(c.c_void_p, c.c_char_p)
        def translated(key):
            return c.addressof(words[key]) if key in words else None

        vm.lib.EraTranslateV1.argtypes = [c.c_void_p, type(translated)]
        vm.lib.EraTranslateV1.restype = None
        vm.lib.EraTranslateV1(vm.handle, translated)
        for expected, line in enumerate(lines, start=2):
            name = re.search(r"easy_cheats\.cheat\.(\w+)\)", line)[1]
            for spelling in (aliases[name], aliases[name].upper()):
                for battle in (0, 1):
                    e = records["ChatCommand"](battle, f" {spelling} ".encode("cp1251"))
                    actual = vm.send("ChatCommand", e).action
                    assert actual == (expected if not battle or expected in (10, 12, 13) else 0), spelling

        def alias(name):
            return aliases[name].upper().encode("cp1251")

        assert command(b"Spells").action == 10
        assert command(alias("angels")).action == 3
        assert command(alias("help")).notice.startswith(b"{Easy Cheats}")
        assert command(alias("mouse")).action == 1 and requested(issue(vm, "easy_cheats", click)) == "repeatCommand"
        assert command(alias("mouse")).action == 1 and requested(issue(vm, "easy_cheats", click)) == "none"
        assert command(alias("rem")).notice == alias("angels")
        assert command(aliases["rep"].encode("cp1251")).action == 3
        assert command(b"rep").action == 3
        assert command(b"REP").action == 0
        assert command(alias("rep")).action == 0 and command(b"rem").notice == alias("rep")
        assert command(b"!!VRv1:S1;").action == 0
        words[b"easy_cheats.cheat.angels"] = c.create_string_buffer(b"")
        assert command(b" ").action == command(alias("angels")).action == 0


def map_hints(vm, ref, rng, cases):
    assert "OBJ_COVER_OF_DARKNESS" in ref.script("wog_no_cartographers")
    assert "(monAggression:y)=0" in ref.script("wog_no_free_joining")
    with vm.profile("wog_no_cartographers", "wog_no_free_joining", "wog_dwelling_hint"):
        map_scan(vm, "wog_no_cartographers", 0, 13)
        for i in range(cases):
            width = rng.choice([36, 72, 108, 144])
            kind = rng.choice([13, rng.randrange(232)])
            x = rng.randint(0, width)
            e = records["MapSite"](kind, 0, x, 0, 0, 2, width, 1)
            assert vm.send_one("wog_no_cartographers", "MapSite", e).action == int(kind == 13 and x < width)
            mood, owner, visitor = rng.randrange(-4, 11), rng.randrange(-1, 8), rng.randrange(8)
            e = records["AdventureQuery"](purpose=schema.queryPurpose.names.split().index("join"),
                                          disposition=mood,placedBy=owner)
            e.offer.visit.object = 54
            e.offer.visit.wallet.player = visitor
            with vm.draws():
                offer = vm.send_one("wog_no_free_joining","AdventureQuery",e)
                assert offer.handled and bool(offer.blocked) == (mood > 0 and visitor != owner)
                e.purpose = 2
                assert not vm.send_one("wog_no_free_joining","AdventureQuery",e).handled
                allied, occupied = rng.randrange(2), rng.randrange(2)
                e.offer.visit.object = (17,20)[i%2]
                e.stock = records["DwellingView"](b"Portal",owner,allied,b"Blue",occupied)
                result = vm.send_one("wog_dwelling_hint","AdventureQuery",e)
                assert result.handled == (allied and owner >= 0 and not occupied)
                if result.handled:
                    assert result.hint == b"{Portal}\n\nBlue"
                e.purpose = 1
                assert not vm.send_one("wog_dwelling_hint","AdventureQuery",e).handled


def framework(vm, ref, rng, cases):
    # Drive a library through the same module loader and event ABI as the game.
    code = b'''--!strict
local f = require("./framework")
local stream = require("./random_stream")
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
    local a, b = stream.new(n), stream.new(n)
    assert(a(9,9) == 9 and a(7,-1) == 7)
    local wide = a(-2147483648, 2147483647)
    local clipped = a(-2147483648, 0)
    assert(b(-2147483648, 2147483647) == wide)
    local small = a(-80,90)
    r.notice = table.concat({f.decorate(n), f.formatQuantity(n, width, digits),
        f.fuzzy(math.abs(n), "range"), seed, nextSeed, roll, wide, clipped, small}, "|")
end
return {onChatCommand=run}
'''
    package = vm.temp / "helpers.pack"
    package.write_bytes(vm.package.read_bytes() + f"mod probe 1 {len(code)}\n".encode() + code)
    # The helper probe only exists in this private pack. Its events test
    # the library, but cannot count as dispatches to installed listeners.
    standard, trace = vm.package, vm.log
    vm.package, vm.log = package, None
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
                assert fields[0] == (str(n) if n == -1000 else f"{n:,}".replace(",", " "))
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
                # The middle range rejects almost half of all words.
                local = seeded(n)
                assert list(map(int, fields[6:])) == [
                    local(-2147483648, 2147483647), local(-2147483648, 0), local(-80, 90)]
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
        vm.package, vm.log = standard, trace


def tobyn(vm, ref, rng, cases):
    def estate(level, rank, specialist, day, luck, mithril, choice, human=0, told=0):
        e = records["Turn"](phase=1, subject=1, player=0, interactive=human, day=day+7,
                            weekday=day, mithril=mithril)
        e.hero.skills[13], e.hero.level = rank, level
        e.hero.specialty, e.hero.luck = 13 if specialist else -1, luck
        e.memory[0], e.memory[2] = choice, told
        return e

    source = ref.script("wog_warfare")
    assert "WOG_193_UpdateWarfareLevel" in source and "3000" in source and "5000" in source
    words = ref.texts("wog_warfare")
    profile = ("wog_warfare", "wog_estates_i", "wog_estates_ii", "secondary_skills_scrolling",
               "wog_witch_huts", "wog_field_hospital", "wog_rampart_dragons", "wog_conflux_growth")
    text = lambda value: value.decode("cp1252")
    with vm.profile(*profile):
        for i in range(cases):
            members = (10, 20, 27)
            e = records["Warfare"]()
            e.mastery[:] = [rng.randrange(4) for _ in members]
            r = vm.send("Warfare", e, representative=-1)
            assert r.level == max(e.mastery) and r.representative == (20 if r.level else -1)
            e.change, e.current, e.skill, e.level = 1, rng.choice(members), rng.choice(members), rng.randrange(4)
            r = vm.send("Warfare", e, representative=-1)
            assert r.level == e.level
            assert r.representative == (e.current if e.level else -1)
            if r.level:
                view = records["HeroSheet"](warfare=r.representative)
                for skill in members:
                    view.mastery[skill] = r.level
                others = rng.sample(sorted(set(range(28)) - set(members)), rng.randrange(26))
                for skill in others:
                    view.mastery[skill] = 1
                visible = sorted(others + [10])
                visible[visible.index(10)] = r.representative
                view.requested = rng.randrange(4)
                check_skill_pages(vm, view, visible)
            # The offer of a level: one draw, and only without the skill.
            e = records["HeroLevel"](phase=5, warfare=True)
            pick = rng.randrange(3)
            with vm.draws(pick) as ranges:
                assert vm.send_one("wog_warfare", "HeroLevel", e).representative == members[pick]
            assert ranges == [(0, 2)]
            for member in members:
                e.ranks[member] = 1
            e.representative = 27
            with vm.draws() as ranges:
                assert vm.send_one("wog_warfare", "HeroLevel", e).representative == 27
            assert ranges == []

            level, rank = rng.randint(1, 120), rng.randrange(4)
            specialist, gear, upgraded = rng.randrange(2), rng.randrange(2), rng.randrange(2)
            result = vm.send("FieldHospital", records["FieldHospital"](
                rank, level, specialist, upgraded, gear), tents=gear)
            assert result.tents == gear + bool(rank) * (1 + specialist) * (1 if upgraded else 1 + level // 4)
            assert result.spells == max(1, rank) * specialist and result.cure == rank
            exp, choice, rank = rng.randrange(10000000), rng.randrange(16), rng.randint(1, 3)
            income = vm.send("Estates", records["Estates"](level, exp, rank, specialist, choice))
            assert income.extra == 5 * level * rank + 350 * (choice == 14) + min(
                5000 if specialist else 2000, exp // 1000 >> (3-rank))

            # Witch huts, lines 60 to 178.
            human, full, rank = rng.randrange(2), rng.randrange(2), rng.randrange(4)
            gold = rng.choice([0, 499, 500, 2999, 3000, 9000])
            witch = "wog_witch_huts"
            e = records["AdventureUse"]()
            visitor, lesson = e.offer.visit, e.offer.lesson
            visitor.object, visitor.human, visitor.wallet.resources[6] = 113, human, gold
            lesson.kind, lesson.full, lesson.topic, lesson.name, lesson.mastery = 2, full, 20, b"Warfare", rank
            r = vm.send_one(witch, "AdventureUse", e)
            yes, no = r.options
            if not human:
                assert not r.mode and not r.text
                end = records["AdventureEnd"](visit=visitor, arrived=True, sameObject=True)
                end.progress.skill, end.progress.mastery = lesson.topic, rank
                change = vm.send_one(witch, "AdventureEnd", end).change
                paid = rank == 1 and gold >= 500
                assert change.promote == paid and change.payment.change[6] == -500*paid
                end.sameObject = False
                assert not vm.send_one(witch, "AdventureEnd", end).change.promote
            elif rank >= 2:
                assert r.mode == 4 and yes.id and no.id and not yes.change.forgetSkill and no.change.forgetSkill
                assert text(r.text) == words["164001"] and text(no.after) == words["164002"]
            elif rank == 0 and full:
                assert r.mode == 2 and text(r.text) == words["164000"].replace("%Z-1", "Warfare")
            elif rank == 0:
                assert r.mode == 4 and yes.again and yes.change.promote and not yes.change.payment.change[6]
                assert text(r.text) == words["164003"].replace("%Z-1", "Warfare")
            else:
                assert r.mode == (4 if gold >= 3000 else 2) and r.pictures[1].id == 3000
                assert yes.change.promote == (gold >= 3000) and yes.change.payment.change[6] == -3000*(gold >= 3000)
                assert text(r.text) == words["164005" if gold >= 3000 else "164004"].replace("%Z-1", "Warfare")
            e.companion.status = 1
            assert not vm.send_one(witch, "AdventureUse", e).mode

            # The resource of the morning, FU2343.
            level, rank, specialist = rng.randint(1, 20), rng.randint(1, 3), rng.randrange(2)
            day, mithril, luck = rng.randint(1, 7), rng.randrange(2), rng.randint(-3, 12)
            choice, human, told = rng.randrange(16), rng.randrange(2), rng.randrange(2)
            first, chance = rng.randint(1, 6), rng.randrange(100)
            if choice and choice < 8 and level >= 10 and not rng.randrange(2):
                choice = 0
            wanted, draws = choice, []
            if wanted == 0 and level < 10:
                wanted = first
                draws.append(((1, 6), first))
            if wanted < 8 and specialist:
                wanted += 8
            notice = human and not told and rank == 3 and (level >= 10 or specialist)
            if wanted < 8 and level >= 10:
                wanted = 15 if rank == 3 and mithril else 8
            kind = wanted if wanted < 8 else day if wanted == 8 else wanted - 8
            if wanted == 15:
                draws.append(((0, 99), chance))
                kind = 7 if chance < (10 if luck == 0 else 10*luck) else day
            if kind == 7 and not mithril:
                kind = 6
            goods = [0]*8
            for resource in {1: (0, 2), 2: (1,), 6: (6,)}.get(kind, (kind,)):
                goods[resource] = 350 if resource == 6 else 1
            if wanted == 14:
                goods[6] = 0
            e = estate(level, rank, specialist, day, luck, mithril, choice, human, told)
            if notice:
                with vm.draws() as ranges:
                    tip = vm.send_one("wog_estates_ii", "Turn", e)
                assert not ranges and tip.step == 1 and tip.prompt.kind == 1
                assert not any(c.write for c in tip.memory) and not any(tip.payment.change)
                assert text(tip.prompt.text) == words["164015"].replace(
                    "%Z-1", words["164014"] if mithril else "")
                photos = [(20, 44)] + [(7, 0)] * int(mithril and level >= 10)
                assert [(pic.kind, pic.number) for pic in tip.prompt.pictures[:tip.prompt.count]] == photos
                e.step = tip.step
            with vm.draws(*(value for _, value in draws)) as ranges:
                r = vm.send_one("wog_estates_ii", "Turn", e)
            assert ranges == [span for span, _ in draws]
            assert not r.step and not r.prompt.kind
            assert r.memory[0].write and r.memory[1].write and r.memory[2].write == bool(notice)
            assert (r.memory[0].value, r.memory[1].value - 1, list(r.payment.change)) == (wanted, kind, goods)
            if notice:
                assert r.memory[2].value == 1

            # The window behind a click, WOG_191_ShowEstatesSkillDlg.
            area, left, mine = rng.randint(1, 3), rng.randrange(2), rng.randrange(2)
            given, base = rng.randrange(9), rng.randrange(3000)
            e = records["EstateView"](level, rank, specialist, day, luck, mithril, choice, given,
                                      exp, base, b"Basic", area, left, mine)
            state, draws = choice, []
            if level < 10 and state == 0:
                state = first
                draws = [(1, 6)]
            elif level >= 10 and state < 8:
                state = 8
            if state < 8 and specialist:
                state += 8
            with vm.draws(*([first] if draws and area == 1 else [])) as ranges:
                r = vm.send("EstateView", e)
            assert bool(r.handled) == (area == 1)  # Estates I leaves the other areas alone
            if area != 1:
                continue
            assert ranges == draws and r.choice == state
            assert bool(r.ask) == bool(left and mine and rank == 3 and state >= 8)
            if not mine or state < 8:
                key = "164023" if level < 2 else "164024" if level < 7 else "164025"
            elif state == 8:
                key = "164028" if not left else "164027" if rank == 3 else "164026"
            elif state < 15:
                key = "164029" if left else "164030"
            else:
                key = "164031" if left else "164032"
            percent = 10 if luck == 0 else min(100, max(0, 10*luck))
            ending = words[key].replace("%Z-3", words[str(164015 + day)]).replace(
                "%V2", str(level if key == "164024" else percent)).replace("%V3", str(luck))
            shown = state if state < 8 else day if state == 8 else state - 8 if state < 15 else given - 1
            assert bool(r.wood) == (shown == 1)
            assert r.resource == {1: 2, 2: 1, 7: 7 if mithril else 6}.get(shown, shown)
            assert r.amount == (350 if r.resource == 6 else 1)
            one = 5 * rank * level
            two = min(5000 if specialist else 2000, exp // 1000 >> (3-rank)) + 350 * (state == 14)
            assert text(r.text) == words["wog.191.dlg"].replace("@level@", "Basic").replace(
                "@gold@", str(base + one + two)).replace("@base@", str(base)).replace(
                "@bonus@", f" + {one} (Estates I) + {two} (Estates II)").replace("@end@", ending)
    # Compare every possible roll to the percentage shown for this hero.
    with vm.profile("wog_estates_ii"):
        e = records["Turn"](phase=1, player=0, day=1, weekday=1)
        assert not vm.send_one("wog_estates_ii", "Turn", e).walk
        e.day = 2
        assert vm.send_one("wog_estates_ii", "Turn", e).walk == 2  # roster, excluding garrisons
        e = estate(10, 2, 0, 1, 1, 0, 8)
        e.wallet.resources[0] = 2147483647
        assert list(vm.send_one("wog_estates_ii", "Turn", e).payment.change) == [0, 0, 1, 0, 0, 0, 0, 0]
        e.weekday, e.wallet.resources[6] = 6, 2147483298
        assert not any(vm.send_one("wog_estates_ii", "Turn", e).payment.change)
        e.wallet.resources[6] -= 1
        assert vm.send_one("wog_estates_ii", "Turn", e).payment.change[6] == 350
        for luck, percent in ((-1, 0), (0, 10), (1, 10), (9, 90), (10, 100), (11, 100)):
            view = records["EstateView"](10, 3, 0, 2, luck, 1, 15, 8, area=1, mine=1)
            ending = words["164032"].replace("%V2", str(percent)).replace("%V3", str(luck))
            assert ending in text(vm.send("EstateView", view).text)
            bars = 0
            for value in range(100):
                with vm.draws(value) as ranges:
                    e = estate(10, 3, 0, 2, luck, 1, 15)
                    grant = vm.send_one("wog_estates_ii", "Turn", e)
                    bars += grant.payment.change[7]
                assert ranges == [(0, 99)]
                assert grant.memory[1].value - 1 == (7 if value < percent else 2)
            assert bars == percent
    # Without Estates I the name and the rank open the window too.
    with vm.profile("wog_estates_ii", "wog_skill_text"):
        for area in (1, 2, 3):
            assert vm.send("EstateView", records["EstateView"](1, 1, 0, 1, 0, 0, 1, area=area)).handled
    with vm.profile("wog_estates_ii", "wog_skill_text 1"):
        for area in (1, 2, 3):
            assert vm.send("EstateView", records["EstateView"](
                1, 1, 0, 1, 0, 0, 1, area=area)).handled == (area == 1)
    # The names and the window of Warfare.
    names = {10: "164039", 20: "164040", 27: "164041"}
    for others, yellow in (((), ()), (("wog_war_machines_1",), (10, 27)), (("wog_war_machines_2",), (10,)),
                           (("wog_artillery",), (20,)), (("wog_first_aid",), (27,)), (("wog_field_hospital",), (27,))):
        with vm.profile("wog_warfare", *others):
            for skill, key in names.items():
                r = vm.send("Description", records["Description"](2, skill))
                assert text(r.text) == (f"{{{words[key]}}}" if skill in yellow else words[key]), (others, skill)
            assert text(vm.send("WarfareText", records["WarfareText"](1)).text) == words["164046"]
    # OnAfterErmInited comes after the skill texts of script 3.
    with vm.profile("wog_warfare", "wog_skill_text 0", "wog_artillery"):
        assert text(vm.send("Description", records["Description"](2, 20)).text) == "{" + words["164040"] + "}"
    with vm.profile("wog_warfare", "wog_skill_text 1"):
        assert text(vm.send("WarfareText", records["WarfareText"](1)).text) == words["164045"]


def training_and_magic(vm, ref, rng, cases):
    gold = [int(x) for x in re.findall(r":R\(RES_GOLD\)/(\d+);", ref.script("wog_dragonmaster"))]
    assert len(gold) == 4
    with vm.profile("wog_dragonmaster", "wog_berserker_flies", "wog_elemental_protection",
                    "wog_masters_of_life"):
        for school, rank in itertools.product(range(4), range(-1, 4)):
            ward = records["ElementalWard"](spell=42, school=1 << school, harmful=1, enchantment=1, rounds=9)
            ward.wards[:] = [-1]*4
            ward.wards[school] = rank
            ward.wards[(school+1)%4] = 3
            assert vm.send("ElementalWard", ward, rounds=9).rounds == [9, 8, 6, 5, 5][rank+1]
            ward.school = 15
            assert vm.send("ElementalWard", ward, rounds=9).rounds == 5
            ward.rounds = 1
            assert vm.send("ElementalWard", ward, rounds=1).rounds == 1
        for i in range(cases):
            e = records["Turn"](phase=1, player=0, weekday=i%7+1, day=1+i%14)
            e.players[0].localHuman = i%2
            e.policy.neutral = rng.randrange(2)
            result = vm.send_one("wog_masters_of_life", "Turn", e)
            assert result.walk == (e.day > 1)
            assert result.refresh == (e.day > 1 and e.players[0].localHuman)
            e.subject = 1
            e.hero.faction, e.hero.basic, e.hero.upgraded = i%9, i%9*14, i%9*14+1
            for slot in e.army:
                slot.unit = rng.choice([e.hero.basic, 139, -1, rng.randrange(145)])
                slot.count = 0 if slot.unit < 0 else 8
            r = vm.send_one("wog_masters_of_life", "Turn", e)
            enabled = e.day > 1 and e.hero.faction != 4 and not (e.hero.faction == 8 and e.policy.neutral)
            for before, change in zip(e.army, r.army):
                upgrade = enabled and before.unit in (139, e.hero.basic)
                assert change.replace == change.upgrade == upgrade
                assert change.unit == (e.hero.upgraded if upgrade else 0)
                assert not change.count and not change.train and not change.experience
            rank, school, spell = rng.randrange(-1,4), rng.randrange(4), rng.randrange(70)
            duration = rng.randint(1, 255)
            ward = records["ElementalWard"](spell, 1 << school, rng.randrange(2), rng.randrange(2), rounds=duration)
            ward.wards[:] = [-1]*4
            ward.wards[school] = rank
            r = vm.send("ElementalWard", ward, rounds=duration)
            ratio = [80, 67, 50, 50][rank]
            affected = 14 < spell < 66 and ward.harmful and ward.enchantment and rank >= 0
            assert r.rounds == (max(1, (duration+1)*ratio//100) if affected else duration)
            initial = rng.randint(0, 50000)
            row = sum(initial > boundary for boundary in (20000, 30000, 40000))
            if i == 0:
                map_scan(vm, "wog_dragonmaster", 0, 25)
            bank = records["MapSite"](object=25, expanded=i % 2)
            result = records["MapSiteResult"]()
            result.loot[6] = initial
            vm.send_one("wog_dragonmaster", "MapSite", bank, result)
            changed = bank.expanded or row in (0,3)
            assert result.loot[6] == (gold[row] if changed else initial)
            assert result.action == (8 if changed else 0)
            if changed:
                assert sum(group.count for group in result.guards) == [18, 12, 20, 10][row]
                assert [group.unit for group in result.guards[4:]] == [-1]*3
        for unit in range(145):
            fly = vm.send("Creature", records["Creature"](unit, 1))
            assert fly.freeAttack == fly.returnAfterAttack == (unit == 105)
            e = records["BattleStrike"](stage=2)
            e.impact.source.stack.unit, e.impact.target.hp = unit, 1
            with vm.draws(*[unit%40]*(unit == 105)):
                hit = vm.send_one("wog_berserker_flies", "BattleStrike", e)
            assert bool(hit.cast.spell) == (unit == 105 and unit%40 < 20)


def sphinx_answers(vm):
    actions = schema.visitAction.names.split()
    replies = schema.visitReply.names.split()
    with vm.profile():
        # Empty profiles still install the four native Sphinxes.
        with vm.draws():
            assert not decision(vm, new_visit(9, riddles=129)).reply
            assert not decision(vm, new_visit(14, riddles=129)).reply
            assert not decision(vm, new_visit(10)).reply
        for site in range(10,14):
            for human, movement in ((1,1279), (1,1280), (1,2561), (0,0)):
                e = new_visit(site, human=human, movement=movement, riddles=129)
                with vm.draws(128) as draws:
                    ask = decision(vm, e)
                assert draws == [(0,128)] and ask.riddle == 128
                assert actions[ask.action] == "riddle"
                if human and movement < 1280:
                    assert replies[ask.reply] == "refuse" and ask.movement == movement
                    continue
                assert ask.movement == max(0, movement-1280)
                e.phase, e.movement, e.choice = ask.phase, ask.movement, 1
                with vm.draws(12,500,7) as draws:
                    give = decision(vm, e)
                assert draws == [(1,12), (100,500), (1,7)]
                assert actions[give.action] == "fate"
                assert (give.fate.kind, give.fate.value, give.fate.days) == (65,500,7)
        e = new_visit(10, phase=1, choice=0, riddles=129)
        for roll, kind, value in ((1,1,0), (2,2,-1), (8,22,0), (48,62,0)):
            with vm.draws(roll,1) as draws:
                penalty = decision(vm, e).fate
            assert draws == [(1,48), (1,7)]
            assert (penalty.kind, penalty.value, penalty.days) == (kind,value,1)


def landmarks(vm, ref, rng, cases):
    sphinx_answers(vm)
    assert "RES_GOLD)/100" in ref.script("wog_alms_house")
    with vm.profile("wogify", "wog_alms_house", "wog_mirror", "wog_magic_mushrooms", "wog_arcane_tower"):
        for name in ("Rion", "Crag Hack"):
            repeat = new_visit(24, heroName=name.encode())
            repeat.personal[0] = 1
            r = decision(vm, repeat)
            assert r.prompt == ref.say("118002", Z120=name)
            assert not r.action and not any(r.payment.change) and not r.experience
        for human in (0,1):
            visit = new_visit(14, human=human, week=3)
            denied = decision(vm, visit)
            assert denied.skill == -1 and not denied.personal[0] and bool(denied.prompt) == human
            visit.mastery[15] = 2
            allowed = decision(vm, visit)
            assert allowed.temporary and allowed.rank == 3 and allowed.personal[0] == 3
            visit.personal[0] = 3
            assert decision(vm, visit).skill == -1
        active = {9, 14, 18, 23, 24, 29, 66}
        for site in range(1, 100):
            registered = vm.send("Landmark", records["Landmark"](site))
            assert bool(registered.name) == (site in active)
        for i in range(cases):
            # Script 60 gives what the hero has none of, one message for each gift.
            visit = new_visit(24, week=2, movement=rng.randrange(2), experience=rng.randrange(400))
            visit.personal[0] = rng.randrange(2)
            visit.wallet.resources[:7] = [rng.randrange(2) for _ in range(7)]
            visit.power[:] = [rng.randint(int(j > 1), 4) for j in range(4)]
            helped = visit.movement and not visit.personal[0]
            wanted = [(j, 100 if j == 6 else 1) for j, n in enumerate(visit.wallet.resources[:7]) if not n]
            wanted += [(31 + j, 1) for j, n in enumerate(visit.power) if n == int(j >= 2)]
            wanted += [(17, 1000)] * (visit.experience < 200)
            shown, funds, power, experience, r = [], [0]*7, [0]*4, 0, decision(vm, visit)
            while r.action:
                assert r.action == 4
                shown += [(r.pictures[0].kind, r.pictures[0].id)] * (r.pictures[0].kind >= 0)
                funds = [a + b for a, b in zip(funds, r.payment.change)]
                power = [a + b for a, b in zip(power, r.power)]
                experience += r.experience
                visit.phase, visit.memo[:] = r.phase, r.memo[:]
                r = decision(vm, visit)
            assert shown == (wanted if helped else [])
            assert funds == [100 if j == 6 and not n else int(not n) for j, n in enumerate(visit.wallet.resources[:7])] or not helped
            assert power == [int(n == int(j >= 2)) for j, n in enumerate(visit.power)] or not helped
            assert experience == (1000 if helped and visit.experience < 200 else 0)
            assert r.movement == (0 if helped and wanted else visit.movement)
            visit.site = 66
            visit.human = rng.randrange(2)
            mirror = decision(vm, visit)
            assert mirror.action == (3 if visit.human else 0)
            assert schema.visitReply.names.split()[mirror.reply] == ("claim" if visit.human else "refuse")
            assert not any(mirror.payment.change) and mirror.mana == visit.mana and mirror.movement == visit.movement
            school = {14:15, 18:16, 23:17, 29:14}
            visit.site = rng.choice(list(school))
            visit.freeSlots = 1
            visit.mastery[school[visit.site]] = rng.randrange(4)
            r = decision(vm, visit)
            assert r.temporary == (visit.mastery[school[visit.site]] < 3)
            if r.temporary:
                assert r.rank == 3 and r.skill == school[visit.site]
            # Script 74 trades one point at a time, at most 30 for one pair.
            visit = new_visit(9, week=2, phase=2, choice=rng.randrange(4))
            visit.base[:] = [rng.randint(0, 45) for _ in range(4)]
            gain, answer = visit.choice, rng.randrange(3)
            loss = answer + (answer >= gain)
            most = visit.base[loss] - int(loss >= 2)
            r = decision(vm, visit)
            assert boxed(r, "chooseOrCancel", ref.say("wog.104.pay")) == [(31+i, 0) for i in range(4) if i != gain]
            wish, trades = rng.randint(1, 40), 0
            visit.phase, visit.memo[:] = r.phase, r.memo[:]
            choose_visit(visit, r, answer)
            assert visit.selection.id == loss+1
            r = decision(vm, visit)
            if most < 1:
                assert not r.action and r.prompt and not any(r.power)
                continue
            while r.phase == 4:
                trades += 1
                assert r.power[gain] == 1 and r.power[loss] == -1 and not sum(r.power)
                visit.phase, visit.memo[:] = 4, r.memo[:]
                r = decision(vm, visit)
                assert [(p.kind, p.id) for p in r.pictures[:2]] == [(31+gain, 1), (31+loss, 0)]
                visit.phase, visit.choice, visit.memo[:] = r.phase, int(trades < wish), r.memo[:]
                r = decision(vm, visit)
            assert trades == min(most, wish, 30) and r.state[0] == 2 and r.closed and r.phase == 7


def new_visit(site, **kw):
    event = records["Visit"](**{**dict(site=site, human=1, day=1, week=1, choice=-1), **kw})
    for row in event.troops:
        row.unit = -1
    for row in event.items:
        row.id = row.scroll = -1
    event.wornSpells[:] = [-1]*19
    return event


def clear_box(box):
    """An empty window, as beginBox of era_window.cpp makes it."""
    box.start = -1
    for picture in box.pictures:
        picture.kind = -1


def shown(box, kind, text):
    """Check one window of ERM's IF; the rows or pictures that the player chooses from."""
    assert schema.boxKind.names.split()[box.kind] == kind and box.text == text, (box.kind, box.text)
    return [box.rows[i].value for i in range(box.count)] or [
        (p.kind, p.number) for p in box.pictures if p.kind >= 0]


def boxed(r, kind, text):
    """The same for a visit that opens the window."""
    assert schema.visitAction.names.split()[r.action] == "box", r.action
    return shown(r.box, kind, text)


class Pane:
    """A window of the original mods: "items" holds what the script put into it."""
    def __init__(self, vm, window, **fields):
        self.vm, self.items, self.fields = vm, {}, fields
        self.window = schema.windowKind.names.split().index(window)
        self.values = [0]*96

    def do(self, action, item=-1, **fields):
        e = records["Window"](self.window, schema.windowAction.names.split().index(action), item,
                              **{**dict(mark=self.mark if action == "answer" else 0), **self.fields, **fields})
        e.values[:] = self.values
        r = records["WindowResult"](subject=e.subject)
        r.values[:] = self.values
        clear_box(r.box)
        r = self.vm.send("Window", e, r)
        self.values, self.mark = list(r.values), r.mark
        for change in r.changes[:r.count]:
            op = schema.windowOp.names.split()[change.op]
            if op in ("set", "clear"):
                state = self.items.get((change.item, "state"), 6)
                self.items[change.item, "state"] = state | change.value if op == "set" else state & ~change.value
            else:
                self.items[change.item, op] = change.text if op in ("text", "sprite", "picture", "hint") else change.value
        self.close = schema.windowClose.names.split()[r.close]
        self.box, self.kind = r.box, schema.boxKind.names.split()[r.box.kind]
        self.sound, self.next = r.sound, schema.windowKind.names.split()[r.next]
        self.subject = r.subject
        return self

    def __getitem__(self, key):
        return self.items[key]


difficulty.Pane = Pane


def standalone_windows(vm, ref):
    """The first active Difficulty component owns its menus, even by itself."""
    for module, position in (("difficulty_ai", 0), ("difficulty_guards", 1), ("difficulty_neutrals", 2)):
        with vm.profile(module + " 0"):
            click = screen_event(device=2, down=1, role="systemOptions")
            assert requested(issue(vm, module, click)) == "difficulty"
            click.role = schema.screenRole.names.split().index("nextHero")
            assert requested(issue(vm, module, click)) == "none"
            locked = records["DifficultyMenu"](locked=1)
            assert vm.send("DifficultyMenu", locked).text == ref.say("Diff_Mod.Try_Tomorrow")
            current = vm.send("DifficultyStore")
            assert list(current.launcher) == [0 if i == position else -1 for i in range(3)]
            box = Pane(vm, "difficulty").do("open")
            assert box[31, "text"] == ref.say("Diff_Mod.Hide_At_Map_Start")
            if module == "difficulty_guards":
                # Without difficulty_ai the saved AI level does not boost a guard.
                e = records["OfficerStats"](ai=1)
                e.options.ai, e.options.day = 1, 1
                e.stats.attack, e.stats.defense, e.stats.hp = 5, 6, 100
                r = vm.send("OfficerStats", e)
                assert not r.clear and (r.stats.attack, r.stats.defense, r.stats.hp) == (5, 6, 100)

    # -1000 AMER_HumanAI.erm 14-19. Window 45 reloads from disk on open.
    # Box 55 can still be clicked until the main options are confirmed.
    for human_ai, scripts in ((0, ()), (1, ("human_ai 0", "ai_artifacts"))):
        with vm.profile("difficulty_ai 136", *scripts):
            main, computer = Pane(vm, "difficulty"), Pane(vm, "computer")
            main.values[0], main.values[17] = 136, human_ai
            main.do("open")
            assert main.do("release", 2).next == "computer"
            computer.values = main.values[:]
            assert computer.do("open")[55, "frame"] == 1 - human_ai
            assert computer.do("press", 55)[55, "frame"] == human_ai
            assert computer.do("release", 30721).close == "cancel"
            assert computer.values[0] == (8 if human_ai else 136)
            computer.do("open")
            if human_ai:
                computer.do("press", 55)
            assert computer.do("release", 30722).close == "accept"
            assert computer.values[0] == 136
            main.values = computer.values[:]
            assert main.do("release", 30722).close == "accept"
            assert main.values[0] == main.values[15] == (8 if human_ai else 136)

    # Rate changes in both directions. The original shows one decimal place by truncation.
    with vm.profile("es_leprechaun_bank"):
        for (left, right, before, after, color) in ((3, 7, b"33,3%", b"14,2%", 15), (7, 3, b"14,2%", b"33,3%", 27)):
            box = Pane(vm, "bankRate")
            box.values[:3] = 2, left, right
            box.do("open")
            assert box[20, "sprite"] == b"opt724c2.def"
            assert box[12, "text"] == b"from" and box[12, "width"] >= 40
            assert box[12, "x"] >= 15 and box[16, "x"] + box[16, "width"] < 257
            for item in range(12, 16):
                assert box[item, "x"] + box[item, "width"] <= box[item + 1, "x"]
            assert (box[13, "text"], box[15, "text"]) == (before, after)
            assert box[13, "color"] == box[15, "color"] == color
            assert box.do("release", 19).close != "accept"
            assert box.do("release", 20).close == "accept"
            assert box.do("release", 21).close == "accept"

    with vm.profile("wog_commanders", "wog_war_machines_2"):
        for faction, machine in ((1, b"First Aid Tent"), (6, b"Ballista")):
            e = records["CommanderStats"]()
            e.npc.faction = faction
            assert vm.send("CommanderStats", e).classText == b"Provides an additional " + machine

    with vm.profile("wog_commanders", "advanced_classes"):
        e = records["BonusTable"](part=2, commanded=1)
        for town, kind in enumerate(("Paladin", "Hierophant", "TempleGuardian", "Succubus", "SoulEater",
                                     "Brute", "OgreLeader", "Shaman", "AstralSpirit")):
            e.side.officer.faction = town
            page = vm.send("BonusTable", e)
            for i, key in enumerate(("Name", "Passive", "Spell"), 1):
                source = ref.say(f"AC_Misc.Bonus_{key}_{kind}").decode("cp1252")
                assert page.text[i].value == advanced.drawn(source), (town, i, page.text[i].value)

        # 15088 to 15095. Selecting a spell, or closing the picker unchanged,
        # updates field 10. Neither inspection advances game randomness.
        for path, before, spell in ((14, "Ice Bolt", "Lightning Bolt"), (24, "Shield", "Shield")):
            e = records["BonusTable"](commanded=1, area=72, spell=before.encode("ascii"))
            e.side.leader.level = 20
            e.side.officer.path = path
            with vm.draws() as rolls:
                opened = vm.send("BonusTable", e)
            assert not rolls and e.spell in opened.text[10].value
            e.part, e.spell = 3, spell.encode("ascii")
            expected = ref.say("AC_Misc.Com_Battle_Text_24", spell=spell, newLine="\n")
            with vm.draws() as rolls:
                page = vm.send("BonusTable", e)
            assert not rolls
            assert {i: row.value for i, row in enumerate(page.text) if row.value} == {
                10: advanced.drawn(expected.decode("cp1252"))}


def screen_controls(vm, ref):
    """Use the returned button name for the click, just as a real window does."""
    controls = {
        "hero": {
            b"sss_up": (-1, 302, 277, 12, 44, 1),
            b"sss_down": (1, 302, 325, 12, 44, 2),
            b"Commander": ("commander", 316, 17, 90, 40, 0),
            b"Stars": ("achievements", 385, 430, 52, 36, 0),
        },
        "options": {
            b"gem.settings.dlg": ("enhancements", 0, 0, 0, 0, 0),
            b"MessageDisabling": ("messages", 0, 0, 0, 0, 0),
        },
    }
    modules = ("gem_settings", "wog_message_settings", "wog_commanders",
               "secondary_skills_scrolling", "es_achievements")
    for order in (modules, modules[::-1]):
        with vm.profile(*order):
            for page, want in controls.items():
                screen = schema.screen.names.split().index(page)
                e = records["ScreenControls"](screen=screen, enhancements=-1, room=16)
                r = vm.send("ScreenControls", e)
                assert r.count == len(want)
                assert {item.name for item in r.items[:r.count]} == want.keys()
                assert {x.name for x in r.items[:r.count] if x.replaces} == ({b"Stars"} if page == "hero" else set())
                for item in r.items[:r.count]:
                    action, *bounds = want[item.name]
                    assert [item.x, item.y, item.width, item.height, item.key] == bounds
                    assert (item.hint and item.sprite) if page == "hero" else (item.help and item.caption)
                    if item.name in (b"sss_up", b"sss_down"):
                        for right, down, shift, ctrl, alt in itertools.product((0, 1), repeat=5):
                            press = records["HeroCommand"](view=0, control=2, button=item.name,
                                                           right=right, down=down, shift=shift,
                                                           ctrl=ctrl, alt=alt, held=-1, skill=-1)
                            expected = 0 if right or down or shift or ctrl or alt else action
                            assert vm.send_one("secondary_skills_scrolling", "HeroCommand", press).page == expected
                        continue
                    owner = {"commander": "wog_commanders", "achievements": "es_achievements",
                             "enhancements": "gem_settings", "messages": "wog_message_settings"}[action]
                    for device, down in itertools.product((1, 2), (0, 1)):
                        press = screen_event(screen=screen, device=device, down=down, button=item.name)
                        triggered = (device, down) == (1, 0) or (action == "commander" and (device, down) == (2, 1))
                        assert requested(issue(vm, owner, press)) == (action if triggered else "none")
                    if item.name == b"Stars":
                        for shift, ctrl, alt in itertools.product((0, 1), repeat=3):
                            press = screen_event(screen=screen, device=1, button=item.name,
                                                 shift=shift, ctrl=ctrl, alt=alt)
                            expected = "none" if shift or ctrl or alt else action
                            assert requested(issue(vm, owner, press)) == expected


def landmark_text(vm, record, purpose=1):
    query = records["AdventureQuery"](purpose=purpose, landmark=record)
    for name, _ in vm.order("AdventureQuery"):
        answer = vm.send_one(name, "AdventureQuery", query)
        if answer.handled:
            return answer.hint
    return b""


def landmark_labels(vm, ref):
    """Revisit days use map state. A private entry tracks the particular hero."""
    shared = {
        9: ("arcane_tower", 104), 15: ("death_chamber", 70), 20: ("transformation_altar", 14),
        21: ("summoning_stones", 32), 65: ("emerald_tower", 44),
    }
    personal = {
        2: ("potion_fountains", 117000), 48: ("potion_fountains", 117004),
        3: ("mysterious_dwelling", 115000), 22: ("forgotten_shrine", 160000),
        18: ("magic_mushrooms", 110000), 29: ("magic_mushrooms", 110002),
        23: ("magic_mushrooms", 110004), 14: ("magic_mushrooms", 110006),
    }
    modules = {"wog_" + name for name, _ in [*shared.values(), *personal.values()]}
    with vm.profile("wog_artificer", *sorted(modules)):
        def hint(record):
            label = landmark_text(vm, record)
            assert label == landmark_text(vm, record, 2)
            return label
        for site, (module, option) in shared.items():
            name = ref.say(f"wog.{option}.objName")
            e = records["LandmarkView"](site=site, week=2, day=10)
            assert hint(e) == name
            e.seen = 1
            unused = name + b"\n\n" + ref.say("wog.notVisited")
            assert hint(e) == unused
            e.state[1 if site == 15 else 0] = 10 if site in (21, 65) else 2
            assert hint(e) == name + b"\n\n" + ref.say("wog.visited")
            e.week, e.day = 5, 29
            if site != 15:
                assert hint(e) == unused
        for site, (module, label) in personal.items():
            e = records["LandmarkView"](site=site, week=1, day=2)
            assert hint(e) == ref.say(str(label))
            e.personal[0] = 1
            assert hint(e) == ref.say(str(label + 1))
            e.week, e.day = 2, 8
            assert hint(e) == ref.say(str(label + int(module != "magic_mushrooms")))
        e = records["LandmarkView"](site=52, day=7)
        e.state[0], e.state[1] = 7, 1
        assert hint(e) == ref.say("126010", Z126000=ref.say("126000").decode("cp1252"))
        e.day = 8
        assert hint(e) == ref.say("126009", Z126000=ref.say("126000").decode("cp1252"))


def option_interactions(vm, ref):
    # The neutral-town rule makes Rogues use the Halfling price.
    for extra in ((), ("wog_neutral_town",)):
        with vm.profile("wog_masters_of_life", *extra):
            for creature, price in ((138, 40), (143, 125)):
                r = records["CreatureResult"]()
                r.cost[6] = price
                after = vm.send("Creature", records["Creature"](id=creature), r)
                assert after.cost[6] == (40 if extra else price)
    with vm.profile("wog_berserker_flies"):
        e = records["BattleStrike"](stage=2)
        e.impact.source.stack.unit, e.impact.target.hp = 105, 1
        for role, roll in itertools.product(range(4), (0, 19, 20, 99)):
            e.impact.role = role
            with vm.draws(roll) as asked:
                cast = vm.send_one("wog_berserker_flies", "BattleStrike", e).cast
                assert asked == [(0, 99)]
                assert (cast.spell, cast.rank, cast.power) == ((59, 0, 255) if roll < 20 else (0, 0, 0))
        for e.stage, e.impact.target.hp in ((2, 0), (0, 1), (1, 1), (3, 1)):
            with vm.draws():
                assert not vm.send_one("wog_berserker_flies", "BattleStrike", e).cast.spell
    # Each trap now uses its own upgrade, correcting the swap at ACM 25331–25332.
    with vm.profile("advanced_classes"):
        e = records["SpellBook"](casts=1)
        e.upgrade[11], e.upgrade[13] = 1, 2
        r = vm.send("SpellBook", e)
        assert (r.cost, r.effect[11], r.effect[13]) == (5, 50, 70)


def visit_stack(e, result, slot):
    """Project just one stack order onto the quoted army."""
    before, edit = e.troops[slot], result.stacks[slot]
    kind = schema.visitOperation.names.split()[edit.kind]
    if kind == "unchanged":
        return before.unit, before.count
    if kind == "adjust":
        return before.unit, before.count + edit.count
    if kind == "dismiss":
        return -1, 0
    if kind == "convert":
        return edit.unit, edit.count or before.count
    assert kind in ("recruit", "retrain")
    return edit.unit, edit.count


def decision(vm, e):
    result = records["VisitResult"](movement=e.movement, mana=e.mana, spell=-1, remove=-1,
                                    skill=-1, artifact=-1, target=-1, scroll=-1, enemy=-1, joiner=-1, doff=-1)
    result.tear.slot = result.improve.slot = -1
    result.journal, result.daily = e.journal, e.daily
    result.memo[:] = e.memo[:]
    for picture in result.pictures:
        picture.kind = -1
    clear_box(result.box)
    result.personal[:] = e.personal[:]
    result.state[:] = e.state[:]
    for module, _ in vm.order("Visit"):
        proposal = vm.send_one(module, "Visit", e, type(result).from_buffer_copy(result))
        if proposal.reply:
            return proposal
    return result


def choose_visit(e, r, row):
    e.choice = row
    if 0 <= row < len(r.keys) and r.keys[row].id:
        e.selection = r.keys[row]


def market(vm, ref, rng):
    """One visit to the Market of Time, step by step as script 69 runs it."""
    e = new_visit(51, movement=rng.randrange(490,510), heroName=b"Solmyr", human=rng.random() < 0.95)
    e.mastery[:] = [rng.randrange(4)*(rng.random() < e.day) for _ in range(28)]
    few = rng.choice((0,3,8,9,16,17,28))
    for i in rng.sample(range(28), 28-few):
        e.mastery[i] = 0
    e.wallet.resources[6] = rng.randrange(1995,2005)
    e.warfare = rng.choice((0,10,20,27))
    shown = [i for i in range(28) if e.mastery[i] and (i not in (10,20,27) or not e.warfare or i == e.warfare)]
    if not e.human:
        assert not decision(vm,e).prompt
        return
    def step(answer=-1):
        r = decision(vm, e)
        e.phase, e.choice = r.phase, answer
        return r
    r = step()
    assert (r.action, r.prompt) == (4, ref.say("wog.109.title", gold=2000))
    r = decision(vm, e)
    if e.movement < 500:
        assert (r.action, r.prompt) == (0, ref.say("wog.109.noMoves"))
        return
    if not shown:
        assert (r.action, r.prompt) == (0, ref.say("wog.109.noSkills", name="Solmyr"))
        return
    for page in range(3):
        listed = shown[8*page:8*page+8]
        if not listed:
            assert not r.action and not r.prompt and r.skill == -1
            return
        assert boxed(r, "chooseOrCancel", ref.say("wog.109.choice")) == [(20, 3*i+e.mastery[i]+2) for i in listed]
        assert [x.id for x in r.keys[:len(listed)]] == [skill+1 for skill in listed]
        e.phase, pick = r.phase, rng.randrange(-1, len(listed))
        choose_visit(e, r, pick)
        r = decision(vm, e)
        if pick < 0:
            continue
        skill = listed[pick]
        # Removing the selected skill cannot redirect the row to its neighbour.
        rank = e.mastery[skill]
        e.mastery[skill] = 0
        stale = decision(vm, e)
        assert not stale.action and stale.skill == -1 and not any(stale.payment.change)
        e.mastery[skill] = rank
        assert (r.action, r.prompt) == (10, ref.say("wog.109.forget", gold=2000))
        assert (r.pictures[0].kind, r.pictures[0].id) == (20, 3*skill+e.mastery[skill]+2)
        assert r.pictures[1].kind == -1
        e.phase, e.choice = r.phase, rng.randrange(2)
        r = decision(vm, e)
        bought = e.choice and e.wallet.resources[6] >= 2000
        assert r.prompt == (ref.say("wog.109.noMoney") if e.choice and not bought else b"")
        assert (r.action, r.skill, r.rank) == (0, skill if bought else -1, 0)
        assert (r.payment.change[6], r.movement) == (-2000*bool(bought), e.movement-500*bool(bought))
        return
    assert not r.action and not r.prompt and r.skill == -1


def wizardry(vm, prices):
    for book in (0, 1):
        for worn in (False, True):
            e = new_visit(62, phase=13, spellbook=book)
            e.mastery[7], e.wornSpells[9], e.learned[14] = 3, 14, 1
            r = decision(vm,e)
            assert not r.action and b"any new Spell Scrolls" in r.prompt
            assert r.artifact == r.tear.slot == r.spell == -1 and not r.payment.change[6] and not r.personal[0]
            e.wornSpells[10] = 15
            if not worn:
                e.items[31].id, e.items[31].scroll = 1, 15
            slot = 10 if worn else 31
            offer = decision(vm,e)
            assert offer.phase == 14 and offer.memo[0] == 15
            e.phase, e.memo[:], e.choice = offer.phase, offer.memo[:], 0
            refused = decision(vm,e)
            assert not refused.action and not refused.payment.change[6] and refused.tear.slot == -1
            e.wallet.resources[6], e.choice = prices[15]+250, 1
            if not worn:
                e.items[31].id = e.items[31].scroll = -1
                stale = decision(vm,e)
                assert stale.tear.slot == -1 and stale.spell == -1 and not any(stale.payment.change)
                e.items[31].id, e.items[31].scroll = 1, 15
            result = decision(vm,e)
            if book:
                assert result.tear.slot == slot and bool(result.tear.worn) == worn and result.spell == 15
                assert result.payment.change[6] == -prices[15]
                continue
            assert result.phase == 15 and result.pictures[1].id == 250
            e.phase, e.choice = 15, 0
            no = decision(vm,e)
            assert not no.action and not no.payment.change[6] and no.artifact == no.tear.slot == -1
            # Recheck the spell after the second question.
            e.choice, e.learned[15] = 1, 1
            known = decision(vm,e)
            assert not known.action and not known.payment.change[6] and known.artifact == known.tear.slot == -1
            e.learned[15], e.wallet.resources[6] = 0, 249
            poor = decision(vm,e)
            assert not poor.action and not poor.payment.change[6] and poor.artifact == -1 and not poor.personal[0]
            e.wallet.resources[6] = 250
            buy = decision(vm,e)
            assert buy.artifact == 0 and buy.phase == 16 and buy.payment.change[6] == -250 and buy.tear.slot == -1
            e.spellbook, e.phase, e.wallet.resources[6] = 1, 16, 0
            short = decision(vm,e)
            assert not short.payment.change[6] and short.tear.slot == short.spell == -1 and b"enough gold" in short.prompt
            e.wallet.resources[6] = prices[15]
            copy = decision(vm,e)
            assert copy.tear.slot == slot and bool(copy.tear.worn) == worn
            assert copy.payment.change[6] == -prices[15] and copy.spell == 15
    for pick in range(5):
        e = new_visit(62, human=0, freeSlots=1, daily=8+32*15)
        e.wallet.resources[6], e.mastery[7] = 3000, 3
        e.wornSpells[8], e.learned[14], e.wornSpells[9] = 14, 1, 16
        e.items[63].id, e.items[63].scroll = 1, 15
        with vm.draws(pick) as ranges:
            result = decision(vm,e)
        assert ranges == [(0,4)] and result.personal[0] == 1 and not result.prompt
        assert result.payment.change[6] == -(0,0,prices[15],3000,250+prices[15])[pick]
        if pick < 2:
            assert result.power[2+pick] == 1
        elif pick == 2:
            assert result.spell == 15 and result.tear.slot == -1
        elif pick == 3:
            assert result.skill == 8 and result.rank == 1
        else:
            assert result.tear.slot == 63 and not result.tear.worn
            assert result.spell == 15 and result.artifact == 0 and result.phase == 17
            e.phase, e.memo[:], e.personal[:] = result.phase, result.memo[:], result.personal[:]
            e.wallet.resources[6] += result.payment.change[6]
            e.spellbook, e.learned[15] = 1, 1
            e.items[63].id = e.items[63].scroll = -1
            with vm.draws():
                more = decision(vm,e)
            assert more.tear.slot == 9 and more.tear.worn
            assert more.spell == 16 and more.artifact == -1 and more.payment.change[6] == -prices[16]
        e.phase, e.personal[:] = 0, result.personal[:]
        with vm.draws():
            stop = decision(vm,e)
        assert not stop.action and not stop.prompt and not stop.payment.change[6] and not any(stop.power)
        assert stop.skill == stop.spell == stop.tear.slot == -1
        e.day = 2
        with vm.draws(1):
            tomorrow = decision(vm,e)
        assert tomorrow.power[3] == 1 and tomorrow.personal[0] == 2
    for pick, gold, learned, rank, slots, wisdom in (
            (2,prices[15]-1,0,0,1,3), (2,3000,1,0,1,3),
            (3,2999,0,0,1,3), (3,3000,0,0,0,3), (3,3000,0,3,1,3),
            (4,249+prices[15],0,0,1,3), (4,3000,1,0,1,3), (4,3000,0,0,1,2)):
        e = new_visit(62, human=0, freeSlots=slots, daily=8+32*15)
        e.wallet.resources[6], e.mastery[7], e.mastery[8], e.learned[15], e.wornSpells[8] = gold, wisdom, rank, learned, 15
        with vm.draws(pick):
            failed = decision(vm,e)
        assert not failed.personal[0] and not failed.payment.change[6] and not failed.prompt
        assert failed.skill == failed.spell == failed.tear.slot == failed.artifact == -1


def lesson_values(vm):
    for name, site, first in (("wog_battle_academy", 32, 0), ("wog_school_of_wizardry", 62, 2)):
        q = records["AdventureQuery"]()
        q.landmark.site, q.landmark.day = site, 4
        offer = q.offer
        offer.experienceIncrement, offer.experienceValue, offer.goldValue = 2000, 20000, 10000
        offer.lesson.kind = schema.lessonKind.names.split().index("secondary")

        def quote():
            result = vm.send_one(name, "AdventureQuery", q)
            assert result.handled
            return result.value

        with vm.draws() as drawn:
            assert quote() == 4000
            q.landmark.personal[0] = 4
            assert quote() == 0
            q.landmark.day = 5
            offer.primary[first] = offer.primary[first+1] = 99
            offer.visit.wallet.resources[6] = 2999
            assert quote() == 0
            offer.visit.wallet.resources[6] = 3000
            assert quote() == 1000
            offer.lesson.full = 1
            assert quote() == 0
            offer.lesson.mastery = 1
            assert quote() == 1000
            offer.lesson.mastery = 3
            assert quote() == 0
            offer.primary[first+1] = 98
            offer.experienceIncrement = 20000000
            assert quote() == 21474836
            q.purpose = schema.queryPurpose.names.split().index("hint")
            assert not vm.send_one(name, "AdventureQuery", q).handled
        assert not drawn


def commerce(vm, ref, rng, cases):
    prices = {int(i):int(p) for i, p in re.findall(r"VRv1&x1=(\d+):S(\d+);",
                                                   ref.script("wog_school_of_wizardry"))}
    assert sorted(prices) == list(range(70))
    deals = re.findall(r"FU640:P(\d+)/(-?\d+)/(\d+);", ref.script("wog_junk_merchant"))
    assert len(deals) == 32
    assert "VRy4&y3=y2/y8=0:S0" in ref.script("wog_mysterious_dwelling")
    with vm.profile("wog_mysterious_dwelling", "wog_junk_merchant", "wog_market_of_time",
                    "wog_battle_academy", "wog_school_of_wizardry", "wog_transformation_altar"):
        lesson_values(vm)
        assert "FU3611&v2=0" in ref.script("wog_battle_academy")
        for site in (32,62):
            e = new_visit(site, daily=1, phase=21, choice=1, day=2)
            e.wallet.resources[6] = 53000
            denied = decision(vm,e)
            assert denied.skill == -1 and not denied.action and not denied.payment.change[6] and not denied.personal[0]
            assert b"slots" in denied.prompt
            for known in (0,1,2):
                e.mastery[1], e.freeSlots, e.phase = known, int(known == 0), 3
                for question in (20, 21):
                    offer = decision(vm,e)
                    assert offer.phase == question and not any(offer.payment.change)
                    e.phase, e.memo[:] = offer.phase, offer.memo[:]
                e.mastery[1] = known+1
                stale = decision(vm,e)
                assert stale.skill == -1 and not any(stale.payment.change) and not stale.personal[0]
                e.mastery[1] = known
                e.wallet.resources[6] = 2999
                poor = decision(vm,e)
                assert poor.skill == -1 and not poor.payment.change[6] and not poor.personal[0]
                e.wallet.resources[6] = 3000
                paid = decision(vm,e)
                assert (paid.skill, paid.rank, paid.payment.change[6], paid.personal[0]) == (1,known+1,-3000,2)
        weak = new_visit(32, daily=1, phase=5, choice=0)
        weak.base[0] = -1
        free = decision(vm,weak)
        assert not any(free.payment.change) and free.power[0] == 1
        weapon = new_visit(32, daily=32768+7*32+1, day=2, phase=2, choice=1)
        weapon.wallet.resources[6], weapon.prices[7], weapon.prices[8] = 8000, 1000, 1000
        offer = decision(vm,weapon)
        assert offer.phase == 6 and offer.pictures[1].id == 3000
        weapon.phase, weapon.memo[:] = offer.phase, offer.memo[:]
        weapon.daily += 32
        assert decision(vm,weapon).artifact == -1
        weapon.daily -= 32
        weapon.prices[7] = 1100
        stale = decision(vm,weapon)
        assert stale.artifact == -1 and not any(stale.payment.change) and not stale.personal[0]
        weapon.prices[7] = 1000
        bought = decision(vm,weapon)
        assert bought.artifact == 7 and bought.payment.change[6] == -3000 and bought.personal[0] == 2
        for pick in range(4):
            e = new_visit(32, daily=32768+7*32+1, day=2, human=0, freeSlots=1)
            e.wallet.resources[6], e.prices[7] = 3000,1000
            with vm.draws(pick) as ranges:
                bought = decision(vm,e)
            assert ranges == [(0,3)] and bought.personal[0] == 2
            assert bought.payment.change[6] == (-3000 if pick in (0,3) else 0)
            assert list(bought.power[:2]) == [int(pick == 1), int(pick == 2)]
            assert bought.skill == (1 if pick == 0 else -1) and bought.rank == int(pick == 0)
            assert bought.artifact == (7 if pick == 3 else -1)
            e.personal[0] = e.day
            with vm.draws() as ranges:
                second = decision(vm,e)
            assert not ranges and not any(second.power) and not any(second.payment.change) and second.skill == -1
        e.day += 1
        for free, known, gold in ((1,3,3000), (0,0,3000), (1,0,2999)):
            e.daily, e.freeSlots, e.mastery[1], e.wallet.resources[6] = 1,free,known,gold
            with vm.draws(1) as ranges:
                primary = decision(vm,e)
            assert ranges == [(0,1)] and primary.power[1] == 1 and primary.personal[0] == e.day
        e.base[0] = e.base[1] = 99
        with vm.draws() as ranges:
            declined = decision(vm,e)
        assert not ranges and not any(declined.power) and declined.personal[0] != e.day
        e = new_visit(62, daily=8, day=2, human=0)
        e.base[2] = 99
        with vm.draws(0):
            capped = decision(vm, e)
        assert not capped.personal[0] and not any(capped.power) and not any(capped.payment.change)
        wizardry(vm, prices)
        # WoG 64:147–149 clamps a signed HE:I result before asking
        # how much the player wants to pay. Leaving keeps the repair.
        for mana in (-32768, -1):
            e = new_visit(20, mana=mana)
            e.troops[0].unit, e.troops[0].count = 14, 8
            told = decision(vm, e)
            assert told.mana == 0 and told.phase == 1
            e.mana, e.phase, e.choice = told.mana, 2, 8
            leave = decision(vm, e)
            assert leave.mana == 0 and not leave.closed and not leave.action
        # Free transformations have no preferred faction, including Castle.
        e = new_visit(20, phase=5)
        for i in (0, 1):
            e.troops[i].unit, e.troops[i].count = 0, 8
        e.basic[7], e.basic[42] = 14, 84
        with vm.draws(1, 6) as ranges:
            result = decision(vm, e)
        assert ranges == [(-1, 8)] * 2 and [visit_stack(e, result, i)[0] for i in range(2)] == [14, 84]
        # An early conversion to Centaur cannot change which slots are rolled later.
        e.phase, e.choice, e.mana, e.memo[0], e.faction[14] = 4, 6, 40, 30, 1
        e.troops[2].unit, e.troops[2].count = 14, 4
        with vm.draws(31, 1, 100, 1, 30) as ranges:
            result = decision(vm, e)
        assert ranges == [(1, 100), (-1, 7)] * 2 + [(1, 100)]
        assert [visit_stack(e, result, i) for i in range(3)] == [(14, 8), (14, 8), (84, 4)]
        assert result.mana == 10
        # Script 63, FU144 and FU145. The last slot is usable, a full
        # army merges in slot six, and the original gold cap still applies.
        assert "C0/5/v142/?y5;" in ref.script("wog_mysterious_dwelling")
        for empty, unit in itertools.product((4, 6, -1), (0, 12)):
            hp, price, gold = (10, 60, 25000) if unit == 0 else (200, 3000, 123)
            e = new_visit(3, human=0)
            e.wallet.resources[6], e.costs[unit], e.health[unit] = gold, price, hp
            for i, troop in enumerate((13, 11, 9, 7, 5, unit, 3)):
                if i != empty:
                    e.troops[i].unit, e.troops[i].count = troop, 17
            r = decision(vm, e)
            offered = 300 // hp
            assert r.payment.change[6] == -min(gold, price * offered) and r.personal[0] == 1
            for i, troop in enumerate(e.troops):
                expected = (unit, offered) if i == empty else (troop.unit, troop.count)
                if empty == -1 and i == 5:
                    expected = unit, 17 + offered
                assert visit_stack(e, r, i) == expected
            e.personal[0] = 1
            assert decision(vm, e).payment.change[6] == 0
            if empty == -1:
                e.personal[0] = 0
                e.troops[5].count = 2147483647 - offered
                assert visit_stack(e, decision(vm, e), 5)[1] == 2147483647
                e.troops[5].count += 1
                blocked = decision(vm, e)
                assert visit_stack(e, blocked, 5)[1] == e.troops[5].count and not blocked.payment.change[6] and not blocked.personal[0]
        for unit in (159, 160, 163, 164, 173):
            e = new_visit(3, human=0)
            e.wallet.resources[6], e.costs[unit], e.health[unit] = 1000, 10, 100
            e.troops[0].unit, e.troops[0].count = 0, 10
            with vm.draws(unit) as ranges:
                r = decision(vm, e)
            offered = 1 if 160 <= unit <= 163 else 3
            assert ranges == [(159, 173)] and visit_stack(e, r, 1) == (unit, offered)
            assert r.payment.change[6] == -10 * offered and r.personal[0] == 1
        e.health[173] = 0
        with vm.draws(173):
            blocked = decision(vm, e)
            assert not blocked.payment.change[6] and not blocked.personal[0] and visit_stack(e, blocked, 1)[0] == -1
        for mana in (0, 1, 3, 7, 25, 99, 100, 101):
            e = new_visit(20, mana=mana)
            e.troops[0].unit, e.troops[0].count = 0, 10
            told = decision(vm, e)
            assert (told.action, told.phase) == (4, 1) and told.seen
            e.phase = 1
            offer = decision(vm, e)
            budget = min(mana, 100)
            costs = [budget * percent // 100 for percent in (100, 75, 66, 50, 33, 25, 10, 0)]
            # Lines 151 to 163: nine rows, and the last one, "no transformation", is marked.
            rows = boxed(offer, "radio", ref.say("114013"))
            assert rows == ([ref.say(str(114034+i)) for i in range(7)] if budget == 100 else
                            [ref.say(str(114014+i), **{f"Y-{20+i}": costs[i]}) for i in range(7)]
                            ) + [ref.say("114021"), ref.say("114022")]
            assert offer.phase == 2 and offer.box.start == 8
            e.faction[0], e.basic[42], e.basic[49] = 0, 84, 98
            for index, price in enumerate(costs):
                e.phase = 2
                choose_visit(e, offer, index)
                offered = decision(vm, e)
                assert offered.mana == mana and offered.memo[0] == price
                assert offered.phase == (3 if price else 5)
                if not price:
                    continue
                e.phase, e.choice, e.memo[0] = 4, 10, price
                left = decision(vm, e)
                assert left.mana == mana and not left.state[0] and not left.action
                e.choice = 6
                for roll in (1, price):
                    with vm.draws(roll) as ranges:
                        done = decision(vm, e)
                    assert ranges == [(1, 100)] and visit_stack(e, done, 0)[0] == 84 and visit_stack(e, done, 0)[1] == 10
                    assert done.mana == mana - price and done.state[0] == e.week
                if price < 100:
                    for roll in (price + 1, 100):
                        with vm.draws(roll, 6) as ranges:
                            done = decision(vm, e)
                        assert ranges == [(1, 100), (-1, 7)] and visit_stack(e, done, 0)[0] == 98
                        assert done.mana == mana - price and done.state[0] == e.week
            e.phase, e.state[0] = 0, e.week
            assert not decision(vm, e).action
        for spell, price in prices.items():
            # A scroll costs the plain price, the spell of the day five times as much.
            e = new_visit(62, spellbook=1, phase=6, choice=1)
            e.wallet.resources[6] = price
            e.mastery[7] = 3
            e.items[0].id, e.items[0].scroll = 1, spell
            e.phase = decision(vm, e).phase
            offer = decision(vm, e)
            assert (offer.action, offer.pictures[1].id) == (10, price) and str(price).encode() in offer.prompt, (spell,price,offer.action,offer.phase,offer.prompt,offer.pictures[1].id)
            e.phase, e.choice, e.memo[:] = offer.phase, 1, offer.memo[:]
            result = decision(vm, e)
            assert (result.tear.slot, result.spell, result.payment.change[6]) == (0, spell, -price)
            e.wallet.resources[6] -= 1
            short = decision(vm,e)
            assert short.tear.slot == short.spell == -1 and not short.personal[0] and b"enough gold" in short.prompt
            e = new_visit(62, spellbook=1, phase=7, choice=1, daily=7+32*spell)
            e.wallet.resources[6] = 5*price
            for question in (8, 11):
                offer = decision(vm,e)
                assert offer.phase == question and not any(offer.payment.change)
                e.phase, e.memo[:] = offer.phase, offer.memo[:]
            e.learned[spell] = 1
            stale = decision(vm,e)
            assert stale.spell == -1 and not any(stale.payment.change) and not stale.personal[0]
            e.learned[spell] = 0
            result = decision(vm,e)
            assert (result.spell, result.payment.change[6]) == (spell, -5*price)
        for id, kind, value in deals:
            id, kind, value = int(id), int(kind), int(value)
            e = new_visit(8, spellbook=1)
            e.allowed[:] = [1]*70
            e.items[5].id = id
            e.phase = 1
            offer = decision(vm,e)
            assert offer.action == 10 and offer.pictures[0].id == id
            e.phase, e.choice, e.memo[:] = offer.phase, 0, offer.memo[:]
            with vm.draws(3):
                assert decision(vm,e).remove == -1
            e.choice = 1
            result = decision(vm,e)
            assert result.remove == 5 and result.action == 4
            if 0 <= kind < 7:
                assert result.payment.change[kind] == value
            elif kind == 8:
                assert result.artifact == value and result.stow  # lines 66 and 182: HE:A#
            elif kind == 9:
                assert result.spell == value
            elif kind == 21:
                assert result.hire[0] == value and result.hired[0] in (2, 15, 50)
            elif kind == 33:
                assert result.power[2] == value
            elif kind == 17:
                assert result.experience == value
            else:
                assert result.mana == 60 or result.reveal == 30
        for i in range(cases):
            e = new_visit(32 if i%2 else 62, daily=1, phase=5, choice=rng.randrange(2))
            stat = e.choice + 2*(e.site == 62)
            e.base[stat] = e.power[stat] = rng.randrange(stat > 1,99)
            price = 500*(e.base[stat]-(stat > 1))
            e.wallet.resources[6] = max(0, price+rng.randint(-1,1))
            r = decision(vm,e)
            if price:
                assert (r.action, r.pictures[0].kind, r.pictures[1].id) == (10, 31+stat, price)
                e.phase, e.choice, e.memo[:] = r.phase, 1, r.memo[:]
                e.base[stat] -= 1
                changed = decision(vm,e)
                assert not any(changed.payment.change) and not any(changed.power) and not changed.personal[0]
                e.base[stat] += 1
                r = decision(vm,e)
            buy = e.wallet.resources[6] >= price
            assert r.payment.change[6] == -price*buy and r.power[stat] == buy and r.personal[0] == buy
            e.phase, e.personal[0] = 0, e.day
            assert not decision(vm,e).action
            market(vm, ref, rng)
            e = new_visit(3, level=rng.randrange(1,51))
            e.day = rng.randrange(1,100)
            e.roster[:] = range(14)
            e.costs[:14] = [rng.randrange(1,3000) for _ in range(14)]
            cap = e.level//3
            variant = cap%3
            if cap < e.day//7//2:
                cap, variant = e.day//7//2, (e.day//7)%2
            cap = min(cap, 6)
            total = cost = 0
            draws = []
            for j in range(7):
                tier, upgraded = rng.randrange(cap+1), rng.randrange(2)
                draws += [tier, upgraded]
                if tier == cap and not variant: upgraded = 0
                count = (tier-7)*-2-upgraded+3
                total += count
                cost += count*e.costs[tier+7*upgraded]
            with vm.draws(*draws) as ranges:
                r = decision(vm,e)
            assert ranges == [(0,cap),(0,1)]*7 and (r.action, r.pictures[0].id) == (10, cost)
            e.phase, e.choice, e.memo[:], e.wallet.resources[6] = r.phase, 1, r.memo[:], cost
            r = decision(vm,e)
            assert r.personal[0] and sum(r.hired) == total and r.payment.change[6] == -cost
            e.wallet.resources[6] = cost-1
            r = decision(vm,e)
            assert not r.personal[0] and not sum(r.hired) and not sum(r.payment.change)


def preparation(vm, ref):
    source = ref.script("wog_forgotten_shrine")
    blessings = [int(x) for x in re.findall(r"VRw18&y1=\d+:S(\d+);",source)]
    assert len(blessings) == 20
    assert "FU(WOG_17_PlayerLosesSP)&902/904/v1>50" in ref.script("wog_potion_fountains")
    assert "!!IF&y-1=107/y-3=0/v1109=1/w18>0:M1/z160002;" in source
    with vm.profile("wog_forgotten_shrine", "wog_potion_fountains"):
        assert vm.order("BattlePrepare") == [("engine_combat", 500), ("wog_forgotten_shrine", 448),
                                             ("wog_potion_fountains", 446)]
        # The reminder on the specialty label uses one message for every blessing.
        reminder = ref.say("160002")
        for spell in blessings:
            assert vm.send("PrayerRecall", records["PrayerRecall"](spell)).message == reminder
        for site, charges in itertools.product((2, 30, 48), range(4)):
            e = new_visit(site)
            e.personal[0] = charges
            r = decision(vm, e)
            assert r.personal[0] == 3 and r.prompt
        for i, spell in enumerate(blessings):
            e = new_visit(22, movement=201, phase=2, choice=1)
            with vm.draws(i) as ranges:
                r = decision(vm,e)
            assert ranges == [(0,19)] and not r.movement and r.personal[0] == spell
            e.movement = 200
            with vm.draws():
                assert not decision(vm,e).personal[0]
        # A human reads about the shrine, answers one question, then hears why.
        for already, movement, answer in itertools.product((0,41), (200,201), range(2)):
            e = new_visit(22, movement=movement)
            e.personal[0] = already
            r = decision(vm,e)
            boxed(r, "line", ref.say("160003"))
            assert r.phase == 1 and r.box.images[0].value == b"f_shrine.jpg" and r.box.hints[0].value == ref.say("160004")
            e.phase = 1
            r = decision(vm,e)
            assert (r.action,r.phase) == (10,2) and r.prompt.endswith(b"enter the shrine and pray?")
            e.phase, e.choice = 2, answer
            granted = answer and not already and movement > 200
            with vm.draws(*[7]*granted):
                r = decision(vm,e)
            assert not r.action and r.personal[0] == (34 if granted else already)
            assert r.movement == (0 if granted else movement)
            say = (b"You decide to leave" if not answer else b"You already have the blessing" if already
                   else b"You enter the shrine" if granted else b"The prayer requires")
            assert r.prompt.startswith(say)
        # The original's own lists: group of each creature, spells each group refuses.
        body = source[source.index("!?FU(WOG18_Func2);"):source.index("!?FU(WOG18_Func3);")]
        groups = dict.fromkeys(range(56,70),1) | {141:1,154:1,27:4}
        for units, group in re.findall(r"VRvy3\|(y1=[^:]*):S(\d)", body):
            groups |= {int(x): int(group) for x in re.findall(r"y1=(\d+)", units)}
        refuse = {1:{41,44,49,56},2:{44,49,56},3:set(blessings)-{29,48,55,56,58,36},4:set(blessings)-{36},
                  5:set(blessings),6:{29,31,43,55,56},7:{29,31,43,44,49,55,56}}
        def permitted(spell,unit=0,stack=0,side=0,**flags):
            e = records["Prayer"](side=side,stack=stack,spell=spell,unit=unit,**flags)
            r = vm.send("Prayer",e)
            assert (r.duration,r.mastery) in ((0,0),(50,3))
            return r.duration==50
        cloak, ground = {29,48,55,56,58,36}, {27,41,43,46,53}
        for creature in range(-1,197):
            troop = creature >= 0 and not 145 <= creature <= 149
            for spell in blessings:
                allowed = troop and spell not in refuse.get(groups.get(creature,0),())
                assert permitted(spell,creature) == allowed
                assert permitted(spell,creature,cursed=1) == (allowed and spell in ground)
        for side in range(2):
            for spell in blessings:
                assert permitted(spell,side=side,recanter=1) == (spell in cloak)
                assert permitted(spell,side=side,cursed=1,recanter=1) == (spell in ground & cloak)
                assert permitted(spell,side=side,dragons=1) == (spell==36)
                assert not permitted(spell,side=side,inhibition=1,vulnerability=1)
                assert permitted(spell,side=side,unit=83,vulnerability=1)
                assert not permitted(spell,side=side,unit=83)
                assert permitted(spell,side=side)
            for slot in (0,6,7,9,10,11):
                assert permitted(41,unit=0,stack=slot,side=side) == (slot<=10)
                assert not permitted(41,unit=56,stack=slot,side=side)
                assert permitted(41,unit=174+9*side,stack=slot,side=side) == (slot<=10)
                assert not permitted(41,unit=146,stack=slot,side=side,vulnerability=1)
        # Attacker stack 10 once shared the defender's first protection entry.
        assert not permitted(27,unit=83,side=1)
        assert permitted(27,stack=10,side=0)
        for left, right in itertools.product((0,41),repeat=2):
            if left or right:
                e = records["BattlePrepare"](stage=6, leftHuman=1)
                e.leaders[0].prayer, e.leaders[1].prayer = left, right
                e.leaders[0].hero, e.leaders[1].hero = b"Ann", b"Bob"
                e.leaders[0].spellName, e.leaders[1].spellName = b"Bless", b"Haste"
                said = vm.send_one("wog_forgotten_shrine","BattlePrepare",e).notice
                assert said == {(41,0): b"An ancient spirit lays Bless on Ann's troops.",
                                (0,41): b"An ancient spirit lays Haste on Bob's troops.",
                                (41,41): b"An ancient spirit lays Bless on Ann's troops. "
                                         b"Another one lays Haste on Bob's troops."}[left,right]
        for site, human, defender, other in itertools.product((30,48,2), range(2), range(2), range(2)):
            slot = (30, 48, 2).index(site)
            e = records["BattlePrepare"](stage=6, step=slot*2+defender)
            actor = e.leaders[defender]
            actor.hero, actor.female, actor.human = b"Ann", 1, human
            actor.venus = actor.hydromel = actor.berserker = 3
            e.leaders[1-defender].human = other
            r = vm.send_one("wog_potion_fountains", "BattlePrepare", e)
            assert bool(r.more) == (e.step < 5)
            expect = not (human and defender and other)
            if not human and (site == 48 or site == 2 and defender):
                expect = False
            assert r.fountain == (site if expect else 0) and bool(r.prompt) == (expect and human)
            assert r.recipient == (defender if expect else 0)
            gain = {30:(2,2,0,0,0),48:(10,0,0,3,1),2:(0,0,3,3,0)}[site]
            assert (r.change[0],r.change[1],r.morale,r.luck,r.sealMana) == (gain if expect else (0,)*5)
            actor.venus = actor.hydromel = actor.berserker = 0
            assert not vm.send_one("wog_potion_fountains", "BattlePrepare", e).fountain
        # Both sides draw after every battle, whatever they drank.
        for hydromel, berserker, power, human, roll in itertools.product(range(2), range(2), (1,2), range(2),
                                                                         (0,50,51,100)):
            with vm.draws(roll) as ranges:
                e = records["BattleResult"](stage=3, hydromel=hydromel, berserker=berserker,
                                            power=power, human=human, hero=b"Ann")
                r = vm.send_one("wog_potion_fountains", "BattleResult", e)
            assert ranges == [(0,100)]
            assert r.powerLost == (hydromel and berserker and power > 1 and roll > 50)
            assert bool(r.notice) == (r.powerLost and human)


def _wild_prepare(count, human, options=None):
    e = records["BattlePrepare"](stage=7, attacker=0, leftHuman=human)
    e.encounter.counter, e.encounter.human = count, human
    if options is not None:
        e.options = options
    return e


def _wild_board(count, roll, seed, options=None):
    e = records["BattleDeploy"](stage=9)
    e.encounter.counter, e.encounter.roll, e.encounter.seed = count, roll, seed
    e.encounter.human = True
    e.roster[:] = range(112)
    e.footprint[:] = [1] * 197
    e.vacant[21:41] = [True] * 20
    if options is not None:
        e.options = options
    return e


def _wild_reward(count, options=None, human=False):
    e = records["BattleReward"](stage=6, attacker=0, winner=0, human=human)
    e.encounter.counter = count
    if options is not None:
        e.options = options
    return e


def shooting(vm,ref,rng,cases):
    script = ref.script("wog_piercing_shot")
    offsets = {int(code):{} for code in (5,6,9,10,132,136)}
    for code,flag,amount in re.findall(r"VRv2606&v2609=(\d+)/(\d+):Sv2602 ([+-]\d+);",script):
        offsets[int(code)][int(flag)-365] = int(amount)
    assert sum(map(len,offsets.values())) == 12
    assert "VR(level:y):S(counter:x) :10 F0/13" in ref.script("wog_karmic_battles")
    with vm.profile("wog_piercing_shot", "wog_battlefields", "wog_karmic_battles"):
        assert vm.send("Bolt", records["Bolt"](3,87,89,20)).hex == 90
        vertical = vm.send("Bolt", records["Bolt"](3,72,89,20), hex=90)
        assert (vertical.hex, vertical.defense) == (-1, 13)
        assert vm.send("Bolt", records["Bolt"](2,87,89,20)).defense == 18
        archers = records["Piercing"](1,10,10,100,1,3,1,1,1,-1,-1,-1,-1)
        result = vm.send("Piercing", archers)
        assert (result.percent, result.damage) == (80, 370)
        archers.hero = 0
        result = vm.send("Piercing", archers, percent=80)
        assert (result.percent, result.damage) == (0, 210)
        for shield in range(4):
            archers.frontShield = shield
            assert vm.send("Piercing", archers).damage == 0
            archers.frontShield, archers.shield = -1, shield
            assert vm.send("Piercing", archers).damage == (105 if shield < 2 else 70)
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
            unit, defense = i%5, rng.randrange(60)
            r = vm.send("Bolt",records["Bolt"](unit,source,target,defense))
            assert r.hex == (hit if offset else -1)
            loss = {2:defense//10,3:defense//5+3}.get(unit,0)
            assert r.defense == max(0,defense-loss)
            e = records["Piercing"](1,rng.randrange(60),rng.randrange(65),rng.randrange(1,500),i%3 != 0,
                                    rng.randrange(4),*[rng.randrange(2) for _ in range(3)],
                                    *[rng.randint(-1,3) for _ in range(4)])
            base = int(e.count * [5,5,5.5,5.5,4][e.bless])
            if e.curse != -1:
                base = int(e.count * (2 if e.curse < 2 else 1.5))
            bonus = min(3*base,max(0,base//20+e.attack-e.defense))
            pct = 5*e.bow+10*e.string+15*e.arrows+[0,10,25,50][e.archery]
            if not e.hero:
                pct = 0
            total = base + bonus + base*pct//100
            if e.defense >= e.attack:
                part = c.c_float((100-(e.defense-e.attack)*5//2)/100).value
                total = int(c.c_float(total*part).value)
            if e.shield != -1:
                total = int(total/(2 if e.shield < 2 else 3))
            r = vm.send("Piercing",e,percent=33)
            assert r.percent == pct and r.damage == (0 if e.frontShield >= 0 else max(1,int(total/2)))
            e = _wild_prepare(rng.randrange(180), i%4!=3)
            count, roll, seed = max(1,e.encounter.counter), i%10, 0
            if roll:
                count += 1
                seed = rng.randrange(count+1000000,2**31)
            with vm.draws(roll,*[seed]*bool(roll and e.encounter.human)) as ranges:
                result = vm.send_one("wog_karmic_battles", "BattlePrepare", e)
            assert result.setEncounter
            assert ranges == [(0,9)]+[(count+1000000,2**31-1)]*bool(roll and e.encounter.human)
            assert (result.counter,result.roll,result.seed) == (count,roll,seed*e.encounter.human)
            award = vm.send_one("wog_karmic_battles", "BattleReward", _wild_reward(count)).field
            assert (award.kind, award.amount) == (7, (count//10+1)**2*100)
            if not e.encounter.human:
                continue
            e = _wild_board(count, roll, seed)
            low, high = (150,158) if split_draw(seed,2) == 0 else (132,136)
            if count < 140:
                low, high = 0, 0 if roll < 8 or count < 20 or count >= 120 else 3 if count >= 110 else 2
            pick = rng.randint(low,high)
            with vm.draws(*[pick]*(roll > 7 and high > 0)) as ranges:
                result = vm.send_one("wog_karmic_battles", "BattleDeploy", e).arrivals
            assert ranges == [(low,high)]*(roll > 7 and high > 0)
            groups = [s for s in result.stacks if s.count]
            assert len(groups) == (0,6,6,6,3,3,1,1,2,2)[roll]
            for j,group in enumerate(groups):
                own = seed
                if roll < 8:
                    level = min(count//10,13)
                    assert group.count == count*{6:1,3:2,1:4}[len(groups)]
                    start = {6:5,3:39,1:91}[len(groups)]+34*j
                    own = (start*2-34*(len(groups) > 1))*(j+1)-10000000+seed
                    town = split_draw(own,8)
                    if (town, level//2) != (1,6):
                        assert group.unit == town*14+level//2+7*(level >= 7)
                    else:
                        assert group.unit == 27
                else:
                    start = 73+34*j
                    assert group.unit == groups[0].unit and group.count == count
                    if count >= 140:
                        assert group.unit == (196 if pick == 136 else pick)
                assert group.hex == start + split_draw(own, 8)
        for level in range(14):
            # Exercise each rank with a single band, independent of the drawn town.
            e = _wild_board(max(1,level*10),6,2000000)
            group = vm.send_one("wog_karmic_battles", "BattleDeploy", e).arrivals.stacks[0]
            assert group.unit%14 == level//2 + (7 if level >= 7 else 0)
        # A two-cell defender needs an opening on its left. Count actual
        # openings before applying the seeded choice, even with no room.
        for free in range(9):
            e = _wild_board(1, 8, 2000000)
            e.footprint[:] = [2] * 197
            e.blocked[72:81] = [True] * (8-free) + [False] * (free+1)
            group = vm.send_one("wog_karmic_battles", "BattleDeploy", e).arrivals.stacks[0]
            assert group.hex == (81-free+split_draw(2000000, free) if free else 0)
        e.vacant[21:41] = [False] * 20
        assert not any(s.count for s in vm.send_one("wog_karmic_battles", "BattleDeploy", e).arrivals.stacks)
        e.vacant[21] = True
        assert sum(bool(s.count) for s in vm.send_one("wog_karmic_battles", "BattleDeploy", e).arrivals.stacks) == 1
        e.encounter.human = False
        assert not any(s.count for s in vm.send_one("wog_karmic_battles", "BattleDeploy", e).arrivals.stacks)
        assert not vm.send_one("wog_karmic_battles", "BattleReward", _wild_reward(48, human=True)).field.kind
        loss = records["BattleReward"](stage=5, attacker=0)
        reset = vm.send_one("wog_karmic_battles", "BattleReward", loss)
        assert reset.setCounter and reset.counter == 1
        for terrain in range(10):
            for magic, stem in enumerate(["Gr","Magi","Curs","Holy","Evil","Clov","Luci","Fier","Gr","Clou"]):
                e = records["Battlefield"](54,0,terrain,magic,0,0,0)
                expected = stem+str(terrain) if stem == "Gr" else stem
                assert vm.send("Battlefield",e).stem == (expected.encode() if terrain < 9 else b"")
        for size in range(1,102):
            assert vm.send("Backdrop",records["Backdrop"](size,255)).index == 255%size
    with vm.profile("difficulty_guards", "wog_karmic_battles"):
        options = records["Challenge"](day=1, guards=16)
        e = _wild_prepare(8, 1, options)
        with vm.draws(5, 2000000):
            first = vm.send_one("wog_karmic_battles", "BattlePrepare", e)
            e.encounter.counter, e.encounter.roll, e.encounter.seed = first.counter, first.roll, first.seed
            assert not vm.send_one("difficulty_guards", "BattlePrepare", e).setEncounter
        board = _wild_board(first.counter, first.roll, first.seed, options)
        groups = vm.send_one("wog_karmic_battles", "BattleDeploy", board).arrivals.stacks
        assert sum(group.count for group in groups) == 108
        assert not any(group.count for group in vm.send_one("difficulty_guards", "BattleDeploy", board).arrivals.stacks)
        reward = _wild_reward(first.counter, options)
        assert vm.send_one("wog_karmic_battles", "BattleReward", reward).field.amount == 200
        assert not vm.send_one("difficulty_guards", "BattleReward", reward).field.kind
    with vm.profile("wog_battlefields 1"):
        for size in range(1,102):
            with vm.draws(size) as ranges:
                assert vm.send("Backdrop",records["Backdrop"](size,255)).index == size-1
            assert ranges == [(1,size)]


def mapped_spells(vm, ref, rng, cases):
    assert "*(multiplier)" in ref.script("wog_summon_elementals")
    assert "WOG_GetRandomSeedByCoord" in ref.script("wog_spellbook")
    with vm.profile("wog_summon_elementals","wog_obelisk_runes","wog_spellbook"):
        def collection(seed, x, y, z, human, luck, wisdom):
            e = records["AdventureUse"](seed=seed, luck=luck)
            e.goods.kind, e.goods.artifact = 5, 0
            e.offer.wisdom = wisdom
            site = e.offer.visit
            site.object, site.x, site.y, site.z, site.human = 5, x, y, z, human
            return e

        def receive(e):
            r = vm.send_one("wog_spellbook", "AdventureUse", e)
            assert r.mode == 3 and r.options[0].id == 1
            change = r.options[0].change
            assert change.mark == 5 and change.unique
            if e.offer.visit.human:
                assert (r.pictures[0].kind, r.pictures[0].id) == (8, 0)
            else:
                assert not r.text
            return change.learn, r.text

        scarce = collection(12, 8, 8, 0, 0, 3, 3)
        scarce.catalog.levels[:] = [2]*70
        scarce.catalog.allowed[17] = True
        learned, _ = receive(scarce)
        assert [i for i, known in enumerate(learned) if known] == [17]
        scarce.catalog.allowed[17] = False
        assert not any(receive(scarce)[0])
        for kind, item in ((5, 1), (0, 0), (1, 0)):
            scarce.goods.kind, scarce.goods.artifact = kind, item
            with vm.draws() as draws:
                assert not vm.send_one("wog_spellbook", "AdventureUse", scarce).mode
            assert not draws
        # Script 51:47-136, UN:N1. Reproduce the eleven draws of found-book
        # and the reversed order of names within each tier of z127003.
        book = collection(12, 8, 8, 0, 1, 3, 3)
        spells = [(5, 68, b"Water Elemental"), (4, 55, b"Slayer"), (4, 23, b"Meteor Shower"),
                  (3, 14, b"Earthquake"), (3, 12, b"Force Field"), (2, 17, b"Lightning Bolt"),
                  (2, 24, b"Death Ripple"), (2, 45, b"Weakness"), (1, 32, b"Protection from Water"),
                  (1, 41, b"Bless"), (1, 31, b"Protection from Fire")]
        picks = []
        for tier, spell, name in spells:
            book.catalog.levels[spell], book.catalog.allowed[spell] = tier, True
            book.catalog.names[spell].value = name
            picks.extend([spell, *range(1, 70)])
        expected = (b"You stumble over a spellbook, looking as if it would be older than the hills. \n \n"
                    b"You are ecstatic when you realize that it contains the basic spells Protection from Fire, "
                    b"Bless and Protection from Water, the advanced spells Weakness, Death Ripple and Lightning Bolt, "
                    b"the expert spells Force Field and Earthquake, the master spells Meteor Shower and Slayer "
                    b"and even the grandmaster spell Water Elemental!")
        for title in (b"Water Elemental", b"Summon: Water Messenger"):
            book.catalog.names[68].value = title
            with vm.draws(*picks):
                learned, notice = receive(book)
            assert notice == expected.replace(b"Water Elemental", title)
            assert {j for j, known in enumerate(learned) if known} == {j for _, j, _ in spells}
        for i in range(81):
            # Script 4:16 adds bit 2 to the four summoning spells only.
            result = vm.send("SpellDefinition", records["SpellDefinition"](i), adventure=i < 10)
            assert result.adventure == (i < 10 or 66 <= i <= 69)
        units = [114, 113, 115, 112]
        e = records["AdventureMagic"](spell=-1, power=12, mana=100, purpose=3)
        e.units[:] = units
        e.skills[:] = [3, 0, 2, 1]
        e.levels[:] = [3]*4
        e.learned[:] = [1, 0, 1, 1]
        e.fits[:] = [1]*4
        e.prices[:] = [10]*4
        assert vm.send("AdventureMagic", e, unit=-1).unit == units[0]
        e.skills[1] = 3
        e.learned[1] = 1
        assert vm.send("AdventureMagic", e, unit=-1).unit == units[1]
        e.fits[1] = 0
        e.prices[0] = 11
        assert vm.send("AdventureMagic", e, unit=-1).unit == units[2]
        e.fits[:] = [0]*4
        assert vm.send("AdventureMagic", e, unit=-1).unit == -1
        for i in range(cases):
            e = records["AdventureMagic"](66+i%4,i%11 == 0,rng.randrange(1,100),
                                           rng.randrange(1000),i%7 == 0)
            e.skills[:] = [rng.randrange(4) for _ in range(4)]
            e.learned[:] = [rng.randrange(2) for _ in range(4)]
            e.fits[:] = [rng.randrange(2) for _ in range(4)]
            e.prices[:] = [rng.randint(1,60) for _ in range(4)]
            e.units[:] = units
            e.levels[:] = [3 if rng.randrange(3) == 0 else rank for rank in e.skills]
            eligible = [j for j in (1,0,2,3) if e.learned[j] and e.levels[j] == 3 and
                        10*e.prices[j] <= e.mana and e.fits[j]]
            pick = max(eligible, key=lambda j: e.skills[j], default=-1)
            for spell, j in ((e.spell, i%4), (-1, pick)):
                e.spell = spell
                e.purpose = 3 if spell == -1 else 0
                result = vm.send("AdventureMagic",e,unit=-1)
                works = j >= 0 and not e.used and not e.cursed and 10*e.prices[j] <= e.mana
                if spell >= 0:
                    assert result.cost == 10*e.prices[j]
                    e.purpose = 1
                    quote = vm.send("AdventureMagic",e,unit=-1)
                    assert quote.cost == result.cost and not quote.action and not quote.weekly
                assert result.action == (2 if works else 1) and bool(result.weekly) == works
                assert result.unit == (units[j] if works else -1)
                assert bool(result.notice) == (spell > 0 and bool(e.used) and not e.cursed)
                if works:
                    assert result.cost == 10*e.prices[j] and result.count == max(2,e.levels[j]+1)*e.power
            if i == 0:
                map_scan(vm, "wog_obelisk_runes", 1, 57)
            rune = records["MapSite"](object=57, stage=1)
            rune.allowed[:] = [rng.randrange(2) for _ in range(10)]
            choices = [j for j in range(1,10) if rune.allowed[j]]
            pick = rng.randrange(max(1,len(choices)))
            with vm.draws(*[pick]*(len(choices)>0)) as ranges:
                result = vm.send_one("wog_obelisk_runes","MapSite",rune)
            assert ranges == [(0,len(choices)-1)]*(len(choices)>0)
            assert result.spell == (choices[pick] if choices else 0)
            spell = 1+i%9
            use = records["AdventureUse"]()
            use.offer.visit.object, use.offer.visit.human = 57, i%2
            use.offer.freeSpell = spell
            result = vm.send_one("wog_obelisk_runes","AdventureUse",use)
            gift = result.options[0].change
            assert gift.cast == (i%2 or spell in (6,7)) and gift.mana == 10*(not gift.cast)
            assert bool(result.text) == bool(i%2) and result.mode == (4 if i%2 else 3)
            if i%2:
                assert result.pictures[0].kind == 9 and result.pictures[0].id == spell
            use.offer.freeSpell = 0
            assert not vm.send_one("wog_obelisk_runes","AdventureUse",use).mode
            book = collection(rng.randint(11,55),rng.randrange(257),rng.randrange(257),
                              i%2,1,rng.randrange(4),rng.randrange(4))
            book.catalog.levels[:] = [1+j%5 for j in range(70)]
            book.catalog.allowed[:] = [j%3 != 0 for j in range(70)]
            site = book.offer.visit
            x,y = [a if 1 <= a <= 255 else 255 for a in [site.x,site.y]]
            seed = (book.seed * 255*x*255*y+(site.z or book.seed)) & 0xffffffff
            while True:
                seed = (seed+0x9e3779b9) & 0xffffffff
                v = ((seed^(seed>>15))*0x85ebca6b) & 0xffffffff
                v = ((v^(v>>13))*0xc2b2ae35) & 0xffffffff
                v ^= v>>16
                if v < 4294967290:
                    break
            rank = v%10 + book.luck + 2*book.offer.wisdom-6
            learned, _ = receive(book)
            found = [i for i,n in enumerate(learned) if n]
            assert 57 not in found
            assert all(book.catalog.allowed[j] for j in found)
            assert [sum(book.catalog.levels[j]==l for j in found) for l in range(1,6)] == [
                3,3,2*(rank>=4),2*(rank>=7),int(rank>=9)]


def calendar(vm, ref, rng, cases):
    assert "VR(nextType):S(currentType) +1" in ref.script("wog_week_of_monsters")
    assert "Sy3 *y2 :20 -1 -y2" in ref.script("wog_mysticism")
    with vm.profile("wog_week_of_monsters", "wog_mysticism"):
        def plan(e):
            return vm.send_one("wog_week_of_monsters", "CalendarPlan", e)

        # A refresh preserves the saved subject. A new mine uses the independent stream.
        e = records["CalendarPlan"](phase=1, current=1, pending=2)
        with vm.draws():
            assert plan(e).decision == 1
        e.phase = 0
        with vm.draws(5) as draws:
            r = plan(e)
        assert draws == [(0, 6)] and vm.apart == [0] and (r.decision, r.kind, r.subtype) == (2, 2, 5)
        e.grail = 1
        with vm.draws():
            r = plan(e)
        assert (r.kind, r.subtype) == (4, 42)

        # A resource ID must not replace the creature excluded from the next draw.
        e = records["CalendarPlan"](current=2, subject=3, previous=1, preceding=0)
        e.values[132], e.values[154] = 90000, -1
        for unit in (0, 3):
            e.ordinary[unit] = e.wandering[unit] = e.values[unit] = 1
        with vm.draws(0, 3) as draws:
            assert plan(e).subtype == 3
        assert draws == [(0, 196)] * 2 and not vm.apart
        e.wandering[3] = 0
        with vm.draws():
            assert plan(e).subtype == 0
        e.wandering[3] = 1
        e.owners[:] = [-1] * 156
        e.troops[:] = [-1] * (156 * 7)
        e.alive[5], e.owners[12] = 1, 5
        e.troops[12*7:12*7+3] = [3, 0, 3]
        with vm.draws(1) as draws:
            assert plan(e).subtype == 3
        assert draws == [(0, 1)]
        e.phase = 2
        with vm.draws(3):
            assert plan(e).decision == 0
            assert vm.send_one("wog_mysticism", "CalendarPlan", e).subtype == 3

        # Script 58, lines 352 and 397-401. Keep both real damage gains in the report.
        w = records["Calendar"](1,42,36,1,single=b"Imp",plural=b"Imps",dragon=-1)
        w.stats[2],w.stats[3] = 3,9
        effect = vm.send("Calendar",w,companion=-1)
        assert list(effect.extra[2:4]) == [1,3]
        assert [line for line in effect.report.splitlines() if b"Damage" in line] == [b"{+1 / +3 Damage}"]
        w.stats[3] = 4
        assert b"{+1 Damage}" in vm.send("Calendar",w).report
        w.stats[2] = w.stats[3] = 0
        assert b"Damage" not in vm.send("Calendar",w).report
        for i in range(cases):
            e = records["CalendarPlan"](current=i%5,grail=i%9==0)
            r = plan(e)
            expected = 4 if e.grail else [1,2,3,1,1][i%5]
            assert r.decision == 2 and r.kind == expected
            danger = i%11==0
            w = records["Calendar"](r.kind,rng.randrange(7) if expected==2 else 42,rng.choice([36,72,108,144,252]),
                                    rng.randint(1,500),value=12000 if danger else 11999,dragon=-1,banner=1,
                                    single=b"Imp",plural=b"Imps",familiars=b"Familiars")
            w.stats[:] = [rng.randrange(100) for _ in range(7)]
            effect = vm.send("Calendar",w,companion=-1)
            assert effect.companion == (43 if expected==4 else -1)
            n = vm.send("Calendar",records["Calendar"](phase=1,first=i%2,report=effect.report,
                                                       seer=b"Rion" if i%3 else b"",next=effect.forecast))
            text = effect.report.decode("cp1252")
            if i%2:
                text = "{Week of Monsters}\n\nWeek one is not a monster week."
            if i%3:
                text += ("\n\nRion's Mysticism skill predicts the next week will be a "
                         + effect.forecast.decode("cp1252") + ".")
            assert n.text.decode("cp1252") == text
            scale = min(12,max(1,2*((w.width-1)//36)))
            if expected == 2:
                assert not any(effect.extra) and effect.production == 2 and not effect.refugees
                assert effect.report.startswith(effect.forecast + b"\n\nAll ")
                assert effect.placements == 4*scale
            else:
                assert list(effect.extra) == [max(int(v>0),v//(2 if j==6 else 3))
                                               for j,v in enumerate(w.stats)]
                assert effect.refugees == (not danger)
                assert effect.placements == (0 if danger else 2*scale)
                assert effect.bannerOdds == (0 if danger else 10)
                if effect.placements:
                    assert (effect.hostility, effect.ceiling) == (4, 10)
                values = list(effect.extra)
                if values[2] != values[3]:
                    values[2] = "%d / +%d" % (values[2], values[3])
                gains = "".join("\n{+%s %s}" % (values[j],name) for j,name in
                                ((0,"Attack"),(1,"Defense"),(2,"Damage"),(4,"Health"),(5,"Speed"),(6,"Growth"))
                                if values[j])
                assert effect.report.decode("cp1252") == ("{Week of the Imp}\n\nAll Imps receive the following "
                    "bonuses all week:" + ("\n(Familiars too)" if expected==4 else "") + "\n" + gains)
            m = records["ManaRecovery"](phase=2,mysticism=rng.randrange(4),level=rng.randint(1,60),
                    mana=rng.randrange(500),maximum=rng.randint(1,500),specialist=rng.randrange(2),human=rng.randrange(2))
            value = m.mana
            if m.mysticism and m.mana < m.maximum:
                extra = m.maximum*m.mysticism//20-1-m.mysticism+m.specialist*(m.maximum*m.level//200)
                value = max(1,min(m.maximum,value+extra*(2-m.human)))
            result = vm.send("ManaRecovery",m,mana=m.mana)
            assert result.mode == 1 and result.mana == value
            m.phase = 0
            assert not vm.send("ManaRecovery",m).mode
            enemy = screen_event(screen=0, device=2, down=1, role="enemyHero")
            d = enemy.sight
            d.rank,d.mana,d.dist2,d.radius = m.mysticism,rng.randrange(12),rng.randrange(100),rng.randrange(4,10)
            d.hero,d.subject,d.female,d.subjectFemale = b"Rion",b"Mutare",i%2,i%3==0
            allow = d.rank == 3 and d.mana >= 5 and (d.radius+1)**2 > d.dist2
            with vm.draws():
                result = issue(vm, "wog_mysticism", enemy)
            assert (requested(result) == "inspect") == allow and result.inspect.mana == 5*allow
            he,his = ("she","her") if d.female else ("he","his")
            assert result.notice.decode("cp1252") == (f"Rion spots Mutare from a distance. With the aid of {his} "
                f"Mysticism skill, {he} can learn all about {'her' if d.subjectFemale else 'his'} skills, creatures, "
                "artifacts, experience and spells. This does however cost 5 spell points.\n\n"
                "Do you wish to learn about these things?" if allow else "")
            # The last guild of the town type needs no prediction.
            guild = screen_event(screen=4, device=2, down=1, role="guild")
            g = guild.sight
            g.rank,g.guild,g.town,g.mana = rng.randrange(4),rng.randrange(6),rng.randrange(9),rng.randrange(90)
            g.hero,g.subject = b"Rion",b"Whitestone"
            top = {0:4,6:3,7:3}.get(g.town,5)
            allow = g.rank > 1 and 0 < g.guild < top
            with vm.draws():
                result = issue(vm, "wog_mysticism", guild)
            quote = result.inspect
            assert (requested(result) == "inspect",quote.levels,quote.movement,quote.mana) == (allow,top*allow,allow,g.mana*allow)
            assert ("walks over to Whitestone Mage Guild" in result.notice.decode("cp1252")) == allow
            guild.device = 1
            assert not issue(vm,"wog_mysticism",guild).action

            forecast = records["CalendarPlan"](phase=3,weekday=i%7+1)
            forecast.ranks[:] = [0,g.rank,0,1 if i%2 else 0,0,0,0,0]
            with vm.draws():
                reader = vm.send_one("wog_mysticism","CalendarPlan",forecast).reader
                assert not plan(forecast).decision
            assert reader == (0 if forecast.weekday != 2 else 2 if g.rank else 4 if i%2 else -1)
            forecast.phase = 2
            forecast.ordinary[3] = forecast.wandering[3] = forecast.values[3] = 1
            forecast.values[132] = 90000
            forecast.story.requested = 1
            forecast.story.hero = b"Rion"
            forecast.story.forecast = b"Week of the Imp" if i%2 else b""
            way,kind = rng.randrange(5),rng.randrange(33)
            with vm.draws(3,way,kind) as ranges:
                answer = vm.send_one("wog_mysticism","CalendarPlan",forecast)
            assert ranges == [(0,196),(0,4),(0,32)] and vm.apart == [1,2]
            text = answer.message.decode("cp1252")
            assert "unit 3" in text and "Rion" in text and "@" not in text
            assert ("will be a Week of the Imp!" in text) == bool(i%2)


def diplomacy(vm, ref, rng, cases):
    assert "VR(random:y):R0/0/3" in ref.script("wog_random_hero")
    assert "WOG_69_ChoosePlayersToCurrentTeam" in ref.script("wog_custom_alliances")
    assert "(ARMY_SLOT_FIRST)/y(guardTypePtr)" in ref.script("wog_transfer_owner")
    with vm.profile("wog_random_hero", "wog_custom_alliances", "wog_transfer_owner"):
        for resident, visitor in ((b"", b""), (b"Gelu", b""), (b"", b"Orrin"), (b"Gelu", b"Orrin")):
            t = records["Transfer"](98, 0, 0, 0, 0, resident=resident, visitor=visitor)
            r = vm.send("Transfer", t)
            assert bool(r.dismiss) == bool(resident or visitor)
            assert (b"Garrison: Gelu" in r.dismiss) == bool(resident)
            assert (b"Visitor: Orrin" in r.dismiss) == bool(visitor)
            assert r.full and r.neutral
        for i in range(cases):
            with vm.draws(i%4) as ranges:
                leader = vm.send("NeutralLeader")
                assert leader.lead == (i%4 == 0)
            assert ranges == [(0,3)]
            k = rng.choice([17,20,33,42,53,55,98,109,112,219,66,21])
            t = records["Transfer"](k,rng.randrange(70,91),i%8,i%8 if i%4 else 0,i%3>0)
            for p in range(8):
                t.active[p] = int(p%3!=0)
            v = vm.send("Transfer",t)
            assert bool(v.refusal) == (k==17 and 80<=t.subtype<=88)
            assert not v.refusal or v.creature == t.subtype+70
            ok = t.owner==t.player and k not in (66,21) and (k not in (55,109,112) or t.capture) and not (
                k==17 and 80<=t.subtype<=88)
            assert v.allow == v.neutral == ok
            assert list(v.recipient) == [bool(ok and t.active[p] and p!=t.player) for p in range(8)]
            a = records["Alliances"]()
            players = sorted(rng.sample(range(8),rng.randrange(1,9)))
            a.teams[:] = [-1]*8
            for p in players:
                a.active[p], a.human[p] = 1, (p+i)%2
            r = vm.send("Alliances",a)
            assert r.ask == 1 and r.options[0].value == b"{Default}"
            a.step = 1
            r = vm.send("Alliances",a)
            rows = [j for j in range(8) if r.options[j].value]
            assert r.ask == 2 and rows == [0]+list(range(2,len(players)))
            a.step, a.answer = 2, rng.choice(rows)
            # The original's own steps, lines 92 to 180
            total = left = a.answer or len(players)
            free, teams, number = list(players), {}, 0
            while number < total:
                number += 1
                left = min(left,len(free))
                if left == len(free) or left < 2:
                    for p in free:
                        teams[p] = total-left
                        left -= left > 1
                    free = []
                    break
                r = vm.send("Alliances",a)
                assert r.ask == 3 and (r.round,r.total,r.left) == (number,total,left)
                assert [j for j in range(8) if r.options[j].value] == free
                picked = rng.sample(free,rng.randrange(1,len(free)+1))
                a.answer = sum(1<<p for p in picked)
                a.teams[:], a.total, a.left, a.round, a.text = list(r.teams), r.total, r.left, r.round, r.text
                for p in picked:
                    teams[p] = total-left
                free = [p for p in free if p not in picked]
                left -= 1
            r = vm.send("Alliances",a)
            assert r.ask == 4 and list(r.teams) == [teams.get(p,-1) for p in range(8)]
            assert r.title.endswith(b"is this correct?") and all(
                b"{Team #%d}" % (t+1) in r.title for t in teams.values())
            for p, colour in enumerate((b"Red", b"Blue", b"Tan", b"Green", b"Orange", b"Purple", b"Teal", b"Pink")):
                assert (colour in r.title) == bool(a.active[p])
                if a.active[p]:
                    assert colour + (b" Human" if a.human[p] else b" AI") in r.title


def curses(vm):
    with vm.profile("wog_chest"):
        for i in range(16):
            c = vm.send("ChestCurse",records["ChestCurse"](i))
            assert list(c.spells)==[x if i&1<<j else 0 for j,x in enumerate((73,71,45,54))] and c.duration == 255


def party(vm,ref,rng,cases):
    script = ref.script("wog_creature_relationships")
    assert "VRv1357:S10-y9" in script and "VRy1:S14" in script
    deck = ref.script("wog_cards_of_prophecy")
    permutations = [tuple(["atk","def","pwr","knl"].index(key.strip("()")) for key in text.split("/"))
                    for text in re.findall(r"variant\)=\d+:F([a-z()/]+);",deck)]
    assert len(permutations) == 23
    assert "E600000/31/1 F13/13/13/13" in ref.script("wog_hourglass")
    with vm.profile("es_unarmed", "wog_quick_combat", "wog_cards_of_prophecy", "gem_fixes", "es_sacrifice"):
        assert vm.order("BattlePrepare") == [("engine_combat", 500), ("es_sacrifice", 480),
            ("wog_quick_combat", 470), ("gem_fixes", 460), ("es_unarmed", 450), ("wog_cards_of_prophecy", 440)]
        for left, right, tutorial, choice in itertools.product(range(2), range(2), range(2), range(4)):
            opening = records["BattlePrepare"](leftHuman=left, rightHuman=right,
                                               tutorial=tutorial, preference=choice)
            mode = vm.send_one("engine_combat", "BattlePrepare", opening).mode
            expected = 0 if not (left or right) else 1 if tutorial or (left and right) else choice + 1
            assert mode == expected
        for lead, a, b in itertools.product((-1, 0, 5), (0, 1), (0, 1)):
            route = records["BattlePrepare"](stage=2, armies=1, attacker=lead, leftTroops=a, rightTroops=b)
            assert vm.send_one("es_unarmed", "BattlePrepare", route).shortcut == (lead >= 0 and not (a and b))
    with vm.profile("wog_creature_relationships","wog_cards_of_prophecy","wog_hourglass"):
        for hp, count in ((1,1), (10,1), (10,2)):
            details = ("Orrin's unit 2 is upgraded to unit 3. Orrin's unit 18 is upgraded to unit 19." if count == 1
                       else "Orrin's units 2 are upgraded to units 3. Orrin's units 18 are upgraded to units 19.")
            e = records["CompanyRelations"](9, b"Orrin")
            for j in range(7):
                e.troops[j].unit = -1
            for j, unit in enumerate((2, 18)):
                e.troops[j].unit, e.troops[j].count, e.troops[j].hp = unit, count, hp
            out = records["CompanyRelationsResult"]()
            out.units[:] = [t.unit for t in e.troops]
            out.counts[:] = [t.count for t in e.troops]
            with vm.draws(0, 0):
                r = vm.send("CompanyRelations", e, out)
            assert r.units[:2] == [3, 19] and r.notes[0].value == ref.say("147006", Z1="Orrin", Z2=details)
        for morale in (0,-1):
            e = records["CompanyRelations"](0,b"Orrin",morale)
            for j in range(7):
                e.troops[j].unit = -1
            for j, unit in enumerate((12,54)):
                e.troops[j].unit, e.troops[j].count, e.troops[j].hp = unit, 2, 100
            out = records["CompanyRelationsResult"]()
            out.units[:], out.counts[:] = [t.unit for t in e.troops], [t.count for t in e.troops]
            with vm.draws(15):
                result = vm.send("CompanyRelations", e, out)
            assert bool(result.notes[2].value) == (morale < 0)
        for i in range(cases):
            e = records["CompanyRelations"](0,b"Orrin",rng.randrange(-3,4),rng.randrange(4),rng.randrange(4))
            for j in range(7):
                e.troops[j].unit = -1
            for j,(unit,hp) in enumerate(((12,200),(54,160),(2,10),(18,15))):
                t = e.troops[j]
                t.unit,t.hp,t.count = unit,hp,rng.randrange(1,100)
            def relate(*rolls):
                out = records["CompanyRelationsResult"]()
                out.units[:], out.counts[:] = [t.unit for t in e.troops], [t.count for t in e.troops]
                with vm.draws(*rolls) as ranges:
                    vm.send("CompanyRelations", e, out)
                return out, ranges
            roll = rng.randrange(1,101)
            r, ranges = relate(roll)
            assert ranges == [(1,100)]
            attack = roll <= (14-2*e.diplomacy)*(1-min(0,e.morale))
            assert bool(r.notes[2].value if hasattr(r.notes[2],"value") else r.notes[2]) == attack
            for j in range(2):
                attacker, target = e.troops[1-j], e.troops[j]
                damage = attacker.count*attacker.hp*(10-e.luck)//100 if attack else 0
                n = max(0,target.count-(damage+target.hp-1)//target.hp)
                assert (r.counts[j],r.units[j]) == (n,target.unit if n else -1)
            e.pair = 9
            rolls = [rng.randrange(100) for _ in range(2)]
            r, ranges = relate(*rolls)
            assert ranges == [(0,99)]*2
            for j in range(2):
                other,base = e.troops[3-j],e.troops[2+j]
                threshold = max(1,min(25,other.count*other.hp*5//(base.count*base.hp)))
                assert r.units[2+j]==base.unit+int(rolls[j]<threshold)
            p=records["BattlePrepare"](stage=3, cards=1, difficulty=i%5, intelligenceBits=float_bits(1.25), mana=200)
            p.power[:] = [rng.randrange(t,40) for t in (0,0,1,1)]
            p.hero, p.mysticism = b"Orrin", i%4
            card = i%(26 if i%5<2 else 30)
            allowed = [[p.power[t] for t in order] for order in permutations if p.power[order[2]] and p.power[order[3]]]
            pick = rng.randrange(len(allowed))
            with vm.draws(card, *[pick]*(card == 25)) as ranges:
                r=vm.send_one("wog_cards_of_prophecy","BattlePrepare",p)
            assert ranges == [(0, 25 if i%5<2 else 29)] + [(0,len(allowed)-1)]*(card == 25)
            expected = list(p.power)
            if card < 24:
                expected[card%4] += (card//4 or -1)
                assert r.notice.endswith(b" by %d for this battle." % (card//4 or -1))
            elif card == 24:
                expected = [(sum(p.power)+3)//4]*4
            elif card == 25:
                expected = allowed[pick]
            else:
                index = card-26
                low = int(index>=2)
                total = (p.power[index]+2-low)//3
                expected = [low if index == n else x+total for n,x in enumerate(p.power)]
            assert [v+d for v,d in zip(p.power,r.change)] == expected
            mana=max(-200,int(12.5*(expected[3]-p.power[3])))
            assert r.mana==mana and r.borrowed==(mana*[100,80,70,60][i%4]//100 if mana>0 else mana)
            p.remote=1
            with vm.draws():
                assert not any(bytes(vm.send_one("wog_cards_of_prophecy","BattlePrepare",p)))
        for j in range(4):
            assert bool(vm.send("Hourglass", records["Hourglass"](j & 1, j >> 1)).prompt) == (j == 3)
        for j in range(16):
            e=records["Asmodeus"]()
            for n, hero in enumerate((155, 0, 149, 152)):
                e.spare[hero] = int(bool(j & (1 << n)))
            result=records["AsmodeusResult"](-1)
            result.profession = result.specialty = -1
            result.level=1
            result.skills[:] = [-1]*10
            r=vm.send("Asmodeus",e,result)
            lord = 152 if j & 8 else 149 if j & 4 else 155 if j & 1 else -1
            assert r.leader == lord
            assert (r.profession, r.specialty) == {149: (6, 26), 152: (7, 25)}.get(lord, (-1, -1))
            assert bool(r.commanderAbsent) == (lord >= 0)
            assert bool(r.notice) == (lord < 0)
            if lord >= 0:
                assert len(set(r.skills))==10 and sum(r.spells)==7 and (r.level,r.stats)==(31,13)
        e = records["Asmodeus"]()
        e.spare[0] = 1
        e.restoring = 1
        assert vm.send("Asmodeus", e, leader=-1, level=1).leader == 0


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
        for before in (b"", b"Earth spells.", b"Earth spells. ", b"Earth spells.\n"):
            event = records["Description"](kind=0, id=165)
            expected = before + (b" " if before and not before.endswith((b" ", b"\n")) else b"")
            assert vm.send("Description", event, text=before).text == expected + b"Transforms into other creatures in combat."
        for count, phrase in ((1, b"Metamorph transforms"), (2, b"Metamorphs transform")):
            first = records["Metamorph"](0,165,165,count,count,count,-1,0)
            first.hp[165], first.hp[0], first.level[0] = 100,10,1
            first.high[0] = first.fight[0] = first.room[0] = 1
            with vm.draws(5,0):
                r = vm.send_one("wog_metamorphs","Metamorph",first,records["MetamorphResult"](-1))
            assert r.notice == b"The " + phrase + b" into units 0!"
            first.phase, first.unit, first.victim = 1, 0, 1
            first.hp[1] = count * 10
            first.high[1] = first.room[1] = 1
            r = vm.send_one("wog_metamorphs","Metamorph",first,records["MetamorphResult"](-1))
            assert (r.count, r.notice) == (1, b"The " + phrase + b" into unit 1!")
        for owner in (0, 1):
            end = records["Metamorph"](2,165,1,10,20,20,-1,owner)
            end.hp[165], end.hp[1], end.lost = 70, 10, 2
            assert vm.send_one("wog_metamorphs","Metamorph", end).count == 8
            end.lost, end.wound, end.count = 1, 60, 19
            assert vm.send_one("wog_metamorphs","Metamorph", end).count == 8
            end.lost, end.wound, end.count = 9, 69, 1
            assert vm.send_one("wog_metamorphs","Metamorph", end).count == 1
            end.count = 0
            assert vm.send_one("wog_metamorphs","Metamorph", end).count == 0
        # Line 70 accepts a clone summoned after the 42 slots were recorded.
        # Neither the kill nor the restore trigger sees a Metamorph in that slot.
        clone = records["Metamorph"](0,-1,165,0,2,2,-1,-1)
        clone.hp[165], clone.hp[0], clone.level[0] = 100,10,1
        clone.high[0] = clone.fight[0] = clone.room[0] = 1
        with vm.draws(5,0):
            r = vm.send_one("wog_metamorphs","Metamorph",clone,records["MetamorphResult"](-1))
        assert (r.unit,r.count) == (0,20)
        clone.unit, clone.current, clone.count, clone.victim = 0,20,20,1
        clone.high[1] = clone.hp[1] = clone.room[1] = 1
        for phase in (1,2):
            clone.phase = phase
            assert vm.send_one("wog_metamorphs","Metamorph",clone,records["MetamorphResult"](-1)).unit == -1
        for i in range(cases):
            n, hp = rng.randrange(1,4001), rng.randrange(10,300)
            e=records["Metamorph"](0,165,165,n,n,n,-1,i%3)
            e.hp[165], e.level[165] = hp,6
            for j in (0,11,45,91,122,137,146,153,161,182,193):
                e.hp[j],e.level[j] = rng.randrange(1,190),rng.randrange(7)
                e.high[j],e.fight[j],e.room[j] = (rng.random()<.9 for _ in range(3))
            eligible = [j for j in [0,11,45,91,137,153,193] if 1<=e.level[j]<=5 and e.hp[j]<=hp*n
                        and e.high[j] and e.fight[j] and e.room[j]]
            order = rng.sample(range(197),197)
            tries = order[:min(map(order.index,eligible))+1] if eligible else []
            with vm.draws(7,*tries) as ranges:
                r=vm.send_one("wog_metamorphs","Metamorph",e,records["MetamorphResult"](-1))
            if not eligible:
                assert r.unit==-1 and ranges==[(0,196)]
            else:
                assert r.unit==min(eligible,key=order.index) and r.count==n*hp//e.hp[r.unit]
                assert ranges==[(0,196)]*(2+order.index(r.unit))
                e.unit = r.unit
                e.phase = 2
                e.current = r.count
                e.count = r.count if i%2 else rng.randrange(1,r.count+1)
                r=vm.send_one("wog_metamorphs","Metamorph",e)
                remaining=n*hp-(e.current-e.count)*e.hp[e.unit]
                assert r.unit==165 and r.count==max(1,remaining//hp)
            action = records["BattleAction"](stage=6)
            s = action.hand
            s.seed,s.x,s.y,s.z = rng.randrange(11,56),rng.randrange(300),rng.randrange(300),i%2
            turn, s.scrolls, s.stacks = rng.randrange(60),1+i%5,rng.randrange(1,43)
            actor, s.hero = rng.randrange(42),i%156
            action.actor.side,action.actor.slot = divmod(actor,21)
            action.battle.round=turn
            action.requested=2
            action.order=3
            def scroll_action():
                return vm.send_one("wog_living_scrolls","BattleAction",action)
            s.object,s.enemy=54,4
            assert not scroll_action().scroll
            s.object,s.enemy=53,-1
            assert not scroll_action().scroll
            s.object=54
            assert scroll_action().scroll==1
            s.ready,action.stage=1,4
            x,y = [a if 1 <= a <= 255 else 255 for a in (s.x,s.y)]
            seed=s.seed*255*x*255*y+(s.z or s.seed)
            r=scroll_action()
            assert r.chance==(20*s.scrolls if split_draw(seed+turn,100)<20*s.scrolls else 0)
            assert r.scroll==(3 if r.chance else 0)
            action.stage=3
            s.chance=r.chance
            roll=rng.randrange(1,101)
            with vm.draws(*[roll]*(s.chance>0)) as ranges:
                r=scroll_action()
            assert ranges==[(1,100)]*(s.chance>0)
            if roll<=s.chance:
                assert r.scroll==4 and not r.chance and r.index==split_draw(seed+102*actor+6*s.hero+2*turn,s.scrolls)
                s.chance=r.chance
                assert not scroll_action().scroll
            else:
                assert r.scroll==(3 if s.chance else 0) and r.chance==(s.chance+100//s.stacks if s.chance else 0)
            s.chance=20*(i%5+1)
            action.requested=1
            with vm.draws():
                assert not scroll_action().scroll
                action.requested=6
                action.battle.placement=1
                assert not scroll_action().scroll
            action.battle.placement=0
            action.stage=7
            s.targets=1+i%187
            target=scroll_action()
            offset=72*s.hero+26*turn+2*(s.chance+1)
            assert target.scroll==5 and target.target==split_draw(seed+offset,s.targets)
        for i in range(70):
            r=vm.send("SpellDefinition",records["SpellDefinition"](i,512,-1),damage=True).scroll
            assert bool(r.target)==(10<=i<65 and i not in (38,39,40))
            if r.target:
                assert r.target==(7 if i in (12,13) else 1)
            assert not vm.send("SpellDefinition",records["SpellDefinition"](i,131072,-1)).scroll.target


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
    def progress(c, phase=0, limit=4, choice=-1, **kw):
        e = records["CommanderProgress"](npc=c, limit=limit, phase=phase, choice=choice, **kw)
        return vm.send_one("wog_commanders", "CommanderProgress", e, learn=-1)
    def recruit(c, funds=(0,)*7, choice=-1, town=0, faction=0, human=False, **kw):
        e = records["TownCommand"](origin=2, step=int(choice >= 0))
        e.city.faction = town
        e.leader.profession, e.leader.human = 2*faction, human
        e.npc = records["TownCandidate"](status=c.status, faction=c.faction, level=c.level,
                                         choice=choice, **kw)
        e.wallet.resources[:] = (*funds, 0)
        return vm.send_one("wog_commanders", "TownCommand", e)
    rich, poor = (0,)*6+(1000,), (9999,)*6+(999,)

    with vm.profile("wog_commanders", "wog_adventure_cave", "es_nightly_scouting"):
        for amount, percent in ((4, 5), (9, 20), (65535, 18), (2147483647, 20)):
            e = records["BattlePrepare"](stage=4, localAttacker=True, defender=-1, defendingPlayer=-1,
                                         bribe=percent)
            for i, unit in enumerate((2, 1, 2, 1, 2, 2, 2)):
                e.enemy[i].unit, e.enemy[i].count = unit, amount
            plan = vm.send_one("wog_commanders", "BattlePrepare", e)
            base, rest = divmod(amount * percent, 100)
            for slots in ((0, 2, 4, 5, 6), (1, 3)):
                extra = len(slots) * rest // 100
                assert [plan.take[i] for i in slots] == [base + (j < extra) for j in range(len(slots))]
        e.defender, e.defendingPlayer = 0, -1
        assert not any(vm.send_one("wog_commanders", "BattlePrepare", e).take)
        e.defender, e.defendingPlayer = -1, 0
        assert not any(vm.send_one("wog_commanders", "BattlePrepare", e).take)
        e.defendingPlayer, e.localAttacker = -1, False
        for stack in e.army:
            stack.unit, stack.count = 2, 2147483646
        e.army[4].unit, e.army[4].count = -1, 0
        plan = vm.send_one("wog_commanders", "BattlePrepare", e)
        assert not plan.prompt and sum(plan.take) == 2147483647
        e.stage, e.rival, e.lure = 5, 0, 20
        assert not any(vm.send_one("wog_commanders", "BattlePrepare", e).take)
        e.localAttacker = True
        plan = vm.send_one("wog_commanders", "BattlePrepare", e)
        assert not plan.prompt and sum(plan.take) == 2147483647 + 2 * 2147483647 // 5
        assert vm.order("BattleDeploy") == [("es_nightly_scouting", 310), ("wog_adventure_cave", 300),
                                            ("wog_commanders", 290)]
        for side, faction, level in itertools.product((0, 1), range(9), (0, 2, 3, 7, 63)):
            event = records["BattleDeploy"](stage=1, side=side, level=level, faction=faction)
            plan = vm.send_one("wog_commanders", "BattleDeploy", event)
            expected = (1, level+1) if faction == 1 else (2, (level+1)//4+1) if faction == 6 else (0, 0)
            assert (plan.support, plan.number) == expected
            assert plan.commanderHex == (88, 98)[side]
            event.blocked[plan.commanderHex] = 1
            event.limit = 1
            moved = vm.send_one("wog_commanders", "BattleDeploy", event)
            assert moved.commanderHex and moved.commanderHex != plan.commanderHex
            assert moved.number == min(plan.number, 1)
            event.surrounded = 1
            assert not vm.send_one("wog_commanders", "BattleDeploy", event).number

    # CO2 sees a choice from 186 before the town override from 27.
    # CO:X1 grants the experience without a single promotion roll.
    with vm.profile("wog_commanders 0", "wog_map_rules 128", "wog_enhanced_commanders"):
        c = blank()
        c.status = 0
        for faction, choice, final, xp in ((0,-1,1,7500), (1,-1,0,5000),
                                            (1,0,0,7500), (0,1,1,5000), (0,9,0,7500)):
            with vm.draws():
                r = recruit(c, select=int(choice>=0), choice=choice, faction=faction,
                            town=1-faction, enhanced=1, funds=rich, mapRules=128)
            assert (r.action, r.offer.operation, r.offer.faction, r.offer.experience) == (3,1,final,xp)
            original = choice if 0 <= choice < 9 else faction
            assert r.offer.abilities == 1 << (5,7)[original]
        # A map can leave the rule out of its final selection. A revival
        # keeps the saved Commander and cannot replace its experience.
        assert not recruit(c,funds=rich,mapRules=0).offer.experience
        c.status, c.experience = 2, 170
        r = recruit(c,funds=rich,mapRules=128)
        assert r.offer.operation == 2 and not r.offer.experience
        for level in (0,1,2,9,10,19,20,29,30,74):
            c.level = level
            price = 50 * (level**2 + level%2)
            guild = min(level//10,3)
            payment = (0,)*6+(price,)
            r = recruit(c,funds=payment,mage=guild,bonus=64)
            assert (r.offer.operation,r.offer.abilities,r.payment.change[6]) == (2,64,-price)
            assert r.offer.prompt.count == 1 + (price > 0) and r.offer.prompt.pictures[0].number == 174
            if price:
                r = recruit(c,funds=(0,)*6+(price-1,),mage=guild)
                assert not r.offer.operation and not any(r.payment.change) and b"not have enough" in r.offer.prompt.text
            if guild:
                r = recruit(c,funds=payment,mage=guild-1)
                assert not r.offer.operation and not any(r.payment.change) and r.offer.prompt.pictures[0].kind == 21

    # Slava's Ring of Power (155). "game bug fixes extended.dll" skips the
    # bonus of the first level (0x76949E) and limits the ring's own bonus to
    # lower levels than the second (0x7695A0).
    with vm.profile("wog_commanders"):
        for level, attack in enumerate((5+5, 5+5, 5+5, 5+9)):
            c = blank()
            c.faction, c.equipment[0], c.skills[0] = 1, 155, level
            r = vm.send("CommanderStats", records["CommanderStats"](npc=c))
            assert r.attack == attack and r.casts == 2, level

    with vm.profile(*modules, "wogify"):
        flags = vm.send("CommanderRules", limit=4)
        assert flags.enhanced and flags.starts and flags.choose
        for faction, power in enumerate((5, 7, 4, 14, 1, 3, 8, 12, 0)):
            e = records["CommanderRules"](faction=faction)
            assert vm.send("CommanderRules", e, limit=4).initialAbilities == 1 << power
        for i,k in enumerate(code):
            e = records["AdventureUse"]()
            e.offer.visit.object = 113
            e.offer.lesson.kind, e.offer.lesson.topic = 2, i
            e.companion.limit = 4
            module = "wog_commander_witch_huts"
            assert not vm.send_one(module, "AdventureUse", e).mode
            e.companion.status = 1
            r = vm.send_one(module, "AdventureUse", e)
            assert r.mode == 3 and r.pick == r.options[0].id
            change = r.options[0].change
            if 100 <= k <= 105:
                assert change.training == 1 and change.trait == k-100
                e.companion.lessons = 1 << i
            else:
                assert change.training == 2 and 1 << change.trait == k
                e.companion.abilities = k
            assert not vm.send_one(module, "AdventureUse", e).mode
            preview = records["AdventureQuery"](purpose=1,hint=b"Witch Hut")
            preview.offer, preview.companion = e.offer, e.companion
            assert not vm.send_one(module,"AdventureQuery",preview).handled
            preview.offer.used = True
            assert vm.send_one(module,"AdventureQuery",preview).hint.startswith(b"Witch Hut / (Commander: ")
        for j in range(9):
            c = blank()
            c.status = 0
            r = recruit(c, select=1, human=1, choice=j, town=(j+1)%9, enhanced=1, funds=rich)
            assert (r.action,r.offer.operation,r.payment.change[6],r.offer.faction) == (3,1,-1000,j)
            r = recruit(c,select=1,human=1,town=j,funds=poor)
            assert not r.offer.operation and not any(r.payment.change)
            assert r.offer.prompt.pictures[0].number == 1000 and b"not have enough gold" in r.offer.prompt.text
            # WoG 27 line 214 gives the class of the town, unless WoG 186 is on.
            # Its answer "Automatically" keeps the hero's own class.
            for select, choice, expected in ((0,-1,(j+1)%9), (1,-1,j), (1,9,j)):
                r = recruit(c, select=select, choice=choice, faction=j, town=(j+1)%9, enhanced=1, funds=rich)
                assert (r.offer.operation, r.offer.faction) == (1, expected)
            r = recruit(c, select=1, human=1, choice=j, town=(j+1)%9, enhanced=1, funds=rich)
            assert r.offer.abilities == 1 << (5,7,4,14,1,3,8,12,0)[j]
            n = blank()
            n.faction, n.abilities = r.offer.faction, r.offer.abilities
            n.equipment[0] = 146
            fight = records["BattleResult"](stage=4, subject=0, npc=n, survived=True)
            reward = vm.send_one("wog_commanders", "BattleResult", fight)
            assert reward.commander == 1 and list(reward.credit) == [1,0,0,0,0,0]
            fight.npc.battles[0] = 10000
            assert not any(vm.send_one("wog_commanders", "BattleResult", fight).credit)
            fight.survived = False
            loss = vm.send_one("wog_commanders", "BattleResult", fight)
            assert loss.commander == 3 and not any(loss.credit)
            fallen = records["Commander"].from_buffer_copy(n)
            fallen.status = 2
            revival = records["AdventureUse"]()
            revival.offer.visit.object = 80
            revival.companion.status, revival.companion.faction = 2, fallen.faction
            with vm.draws():
                r = vm.send_one("wog_commander_sanctuary","AdventureUse",revival)
            assert r.mode == 3 and r.pick == 1 and r.options[0].change.training == 4
            assert not any(r.options[0].change.payment.change)
            revival.offer.visit.human = True
            for roll in (0, 1):
                for stock in (0, 1, 2, 3):
                    revival.offer.visit.wallet.resources[4+roll] = stock
                    with vm.draws(roll) as ranges:
                        r = vm.send_one("wog_commander_sanctuary","AdventureUse",revival)
                    assert ranges == [(0,1)]
                    yes, no = r.options
                    assert (r.mode, r.pictures[1].kind, r.pictures[1].id) == (4, 4+roll, 2)
                    assert yes.change.training == 4 and yes.after and no.denied
                    assert not no.change.training and not any(no.change.payment.change)
                    assert list(yes.change.payment.change) == [
                        -2 if i == 4+roll and stock >= 2 else 0 for i in range(8)]
            fight.npc.equipment[1] = 149
            saved = vm.send_one("wog_commanders", "BattleResult", fight)
            assert saved.commander == 2 and not any(saved.credit)
            fight.stage = 3
            assert not any(bytes(vm.send_one("wog_commanders", "BattleResult", fight)))
        for x in range(cases):
            n = blank()
            n.level, n.faction = rng.randrange(75), rng.randrange(9)
            n.skills[:] = [rng.randrange(6) for _ in range(6)]
            n.resistanceRank = rng.randrange(6)
            e = records["CommanderStats"](npc=n, enhanced=1)
            r = vm.send("CommanderStats", e, spell=-1, additional=-1)
            # Option 51 replaces the table of the skills (OnGameEnter, 7771384).
            better = ((4,10,18,30,50),(8,20,36,60,100),(20,50,90,140,200),(20,50,90,140,200))
            expected = [5,5,40+20*n.level,12+4*n.level]
            for j,row in enumerate(better):
                if n.skills[j]:
                    gain = row[n.skills[j]-1]
                    expected[j] += gain if j<2 else expected[j]*gain//100
            assert [r.attack,r.defense,r.hp,r.high] == expected
            assert r.casts == 1+n.skills[4] and r.resistance == 5+(0,10,20,40,65,90)[n.resistanceRank]
            assert r.displayPower == 1+(0,2,5,10,20,40)[n.skills[4]]
            if n.faction == 4:
                assert r.power == max(1, r.displayPower//4)
            if n.faction == 8:
                # The setup patch at 27:313 is off. Line 106 draws the summon only on its turn.
                assert r.spell == 58
            if x % 5 == 0:
                stone = 7+x%4
                e = records["AdventureUse"]()
                e.offer.visit.object, e.offer.visit.subtype = 101, stone
                e.companion.status, e.companion.limit, e.companion.enhanced = 1, 4, True
                assert not vm.send_one("wog_commanders", "AdventureUse", e).mode
                r = vm.send_one("wog_enhanced_commanders", "AdventureUse", e)
                grant = r.options[0].change
                assert r.mode == 3 and grant.mark == 8 and r.text
                assert grant.training == (2 if stone == 7 else 1)
                assert grant.trait in (range(15), (0, 3), (1, 2), (4, 5))[stone-7]
                e.companion.skills[:] = [5] * 6
                e.companion.abilities = 32767
                with vm.draws():
                    r = vm.send_one("wog_enhanced_commanders", "AdventureUse", e)
                assert r.mode == 3 and r.options[0].change.mark == 8 and not r.options[0].change.training
        for limit in [4,6]:
            for hero_class in range(18):
                c = blank()
                c.faction = hero_class//2
                with vm.draws():
                    award = progress(c, limit=limit, archetype=hero_class, earned=2147483647)
                assert award.action == 1 and award.remaining and award.experience == 2147483647
                c.experience = award.experience
                for level in range(1,75):
                    r = progress(c, phase=1, limit=limit, archetype=hero_class)
                    assert r.action == 3 and r.remaining == (level<74)
                    assert r.resistance == (r.learn == 4)
                    c.level += 1
                    if r.learn >= 6:
                        bit = 1 << (r.learn-6)
                        assert not c.abilities & bit
                        c.abilities |= bit
                    elif r.learn >= 0:
                        assert c.skills[r.learn] < 5
                        c.skills[r.learn] += 1
                    c.resistanceRank += r.resistance
                    assert sum(x != 0 for x in c.skills) <= limit
                    assert c.resistanceRank == c.skills[4]
                assert not progress(c, phase=1, limit=limit, archetype=hero_class).action
                assert sum(c.skills) == 5*limit
                assert c.abilities.bit_count() == limit*(limit-1)//2
    with vm.profile(*reversed(modules)):
        c = blank()
        c.faction = 2
        e = records["CommanderStats"](npc=c, enhanced=1)
        assert vm.send("CommanderStats",e,spell=-1,additional=-1).spell == 48
        e.npc.faction = 8
        assert vm.send("CommanderStats",e,spell=-1,additional=-1).spell == 58
    with vm.profile("wog_commanders"):
        for stone,gain in enumerate((1,2,2,1)):
            e = records["AdventureUse"]()
            e.offer.visit.object, e.offer.visit.subtype = 101, 7+stone
            e.companion.status = 1
            for prior in (0, 99999, 100000):
                e.companion.stones[stone] = prior
                r = vm.send_one("wog_commanders", "AdventureUse", e)
                grant = r.options[0].change
                assert (r.mode, grant.mark, grant.training, grant.trait) == (3, 7, 3, stone)
                assert (r.badge, grant.points) == ((25, 1, 7, 31)[stone], min(gain, 100000-prior))
            for status in (0, 2, 3):
                e.companion.status = status
                e.offer.visit.human = False
                assert not vm.send_one("wog_commanders","AdventureUse",e).mode
                e.offer.visit.human = True
                r = vm.send_one("wog_commanders","AdventureUse",e)
                assert r.mode == (4 if status else 0)
                assert not r.options[0].change.training and not any(r.options[0].change.payment.change)
        # A custom stat adjustment still expires at the next level check.
        # Old TrainerX offsets are migrated by the native save reader.
        c = blank()
        c.faction,c.level,c.experience = 7,8,12750
        c.healthOffset,c.damageOffset = -120,-32
        c.skills[2],c.equipment[5] = 1,155
        r = vm.send("CommanderStats",records["CommanderStats"](npc=c))
        assert (r.hp,r.low,r.high) == (100,7,15)
        award = progress(c)
        assert award.action == 1 and award.refresh and award.experience == 12750 and not award.remaining
        c.healthOffset = c.damageOffset = 0
        r = vm.send("CommanderStats",records["CommanderStats"](npc=c))
        assert (r.hp,r.low,r.high) == (250,27,55)
        # Natural promotion increments each rank independently.
        c = blank()
        c.experience = 1000
        for rank in (1, 5):
            c.resistanceRank = rank
            with vm.draws():
                r = progress(c, phase=2, human=1, choice=4)
            assert r.action == 3 and r.learn == 4 and r.resistance == (rank < 5)
            assert not r.remaining
        # A person sees every skill and then every ability, six at most.
        c = blank()
        c.skills[:] = [4,4,4,4,0,0]
        for xp in (3200, 4599, 4600, 5000):
            c.experience = xp
            with vm.draws():
                r = progress(c, phase=1, human=1)
            assert r.action == 2 and r.automatic == (xp >= 4600)
            assert (r.offers,list(r.options)) == (6,[0,1,2,3,6,7])
        # Replacing 85 starting experience with 60 subtracts 37 from a
        # Paladin's 127. The discarded half point rounds toward zero.
        c.faction,c.experience = 0,127
        assert progress(c, earned=-25).experience == 90
        # The Soul Eater has 117 points when CO:X0 sets the old hero XP
        # to 60000. Retreat leaves the hero at 78 points.
        c.faction,c.experience = 4,117
        assert progress(c, earned=78-60000).experience == 0
        for points, total in ((14316557,21474835),(14316558,21474837)):
            paladin = blank()
            paladin.level = 74
            assert progress(paladin, earned=points).experience == total
        # A Brute sells the bodies with the first experience after a battle.
        c.faction,c.spoils = 5,1
        r = progress(c, earned=501)
        assert r.gold == 250 and r.consume
        # The old signed multiplication overflowed at 42,949,673.
        c.level = 74
        for xp, gold in ((78-60000,0),(-1,0),(0,0),(42949672,21474836),
                         (42949673,21474836),(85899347,42949673),(2147483647,1073741823)):
            r = progress(c, earned=xp)
            assert r.gold == gold and r.consume
        c.faction = 4
        r = progress(c, earned=501)
        assert not r.gold and not r.consume
    with vm.profile("wog_commanders", "advanced_classes"):
        # A General facing Wraiths has CO:S4/3 but no CO:S6 grant.
        c = blank()
        c.skills[4] = 3
        r = vm.send("CommanderStats",records["CommanderStats"](npc=c))
        assert (r.casts,r.resistance) == (4,5)
        # ResetNPC grants 150% before the instructions disable the
        # Paladin's bonus. Future awards use the new rate, even for AI.
        for faction in (0, 1):
            c = blank()
            c.faction = faction
            for initial in (True, False):
                r = progress(c, initial=initial, earned=63)
                assert r.experience == c.experience + (94 if initial and faction == 0 else 63)
                c.experience = r.experience


def daily_relics(vm):
    def gifts(e):
        return vm.send_one("engine_relics", "Turn", e)

    def blessing(e):
        return vm.send_one("engine_turns", "Turn", e)

    day = records["Turn"](phase=0, day=1, weekday=1, player=-1)
    morning = records["Turn"](phase=1, day=1, weekday=1, player=0)
    bag = morning.hero.inventory
    bag.body[:] = [-1]*19
    bag.pack[:] = [-1]*64
    with vm.profile():
        assert not blessing(day).walk
        day.relics[2] = 1
        plan = blessing(day)
        assert plan.walk == schema.turnWalk.names.split().index("actors")
        assert plan.actors.scope == schema.turnScope.names.split().index("all")
        assert plan.actors.count == 1 and not plan.actors.passes[0].towns
        day.afterActors = 1
        assert not blessing(day).walk
        day.afterActors,day.weekday = 0,2
        assert not blessing(day).walk
        day.weekday = 1
        actor = records["TurnActor"](player=5)
        for stack in actor.army: stack.unit = -1
        for i in [1,3,6]:
            actor.army[i].unit, actor.army[i].count = (0 if i<=3 else 3), 9
        actor.hero.inventory.pack[0] = 143
        assert not vm.send_one("engine_turns","TurnActor",actor).action
        actor.hero.inventory.body[12] = 143
        for roll,slot in enumerate((1,3,6)):
            with vm.draws(roll) as ranges:
                r = vm.send_one("engine_turns","TurnActor",actor)
            assert ranges == [(0,2)] and r.slot == slot and schema.actorAction.names.split()[r.action]=="bless"

        assert gifts(morning).walk == schema.turnWalk.names.split().index("heroes")
        morning.subject = 1
        # The first worn wand determines both targets. A second wand
        # and a scroll outside that pair do not consume a third roll.
        bag.body[9],bag.body[18],bag.body[0],bag.body[2],bag.body[12] = 141,141,23,54,1
        with vm.draws(): assert not gifts(morning).equip.item
        morning.relics[0] = 1
        for roll,expected in [(0,36),(1,124),(24,21),(25,19),(34,19),(35,36),(4095,36)]:
            with vm.draws(roll) as ranges: r=gifts(morning)
            assert ranges==[(0,4095)] and (r.equip.slot,r.equip.item,r.step)==(0,expected,2)
        morning.step = 2
        with vm.draws(41) as ranges: r=gifts(morning)
        assert ranges==[(0,4095)] and (r.equip.slot,r.equip.item,r.step)==(2,102,0)
        morning.step=0
        # Each pair has different weights. Check both ends of all nine tables.
        pairs = [(9,0,35,36,19),(9,2,44,33,102),(10,3,33,128,7),(10,4,31,34,13),
                 (11,6,27,94,67),(11,7,27,94,67),(12,5,17,31,25),(12,8,17,90,59),
                 (18,1,25,72,68),(18,12,87,127,114)]
        for slot,target,size,low,high in pairs:
            bag.body[:] = [-1]*19
            bag.body[slot],bag.body[target] = 141,129
            with vm.draws(): assert not gifts(morning).equip.item
            bag.body[target] = 1
            for die,item in [(0,low),(size-1,high),(size,low)]:
                with vm.draws(die) as ranges: r=gifts(morning)
                assert ranges==[(0,4095)] and (r.equip.slot,r.equip.item)==(target,item)
        for slot in (0,6):
            morning.army[slot].unit,morning.army[slot].count = 151,3
        for old,credit in [(-3,3),(-1,1),(0,1),(100,1)]:
            morning.wallet.resources[5] = old
            with vm.draws(): r = gifts(morning)
            assert r.payment.change[5]==credit and r.step==1 and not r.equip.item
        morning.wallet.resources[5] = 2147483647
        with vm.draws(0): r=gifts(morning)
        assert not r.payment.change[5] and r.equip.item==127
    with vm.profile("advanced_classes"):
        assert not blessing(day).walk
        morning.wallet.resources[5] = 3
        with vm.draws(): r=gifts(morning)
        assert r.payment.change[5]==1 and not r.step and not r.equip.item


def gear(vm, ref, rng, cases):
    daily_relics(vm)
    enhanced, boost = "wog_enhanced_artifacts", "wog_artifact_boost"
    equip = ref.script(enhanced)
    slots, masks = [list(map(int, row.split("/"))) for row in
                    re.findall(r"!!VR\((?:artSlots|skillBitSet)\[0\]\):C([\d/]+);", equip)]
    limits = [2147483647] + list(map(int, re.findall(
        r"!!VR\(unitLimit\)&\(diff\)[>=]+[1-4]:S(\d+);", ref.script(boost))))
    assert len(limits) == 5
    with vm.profile(enhanced, boost, "wog_commander_gear"):
        for i in range(16):
            e = records["Equipment"](phase=i//4%2, temporary=i//8, assigned=7, loan=-2)
            e.skills[7] = i%4
            r = vm.send_one("wog_commander_gear", "Equipment", e)
            # None, lend, teach permanently, release the recorded rank.
            assert r.rank == (0 if e.temporary else (0, 3, 3, 0, 1, 1, 2, 0)[i])
            assert not r.rank or r.skill == 7
        for loan in (-1, 6, 7):
            e = records["Equipment"](phase=0, assigned=7, loan=loan)
            e.skills[7] = 2
            r = vm.send_one("wog_commander_gear", "Equipment", e)
            assert r.rank == (3 if loan == 7 else 0)
        for i in range(28):
            e = records["GearRoll"](warfare=i%2)
            e.available[:] = [j<=i for j in range(28)]
            choices = [j for j in range(i+1) if not (e.warfare and j in (10,20,27))]
            size, n = len(choices), min(len(choices),10)
            draws = [rng.randrange(k,size) for k in range(size)] if size>1 else []
            for k, other in enumerate(draws):
                choices[k], choices[other] = choices[other], choices[k]
            values = [rng.randint(1,5) for _ in range(n)]
            with vm.draws(*draws,*values) as ranges:
                r = vm.send("GearRoll", e)
            assert ranges[len(draws):] == [(1,5)]*n
            assert list(r.lessons[:n]) == choices[::-1][:n] and list(r.values[:n]) == values
            assert list(r.slots[:n]) == slots[:n] and list(r.mask[:n]) == masks[:n]
        for item in range(146,156):
            text = vm.send("GearText",records["GearText"](item=item,value=4,skill=b"First Aid")).text.decode()
            assert text.startswith("{artifact %d}\n\nGives hero " % item) and "4" in text and "First Aid" in text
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
        def dispatch(e):
            return vm.send_one(boost, "Turn", e)

        def activate(e, index):
            # One request per dialog or commit. Follow only the responses
            # belonging to this effect. A refusal advances to the next one.
            e.step, e.reply = index, 0
            first = result = dispatch(e)
            while result.prompt.kind and result.step % 16 == index:
                e.step, e.reply = result.step, 1
                result = dispatch(e)
            return first.prompt, result

        def wearer(*items, human=True):
            e = records["Turn"](phase=1, day=8, weekday=1, player=0, subject=1, interactive=human)
            e.hero.name, e.hero.inspected, e.hero.placed = b"Rion", 1, 1
            e.hero.inventory.body[:] = list(items) + [-1]*(19-len(items))
            e.hero.inventory.pack[:] = [-1]*64
            e.hero.room[:] = [99]*4
            for slot in e.army: slot.unit = -1
            return e

        e = records["Turn"](phase=1, day=1, weekday=1, player=0)
        assert not dispatch(e).walk
        e.day = 8
        assert dispatch(e).walk == schema.turnWalk.names.split().index("inventories")
        e.weekday = 2
        assert not dispatch(e).walk
        assert vm.send("Scenario", portrait=-1, maxHeroes=8, maxSkills=8).speciesTraining

        for copies, surcoat, wisdom, defense in [(1,0,0,9), (2,0,0,9), (1,1,0,0), (1,0,1,10), (1,0,0,255)]:
            e = wearer(*([92,93]*copies + [58]*surcoat))
            e.hero.raw[1], e.hero.skills[7] = defense, wisdom
            prompt, result = activate(e, 1)
            assert result.join.individual and prompt.wide
            qty = copies * (1+surcoat)
            for item, (bonus, singular, plural, reason) in enumerate((
                    (defense==10, b"a Mighty Gorgon joins", b"some Mighty Gorgons join", b"devotion to Defense"),
                    (wisdom==1, b"an Archmage joins", b"some Archmages join", b"devotion to Wisdom"))):
                count = qty * (1+bonus)
                assert result.join.amounts[item] == count
                assert (singular if count == 1 else plural) in prompt.text
                assert (reason in prompt.text) == bonus
        for j in range(cases):
            human, factor = j%3>0, 1+j%2
            coat = [58]*(factor-1)
            difficulty, defense, wisdom = rng.randrange(5), rng.randrange(100), rng.randrange(4)
            copies = {item: rng.randrange(3) for item in [65,67,92,93]}
            e = wearer(*(coat + [92]*copies[92] + [93]*copies[93]), human=human)
            e.hero.raw[1], e.hero.skills[7] = defense, wisdom
            e.hero.inventory.switches = 256*(j%5==0)
            n = rng.randrange(1,100000)
            e.army[0].unit,e.army[0].count = 0,n
            prompt, result = activate(e, 1)
            gorgons = (1+defense//10)*copies[92]*factor*(not (e.hero.inventory.switches and human))
            mages = (1+wisdom)*copies[93]*factor
            gifts = [(unit, count) for unit, count in ((103,gorgons),(35,mages)) if count]
            assert list(zip(result.join.units, result.join.amounts))[:result.join.count] == gifts
            assert bool(result.join.individual) == bool(gifts)
            assert [(x.kind,x.number) for x in prompt.pictures[:prompt.count]] == (
                [(21,count*65536+unit) for unit,count in gifts] + [(8,58)]*(factor==2 and bool(gifts)) if human else [])
            assert (b"devotion to Wisdom" in prompt.text) == (human and mages>0 and wisdom>0)
            assert (b"devotion to Defense" in prompt.text) == (human and gorgons>0 and defense>=10)
            assert (b"an Archmage joins" in prompt.text) == (human and mages==1)
            assert (b"a Mighty Gorgon joins" in prompt.text) == (human and gorgons==1)

            e = wearer(*(coat + [65]*copies[65]))
            e.army[0].unit, e.army[0].count, e.difficulty = 0, n, difficulty
            limit = limits[difficulty]
            prompt, result = activate(e, 5)
            assert result.payment.change[6] == min(limit*100,n*15*factor)*copies[65]
            assert (b"%d gold" % (15*factor*copies[65]) in prompt.text) == (copies[65]>0)
            e = wearer(*(coat + [67]*copies[67]), human=human)
            e.army[0].unit, e.army[0].count, e.difficulty = 0,n,difficulty
            e.army[1].unit, e.army[1].count = 1,2147483646
            prompt,result = activate(e, 13)
            traded = bool(copies[67] and human)
            assert (prompt.kind==2) == traded and result.army[0].count == (min(limit,n)*factor if traded else 0)
            assert result.army[1].count == int(traded)
            assert bool(result.use.gain)==traded
            if traded:
                assert result.use.gain==4 and result.use.slot==len(coat) and not result.use.packed
                e.step,e.reply = 13+16,0
                declined = dispatch(e)
                assert declined.prompt.kind==1 and declined.step==14 and not declined.use.gain
            e = wearer(*(coat + [65]*copies[65] + [67]*copies[67]))
            e.step = 2
            assert (dispatch(e).step==3) == (factor==2 and copies[65]+copies[67]>0)
            e = wearer(56)
            p = activate(e,3)[1].hero.prize
            assert (p.kind,p.id)==(1,56) and not activate(e,4)[1].hero.experience
            e.hero.inventory.pack[63] = 56
            assert not activate(e,3)[1].hero.prize.kind
            e.hero.inventory.pack[:] = [5]*64
            assert not activate(e,3)[1].hero.prize.kind

            # Unknown holy spells are drawn first. Wisdom only decides if the hero can keep them.
            e = wearer(102)
            prompt, result = activate(e,8)
            assert not result.hero.prize.kind and b"no spell book" in prompt.text
            e.hero.inventory.body[1], e.hero.skills[7] = 0, wisdom
            for spell in (25,37,38,41,48): e.hero.spells[spell] = rng.randrange(2)
            unknown = [x for x in (25,37,38,41,48) if not e.hero.spells[x]]
            if unknown:
                pick = rng.randrange(len(unknown))
                with vm.draws(pick) as ranges: prompt, result = activate(e,8)
                assert ranges == [(0,len(unknown)-1)]
                known = wisdom >= {25:1,38:2,48:2}.get(unknown[pick],0)
                p = result.hero.prize
                assert (p.kind,p.id) == ((2,unknown[pick]) if known else (0,0))
                assert prompt.pictures[0].number == unknown[pick]
            else:
                prompt, result = activate(e,8)
                assert not result.hero.prize.kind and b"already has knowledge" in prompt.text
            e = wearer(105,101,*coat)
            for i,unit in enumerate((139,116,33,32,2,112,88)): e.army[i].unit,e.army[i].count = unit,1
            def replaced(index):
                return [x.unit if x.replace else -1 for x in activate(e,index)[1].army]
            assert replaced(7) == [-1,-1,-1,-1,3,127,89]
            assert replaced(12) == [143,117,117 if j%2 else 116,116 if j%2 else 33,-1,-1,-1]

            # The djinn offers what the creature lacks and tosses a coin for both.
            e.hero.inventory.body[3] = 126
            e.hero.attributes[:] = [98304]*7
            assert not activate(e,14)[1].hero.prize.kind
            e.hero.attributes[1],e.hero.attributes[4] = 32768,0
            with vm.draws(0) as ranges: p = activate(e,14)[1].hero.prize
            assert ranges == [(0,1)] and (p.id,p.kind) == (116,8)
            with vm.draws(1,0) as ranges: p = activate(e,14)[1].hero.prize
            assert ranges == [(0,1),(0,1)] and (p.id,p.kind) == (2,7)
            e = wearer(57)
            e.hero.full = j%2
            for i in range(4): e.hero.skills[14+i] = i
            choices = [15,16] if e.hero.full else [14,15,16]
            with vm.draws(len(choices)) as ranges: prompt, result = activate(e,10)
            assert ranges == [(1,len(choices))] and prompt.pictures[0].number == 16*3+3+2
            assert result.hero.prize.kind==3 and result.hero.prize.id==16
            e = wearer(16,*coat)
            p = activate(e,15)[1].hero.prize
            assert p.kind==6 and p.amount==30*factor
        relics = [(56,56),(55,62),(54,58),(7,14),(13,16),(25,22),(19,24)]
        assert re.findall(r"WOG_71_UpgradeMonsterWithArtifact\)[^:]*:Pi/\((\w+)\)",equip) == [
            "ART_DEAD_MANS_BOOTS","ART_VAMPIRES_COWL","ART_AMULET_OF_THE_UNDERTAKER","ART_CENTAUR_AXE",
            "ART_SHIELD_OF_THE_DWARVEN_LORDS","ART_BREASTPLATE_OF_PETRIFIED_WOOD","ART_HELM_OF_THE_ALABASTER_UNICORN"]
        def weekly(e):
            return vm.send_one(enhanced, "Turn", e)

        e = records["Turn"](phase=1, day=1, weekday=1, player=0)
        assert not weekly(e).walk
        e.day, e.week = 8, 2
        assert weekly(e).walk == 1
        e.weekday = 2
        assert not weekly(e).walk
        garb = [(25,1),(23,2),(17,4),(15,8)]
        for bits in range(256):
            for human, off in itertools.product(range(2), repeat=2):
                worn = [bits>>i&1 for i in range(7)]
                e = records["Turn"](phase=1, day=8, weekday=1, week=2, subject=1, interactive=human)
                e.hero.name, e.hero.female = b"Gem", off
                gear = e.hero.inventory
                gear.switches = off << 6
                gear.body[:] = [-1] * 19
                for i, (item, unit) in enumerate(relics):
                    if worn[i]:
                        gear.body[i] = item
                    e.army[i].unit, e.army[i].count = unit, (i+1)%7
                if bits >> 7:
                    gear.body[7] = 130
                for i,(item,unit) in enumerate(relics[:6]):
                    if not (worn[i] or (i<3 and bits>>7)) or (i==0 and off):
                        continue
                    if human:
                        r = weekly(e)
                        name = "%s %d" % ("unit" if unit==56 else "units",unit)
                        text = "The %s in Gem's army have been augmented by the power of %s {artifact %d}." % (
                            name,"her" if off else "his",item)
                        assert r.prompt.kind == 1 and r.prompt.count == 1 and r.prompt.text.decode() == text
                        assert (r.prompt.pictures[0].kind, r.prompt.pictures[0].number) == (8, item)
                        assert r.step and not any(edit.replace for edit in r.army)
                        e.step, e.reply = r.step, 1
                    r = weekly(e)
                    assert not r.prompt.kind and r.step
                    assert [(j, edit.unit) for j, edit in enumerate(r.army) if edit.replace] == [(i, unit+1)]
                    assert not r.army[i].upgrade and not r.army[i].count
                    e.army[i].unit, e.step, e.reply = unit+1, r.step, 1
                r = weekly(e)
                full = all(worn[3:])
                if full and human:
                    assert r.prompt.text and r.prompt.kind == 1 and r.prompt.count == 4 and not r.join.count
                    assert [(p.kind, p.number) for p in r.prompt.pictures[:4]] == [
                        (21, unit+65536*count) for unit, count in garb]
                    e.step, e.reply = r.step, 1
                    r = weekly(e)
                assert not r.step and not r.prompt.kind and not any(edit.replace for edit in r.army)
                assert r.join.count == (4 if full else 0) and bool(r.join.leaveGuards) == full
                assert list(zip(r.join.units, r.join.amounts))[:r.join.count] == (garb if full else [])

        # Re-read both the physical item and every matching stack after the notice.
        e = records["Turn"](phase=1, day=8, weekday=1, subject=1, interactive=1)
        e.hero.inventory.body[4] = 7
        for slot in (1, 4):
            e.army[slot].unit, e.army[slot].count = 14, 1
        e.step, e.reply = weekly(e).step, 1
        assert [i for i, edit in enumerate(weekly(e).army) if edit.replace] == [1, 4]
        e.hero.inventory.body[4] = -1
        assert not any(edit.replace for edit in weekly(e).army)
        for item in (55,56):
            for off in range(2):
                e = artifact_click(item, right=1, slot=8, description=b"Old boots")
                e.artifact.switches = off << 6
                r = vm.send_one("wog_enhanced_artifacts", "HeroCommand", e)
                assert r.mask == (64 if item == 56 else 0)
                assert r.disable == (item == 56 and not off)
                states = ("{disabled}","{enabled}") if off else ("{enabled}","{disabled}")
                assert r.prompt.decode() == ("" if item==55 else "Old boots\n\nWeekly upgrade status: %s\n\n"
                    "Do you wish to change the status to %s?" % states)


def henchmen_options(vm, ref, rng):
    """Window 168 of "enhanced henchmen config.erm"."""
    pane = Pane(vm, "henchmen")
    names = [ref.say(f"Diff_Mod.Hench_Option_{i}") for i in range(9)]
    # The numbers from 33 on, and from 81 on as the file holds them.
    pane.values[33:42] = pane.values[81:90] = [6, 4, 5, 10, 1, 100, 1, 0, 0]
    numbers = [6, 4, 5, 10, 1, 100]
    flags = [1, 0, 0]

    def fresh():
        assert [pane[70+i, "text"] for i in range(6)] == [
            f"{n:,}{'%' * (i in (2, 5))}".replace(",", " ").encode() for i, n in enumerate(numbers)]
        assert [pane[10+i, "frame"] for i in range(3)] == flags and pane.values[33:42] == numbers + flags
    pane.do("open")
    assert pane[13, "text"] == ref.say("Diff_Mod.Hench_Dlg_Title")
    assert [pane[item, "text"] for item in (50, 51, 52, 53, 54, 55, 30, 31, 32)] == names
    assert [pane[item, "hint"] for item in (70, 71, 72, 73, 74, 75, 10, 11, 12)] == names
    assert [pane[item, "hint"] for item in (30, 31, 32)] == names[6:]
    assert all((item, "hint") not in pane.items for item in (76, 77, 78))
    fresh()
    for i, limit in enumerate((1000, 1000, 100, 1000, 1000, 1000)):     # lines 108 to 120
        for line, value in (("55", 55), ("99999", limit), ("-3", 0), ("x", 0), ("7 or 8", 7)):
            pane.do("press", 70+i)
            assert pane.kind == "line" and pane.box.text == ref.say(f"Diff_Mod.Hench_Option_{i}_Title", exp=numbers[i])
            assert pane.box.title == ref.say(f"Diff_Mod.Hench_Option_{i}_Legend")
            pane.do("answer", line=line.encode(), reply=5)
            numbers[i] = value
            fresh()
    for _ in range(40):     # lines 122 to 145
        item = rng.randrange(3)
        pane.do("press", 10+item)
        if item == 0:
            flags[0] ^= 1
            flags[1] &= flags[0]
        elif item == 1:
            flags[1] = int(not flags[1] and flags[0])
        else:
            flags[2] ^= 1
        fresh()
    for item, text in [(50+i, i) for i in range(6)] + [(70+i, i) for i in range(6)] + [
            (10+i, 6+i) for i in range(3)] + [(30+i, 6+i) for i in range(3)]:
        assert shown(pane.do("right", item).box, "popup", ref.say(f"Diff_Mod.Hench_Option_{text}_Info")) == []
    kept = list(pane.values)
    assert pane.do("release", 30721).close == "cancel" and pane.values[33:42] == [6, 4, 5, 10, 1, 100, 1, 0, 0]
    pane.values = kept
    assert pane.do("release", 30722).close == "accept" and pane.values[81:90] == numbers + flags


def henchmen(vm, ref, rng, cases):
    # Dialog 44 checks option 49 before the Enhanced Henchmen presence flag.
    for modules, warning in [
            ((), "Hench_Option_Off"), (("wog_henchmen",), "Hench_Missing_Mod"),
            (("enhanced_henchmen",), None), (("wog_henchmen", "enhanced_henchmen"), None)]:
        with vm.profile("difficulty_guards", "difficulty_henchmen", *modules):
            pane = Pane(vm, "guards").do("press", 82)
            assert pane.sound
            if warning:
                assert shown(pane.box, "popup", ref.say("Diff_Mod." + warning)) == []
            else:
                assert (pane.kind, pane.next) == ("window", "henchmen")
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
                henchmen_options(vm, ref, rng)
            for j in range(cases):
                n = records["Henchman"](unit=1, status=2, experience=rng.randrange(5000), banner=-1)
                e = records["HenchStats"](settings=s,npc=n,day=rng.randint(1,500),level=rng.randint(1,75),
                    spells=3,power=28,knowledge=61,attack=12,defense=14,speed=6,low=11,high=24,
                    health=42,fight=rng.randrange(20000),ai=0,gold=450,human=j%2)
                r = vm.send("HenchStats",e)
                assert r.guards == 1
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
                a = records["HenchReward"](settings=s,npc=n,human=1,level=e.level,tier=0,alive=not death,gain=gain)
                add = rng.randint(lo,hi)
                if enhanced:
                    # Line 769 multiplies with "battleExpAIPct", which nothing sets.
                    assert "i^battleExpAIPct^ :100" in ref.script("enhanced_henchmen")
                    a.human = 0
                    with vm.draws(*([add-lo] if gain else [])) as ranges:
                        result = vm.send("HenchReward",a,npc=n).npc
                    assert ranges == ([(0,4)] if gain else [])
                    assert s.ai == 100
                    assert result.experience == n.experience+(add+math.isqrt(gain)*5//100 if gain else 0)
                    assert result.stackXP == (min(8750,gain) if not death else 0)
                    # A computer hero without a henchman draws all the same.
                    a.npc.unit,a.npc.status,a.alive = -1,0,0
                    with vm.draws(*([3] if gain else [])) as ranges:
                        result = vm.send("HenchReward",a,npc=a.npc).npc
                        assert result.experience == n.experience+(9+math.isqrt(gain)*5//100 if gain else 0)
                    assert len(ranges) == bool(gain)
                    a.human,a.npc,a.alive = 1,n,not death
                    paid = not death and gain
                    with vm.draws(*([add-lo] if paid else [])) as ranges:
                        result = vm.send("HenchReward",a,npc=n).npc
                    assert ranges == ([(0,4)] if paid else [])
                    assert result.experience == n.experience+(add+math.isqrt(gain)*5//100 if paid else 0)
                    assert result.stackXP == (min(8750,gain) if not death else 0)
                    assert (result.status==3)==death
                else:
                    # Script line 511: only a player needs a living henchman.
                    a.human,a.npc.status = j%2,3 if death else 2
                    paid = not (death and a.human)
                    with vm.draws(*([add] if paid else [])) as ranges:
                        result = vm.send("HenchReward",a,npc=a.npc).npc
                    assert ranges == ([(lo,hi)] if paid else [])
                    assert result.experience == n.experience+(add if paid else 0)
                    assert result.status == a.npc.status
                info = r.info.decode("cp1252")
                assert f"{{Henchman level}} : {r.level}\n" in info and "DEAD" not in info
                assert f"{{Battle}} : {n.experience}  {{Bonus}} : {xp-n.experience}" in info
                assert f"{{Next Level}} : {rate-xp%rate}" in info
                assert f"Damage : {e.low+r.low}-{e.high+r.high}\n" in info
                assert r.hint.decode() == f"Henchman level: {r.level} (Ctrl+RMB for details)."
                assert (f"cost {r.price} gold") in r.revive.decode()
            old = records["Henchman"](unit=7,status=2,experience=123,banner=-1)
            e = records["HenchSelect"](settings=s,npc=old,human=1,slot=1)
            e.troops[1].unit,e.troops[1].count=3,1
            r = vm.send("HenchSelect",e,npc=old,remove=-1,give=-1)
            # The mod returns the old henchman, so the last creature can replace it.
            assert bool(r.slots[1])==enhanced and r.remove==(1 if enhanced else -1)
            e.empty = 1
            assert vm.send("HenchSelect",e,npc=old,remove=-1,give=-1).remove==1
            e.empty = 0
            e.troops[2].unit,e.troops[2].count=160,1
            r = vm.send("HenchSelect",e,npc=old,remove=-1,give=-1)
            assert not r.slots[2] and r.slots[1] and r.remove==1 and r.npc.unit==3
            assert (r.give,r.npc.experience) == ((7,123) if enhanced else (-1,0))
            e.troops[0].unit,e.troops[0].count,e.troops[0].fight=8,50,1000
            e.human,e.shots[1]=0,5
            assert vm.send("HenchSelect",e,npc=old,remove=-1,give=-1).npc.unit==3
            for i in range(7):
                e.troops[i].unit,e.troops[i].count,e.shots[i]=-1,0,0
            e.troops[2].unit,e.troops[2].count=160,1
            for i in range(21):
                e.field[i].unit=-1
            r = vm.send("HenchSelect",e,npc=old,remove=-1,give=-1).npc
            assert (r.unit,r.status,r.experience)==(-1,0,123)
            e.field[0].unit,e.field[0].fight=174,9000
            e.field[4].unit,e.field[4].fight=12,8000
            e.field[5].unit,e.field[5].shots,e.field[5].fight=2,12,115
            r = vm.send("HenchSelect",e,npc=old,remove=-1,give=-1).npc
            assert (r.unit,r.status,r.experience)==(2,2,123)
            # The random banner of a computer hero is drawn when it is handed over.
            e.hasBanner,e.npc.banner = 1,-1
            with vm.draws(*([7] if enhanced else [])) as ranges:
                r = vm.send("HenchSelect",e,npc=e.npc,remove=-1,give=-1)
            assert ranges == ([(0,8)] if enhanced else []) and r.banner == enhanced
            assert r.npc.banner == (7 if enhanced else -1)
            e.npc.banner = 3
            with vm.draws() as ranges:
                assert not vm.send("HenchSelect",e,npc=e.npc,remove=-1,give=-1).banner
            # The banner leaves with a dismissed henchman, also for good.
            e.human,e.slot,e.npc.stackXP = 1,-2,500
            r = vm.send("HenchSelect",e,npc=e.npc,remove=-1,give=-1)
            assert (r.npc.unit,r.npc.status,r.npc.experience,r.banner) == (-1,1,0,0)
            assert (r.npc.stackXP,r.npc.banner) == ((0,-1) if enhanced else (500,3))
            i = records["HenchStats"](settings=s,npc=records["Henchman"](unit=1,status=3,banner=5),
                                      day=1,level=1,fight=100,rank=4)
            info = vm.send("HenchStats",i).info.decode("cp1252")
            rank = advanced.drawn("{~r}Rank{~} : 4  {~r}Banner{~} : +Stack Experience\n").decode()
            assert (rank in info) == enhanced
            assert info.endswith("<<<<<<{DEAD}>>>>>>\n")
            t = vm.send("HenchTexts",records["HenchTexts"](settings=s))
            assert [bool(x.value) for x in t.effects] == [enhanced]*11
            assert t.dismiss==b"DISMISS HENCHMAN" and t.decline==b"NO THANKS"


def seeded(seed):
    """ERA 2.306 FastRand after SRand, checked against the original map draw stream."""
    mask = 0xffffffff

    def init():
        nonlocal seed
        seed = (seed + 0x9e3779b9) & mask
        word = (seed ^ seed >> 15) * 0x85ebca6b & mask
        word = (word ^ word >> 13) * 0xc2b2ae35 & mask
        return word ^ word >> 16

    def rotate(value, n):
        return ((value << n) | (value >> (32 - n))) & mask

    a, b, c, d = (init() for _ in range(4))

    def draw(low, high):
        nonlocal a, b, c, d
        if high <= low:
            return low
        size = high - low + 1
        limit = (1 << 32) // size * size
        for _ in range(100):
            word = rotate(5 * b & mask, 7) * 9 & mask
            t = b << 9 & mask
            c ^= a
            d ^= b
            b ^= c
            a ^= d
            c ^= t
            d = rotate(d, 11)
            if word < limit:
                break
        if size == 1 << 32:
            return word if word < 1 << 31 else word - (1 << 32)
        return low + word % size
    return draw


def slot_machines(vm, ref, rng):
    """One visit to the Palace of Dreams, script 67."""
    e = new_visit(33, human=rng.random() < 0.7, movement=rng.choice((299, 300, 301, 1500)), day=rng.randint(1, 300),
                  heroName=b"Ann", x=rng.randrange(144), y=rng.randrange(144), z=rng.randrange(2),
                  # Line 957 of the library: the number of the whole game is 11 to 55.
                  seed=rng.randint(11, 55), mithril=rng.randrange(2))
    e.week = (e.day-1)//7+1
    e.state[0] = visits = rng.randrange(5)
    e.wallet.resources[6] = gold = rng.choice((99, 100, 299, 5000, 50000))
    share = rng.choice((0.05, 0.3, 1))
    for i in range(171):
        e.prices[i] = -1 if rng.random() > share else rng.randrange(9000)
        e.rarity[i] = rng.choice((1, 2, 4, 8, 16))
    e.prices[8], e.rarity[8] = 500, 4
    # Blank IDs 161–170 and map bans are excluded independently of price.
    for i in range(171):
        e.banned[i] = e.prices[i] < 0 or (i >= 146 and rng.randrange(3) == 0)
    pool = [i for i in range(7, 161) if i not in (144, 145) and not e.banned[i] and e.rarity[i] > 1]
    answers = [rng.randrange(2), rng.random() < 0.9] + [True]*rng.choice((0, 1, 5, 120)) + [False]
    def sequence(visit, game):
        key = struct.pack("<7I", e.seed, e.x, e.y, e.z, e.week, visit, game)
        return seeded(zlib.crc32(key))
    told, funds, found = [], [0]*8, []
    say = lambda key, **values: told.append(ref.say(str(key), **values)) if e.human else None
    say(111002, Z1="Ann")
    movement, plays = e.movement, False
    if movement <= 300:         # line 101
        say(111003, Z1="Ann")
    else:
        movement -= 300
        say(111008)
        say(111009)
        if e.human:
            art, plays = answers[0] == 0, answers[1]
        elif gold >= 100:
            draw = sequence(visits + 1, 0)
            plays = draw(0, 1)
            if plays:
                art = bool(draw(0, 1))
        if plays and gold < 100:
            say(111010, Z1="Ann", V1=gold)
            plays = False
    if plays:
        visits += 1
        for game in range(1, 101):
            draw = sequence(visits, game)
            gold -= 100
            funds[6] -= 100
            if art:             # lines 270 to 303
                wheels = []
                for i in range(3):
                    for _ in range(2):
                        item = pool[draw(0, len(pool)-1)]
                        if e.rarity[item] != 16 or draw(0, 1) == 0:
                            break
                    wheels.append(item)
                odds = min(8, max(4, 8-len(pool)//100))
            else:               # lines 202 to 212
                wheels, odds = [draw(0, 6+e.mithril) for _ in range(3)], 15
            for i in range(3):
                if draw(0, odds) == 0:
                    wheels[i] = wheels[i-1]
            won = len(set(wheels)) == 1
            if won and art:
                found.append(wheels[0])
            elif won:           # lines 221 to 225
                prize = e.day*100+4000+draw(0, 100) if wheels[0] == 6 else e.day//7+4+draw(0, 4)
                funds[wheels[0]] += prize
                gold += prize*(wheels[0] == 6)
            say((111019 if won else 111020) if art else 111014 if won else 111015)
            if not (answers[1+game] if e.human else draw(0, 1)):
                break
            if gold < 100:
                if art:
                    say(111021, Z1="Ann", V1=gold)
                else:
                    say(111016, Z1="Ann", V1=gold)
                break
            if game == 100:
                say(111022 if art else 111017)
    say(111013)
    heard, got, items, turn = [], [0]*8, [], 0
    while True:
        with vm.draws() as native:
            r = decision(vm, e)
            assert not native
        if r.prompt:
            heard.append(r.prompt)
        items += [r.artifact]*(r.artifact >= 0)
        assert r.stow or r.artifact < 0
        got = [a+b for a, b in zip(got, r.payment.change)]
        e.wallet.resources[:] = [a+b for a, b in zip(e.wallet.resources, r.payment.change)]
        e.movement, e.phase, e.memo[:], e.state[:] = r.movement, r.phase, r.memo[:], r.state[:]
        action = schema.visitAction.names.split()[r.action]
        if action == "finish":
            break
        if action != "again":
            assert action == ("choose" if turn == 0 else "ask")
            e.choice = answers[turn]
            turn += 1
    assert heard == told and got == funds and items == found
    assert (e.movement, e.state[0]) == (movement, visits)


def guarded_sites(vm, ref, rng, cases):
    chamber = ref.script("wog_death_chamber")
    palace = ref.script("wog_palace_of_dreams")
    assert "*3000 +6000" in chamber and "*200 +400" in chamber and "R5000" in chamber
    assert "!!VR(seed):+(rmg2:y);" in chamber
    assert ":Wd-300" in palace and "(RES_GOLD)/d-100" in palace
    with vm.profile("wog_death_chamber","wog_palace_of_dreams","wog_summoning_stones"):
        assert "!!PM(x)/(y)/(z):V(TRUE)" in chamber and "!!VR(random:y):R0/1/4" in chamber
        for strength in (1,4):
            with vm.draws(strength) as draws:
                start = vm.send("SiteStart", records["SiteStart"](site=15))
            assert draws == [(1,4)] and list(start.state) == [strength]+[0]*7
        # The last pair also exercises an old save with zero initial strength.
        for d, weeks in ((1,0), (2,0), (3,0), (3,1), (4,1), (0,5)):
            e = new_visit(15, expanded=1, mithril=1)
            e.state[0], e.state[2] = d, weeks
            r = decision(vm,e)
            assert r.action == 10 and r.seen
            e.phase, e.choice = r.phase, 1
            fight, d = decision(vm,e), d+weeks
            assert fight.action == 5 and fight.severity == d and fight.quantity == 1
            e.phase, e.victory = fight.phase, 1
            reward = decision(vm,e)
            assert reward.payment.change[6:8] == [6000+3000*d,2*d+2] and reward.state[1:3] == [1,28]
            assert reward.closed    # line 122: a computer finds nothing either
            assert reward.joiner == 159 and reward.joining == 10*(d+1)
            e.state[1], e.phase = 1, 0
            assert not any(decision(vm,e).payment.change)
            deployment = records["BattleDeploy"](stage=6, site=15, severity=d)
            request = vm.send_one("wog_death_chamber", "BattleDeploy", deployment)
            setup = request.terrain
            king = setup.champion
            assert request.setTerrain and king.slot == 21 and king.unit == 65
            assert king.hp == 200*d+400 and king.twice and king.counters == 5000
            assert setup.fog and setup.noTactics
            assert len({o.hex for o in setup.walls if o.hex}) == 30
            deployment.stage = 7
            guards = vm.send_one("wog_death_chamber", "BattleDeploy", deployment).arrivals
            assert [g.count for g in guards.stacks[:11]] == [d+1]*4+[2*d+1]*6+[10*d]
            battle = records["BattleAction"](stage=1, order=3)
            scene, actor = battle.scene, battle.actor
            scene.site, scene.severity, scene.level, scene.expanded, scene.seed = 15, d, 13, 1, 33
            scene.place[:] = [7, 9, 1]
            scene.champion = 8
            scene.members[21].unit, scene.members[21].generation = 65, 8
            scene.members[22].generation = 9
            scene.members[1].generation = 2
            actor.side, actor.slot, actor.count, actor.generation = 1, 0, 1, 8
            def chamber_action():
                return vm.send_one("wog_death_chamber", "BattleAction", battle).scene
            for turn in range(5):
                battle.battle.round = turn
                with vm.draws(*[4]*(turn == 1)) as ranges:
                    wave = chamber_action()
                assert ranges == [(1,10)]*(turn == 1)
                assert wave.title == b"Undead King" and wave.clear == (turn == 1)
                assert [(a.source,a.target,a.power) for a in wave.effects if a.spell==24] == [
                    (21,21,d+max(0,d-3)+i%2) for i in range(min(3,d))]
                assert [a.target for a in wave.effects if a.spell==75] == [1]*(turn>1)
                assert wave.stacks[0].count == {1:4+d,2:78*d+2}.get(turn,0)
            scene.expanded, battle.battle.round = 0, 2
            assert not chamber_action().stacks[0].count and chamber_action().effects[0].spell == 24
            scene.expanded = 1
            # A replacement Power Lich is no longer the King.
            scene.members[21].generation = actor.generation = 10
            battle.battle.round = 1
            with vm.draws():
                assert not any(a.op for a in chamber_action().effects)
            scene.members[21].generation = 8
            actor.slot, actor.generation = 1, 9
            guard = chamber_action()
            assert [(a.spell,a.power) for a in guard.effects if a.op] == [(29,d),(58,d)]
            scene.members[22].fireShield = 1
            assert [a.spell for a in chamber_action().effects if a.op] == [58]
            # The second term after line 304's semicolon also contributes
            # the stack number. Stack 1 receives Sorrow on turn zero.
            actor.side, battle.order = 0, 2
            for turn, index in ((0,1), (2,0), (4,6)):
                battle.battle.round, actor.slot = turn, index
                scene.members[index].generation = actor.generation = index+1
                seed = 33*255*7*255*9 + 1 + turn*12 + index*21//12 + index
                pick = d-1 if d <= 4 else split_draw(seed,4)
                assert chamber_action().effects[0].spell == (52,47,45,50)[pick]
            for action in (2,3,6,7):
                battle.order = action
                assert chamber_action().effects[0].power == d
            for action in (0,1,8):
                battle.order = action
                assert not chamber_action().effects[0].op
            scene.severity, battle.order = 27, 3
            for side in (0,1):
                actor.side, actor.slot = side, 1
                actor.generation = scene.members[side*21+1].generation
                assert chamber_action().effects[0].power == 20
        # The old fixed wheel included blank slots 161 to 170. Only the
        # explicitly unbanned nonblank prize remains in this pool.
        e = new_visit(33, phase=3, human=True, seed=35, week=1, choice=1)
        e.memo[1], e.wallet.resources[6] = 1000, 100
        e.rarity[158] = 16
        for i in [144, 145, *range(161, 171)]:
            e.rarity[i] = 2
        with vm.draws() as native:
            r = decision(vm, e)
            assert r.artifact == 158 and r.memo[2] == 158_158_158 and r.payment.change[6] == -100
            e.banned[158] = True
            r = decision(vm, e)
            assert r.artifact == -1 and not r.payment.change[6] and not r.state[0]
            e.banned[158] = False
            for phase in (2, 3, 6):
                for invalid in (-1, 2):
                    e.phase, e.choice = phase, invalid
                    r = decision(vm, e)
                    assert not r.action and not r.payment.change[6] and not r.state[0]
            e.phase, e.choice, e.wallet.resources[6] = 3, 1, 10000
            for game in range(1, 101):
                r = decision(vm, e)
                assert r.phase == 5 and r.memo[1] == 1000 + game and r.state[0] == 1
                e.phase, e.state[:], e.memo[:] = 6, r.state[:], r.memo[:]
                e.wallet.resources[6] += r.payment.change[6]
            e.wallet.resources[6] = 100
            r = decision(vm, e)
            assert not r.payment.change[6] and r.phase == 8 and r.state[0] == 1
            assert not native
        choices = set()
        e.human, e.phase, e.movement = False, 1, 301
        for i in range(32):
            e.state[0] = i
            r = decision(vm, e)
            choices.add(r.memo[1] if r.phase == 4 else -1)
        assert choices == {-1, 0, 1000}
        for _ in range(cases):
            slot_machines(vm, ref, rng)
        e = new_visit(21, towns=1)
        e.state[0] = 1
        assert not decision(vm,e).action
        e.day = 2
        assert (decision(vm,e).action, decision(vm,e).phase) == (10, 1)
        e.towns = 0
        assert not decision(vm,e).action
        for _ in range(cases):
            order = records["TownOrders"](choice=-1, town=b"Home")
            order.wallet.resources[:] = [rng.randrange(30) for _ in range(6)] + [rng.randrange(140), 0]
            able = []
            for slot, offer in enumerate(order.offers):
                offer.unit, offer.count, offer.name = slot*2, rng.randrange(1,15), b"Troops"
                offer.unitCost[:] = [rng.randrange(3) for k in range(6)] + [rng.randrange(15)]
                if rng.randrange(3) == 0:
                    offer.unit = -1
                elif all(x*offer.count <= y for x,y in zip(offer.unitCost, order.wallet.resources)):
                    able.append(slot)
            def send():
                r = records["TownOrdersResult"](selected=-1)
                for picture in r.pictures:
                    picture.kind = -1
                answer = vm.send_one("wog_summoning_stones","TownOrders",order,r)
                charge = [0]*8
                if answer.selected >= 0 and not order.garrison:
                    bought = order.offers[answer.selected]
                    charge = [-x*bought.count for x in bought.unitCost] + [0]
                assert list(answer.payment.change) == charge
                return answer
            # A computer player takes the highest level it can pay.
            assert send().selected == max(able,default=-1)
            order.human = 1
            shown = send()
            offered = [i for i,o in enumerate(order.offers) if o.unit >= 0]
            assert [i for i in range(7) if shown.labels[i].value] == offered
            assert bool(shown.message) == (not offered) and shown.selected == -1
            for order.choice in offered:
                label = shown.labels[order.choice].value
                price = order.offers[order.choice].unitCost
                for kind, word in enumerate((b"Wood", b"Mercury", b"Ore", b"Sulfur", b"Crystal", b"Gem")):
                    assert (word in label) == bool(price[kind])
                got = send()
                assert (got.selected == order.choice) == (order.choice in able) == (not got.message)


def skull_names(vm):
    e = new_visit(50, phase=7, choice=5, heroName=b"Christian")
    vm.titles["spell"][3], vm.titles["spell"][4] = b"Magic Arrow", b"Magic"
    vm.titles["spell"][6] = b"Prot from Fire"
    vm.titles["spell"][7] = "Зелёный огонь".encode("cp1251")
    for e.query, expected in ((b" Magic ",4), (b"Magic AR",3), (b"scroll OF magic arrow",3),
                              (b"protection from",6), (b"69",69), ("ЛЁНЫЙ".encode("cp1251"),7)):
        reply = decision(vm, e)
        assert (reply.action, reply.phase, reply.memo[:2]) == (10,8,[93,expected])
        assert not reply.payment.change[6] and not any(reply.state)
    e.query = b"mag"
    matches = decision(vm, e)
    assert (matches.action, matches.phase) == (1,16) and not matches.payment.change[6]
    assert [row.value for row in matches.choices[:2]] == [b"Magic Arrow", b"Magic"]
    e.phase, e.memo[:] = matches.phase, matches.memo[:]
    choose_visit(e, matches, 1)
    assert e.selection.id == 5
    vm.titles["spell"][1] = b"Magic Drift"
    selected = decision(vm,e)
    del vm.titles["spell"][1]  # Restore the original title before the next search.
    assert selected.action == 10 and selected.memo[:2] == [93,4] and not selected.payment.change[6]
    e.phase, e.memo[:], e.choice = selected.phase, selected.memo[:], 0
    declined = decision(vm,e)
    assert not declined.action and not declined.payment.change[6] and not any(declined.state)
    # The artifact prompt still checks the item table before falling back to spells.
    e.phase, e.query, e.choice = 6, b"Magic Arrow", 5
    assert decision(vm,e).memo[:2] == [93,3]
    vm.titles["artifact"][22] = b"Magic Arrow"
    assert decision(vm,e).memo[:2] == [5,22]
    e.query = b"3"
    assert decision(vm,e).memo[:2] == [5,3]
    vm.titles["artifact"][1] = b"Spell Scroll"
    for e.query in (b"sCrOLL",b" spell scroll ",b"spell",b"1"):
        assert decision(vm,e).phase == 7
    e.phase, e.query = 7, b"Spell"
    for i in range(70):
        vm.titles["spell"][i] = f"Spell {i}".encode()
    for offset in range(0,70,9):
        page = decision(vm,e)
        assert page.action == 1 and page.memo[0] == offset and not page.payment.change[6]
        assert page.choices[0].value == f"Spell {offset}".encode()
        e.phase, e.memo[:] = page.phase, page.memo[:]
        if offset:
            choose_visit(e, page, min(9,70-offset))
            back = decision(vm,e)
            assert back.action == 1 and back.memo[0] == offset-9
        if offset + 9 < 70:
            choose_visit(e, page, 9 + int(offset > 0))
            assert page.choices[e.choice].value == b"... >"
    choose_visit(e, page, 6)
    last = decision(vm,e)
    assert last.action == 10 and last.memo[:2] == [93,69] and not last.payment.change[6]


def surveys(vm,ref,rng,cases):
    well = ref.script("wog_fishing_well")
    assert ":Sy2*8+y7*8+y8;" in well and ":Sy3*8+y11*4+y7;" in well
    skull = ref.script("wog_living_skull")
    assert "d-1000" in skull and ":Sy1 *3;" in skull
    for enabled in (False, True):
        with vm.profile("wog_fishing_well", *(["wog_living_scrolls"] if enabled else [])):
            chest = new_visit(49, phase=31, choice=1)
            chest.state[4] = 7*16384
            for number in (15, 24, 35, 38, 65):
                chest.state[6] = number
                vm.titles["spell"][number] = b"Spell"
                answer = decision(vm, chest)
                assert answer.scroll == number and (b"Living Scroll" in answer.prompt) == (enabled and number == 15)
    with vm.profile("wog_living_skull","wog_fishing_well"):
        skull_names(vm)
        vm.titles["spell"].clear()
        vm.titles["artifact"].clear()
        empty = new_visit(50)
        first = decision(vm, empty)
        assert first.phase == 1 and not any(first.state)
        empty.phase = first.phase
        assert decision(vm, empty).phase == 2
        # The map may be empty initially or lose the match between lookups.
        # Either way Pandora and scroll searches must still be available.
        for empty.phase in (2, 3):
            with vm.draws() as ranges:
                end = decision(vm, empty)
            assert not ranges and end.phase == 5 and b"no artifacts" in end.prompt and not any(end.state)
        empty.phase, empty.choice, empty.wallet.resources[6], empty.memo[0] = 8, 1, 100, 6
        paid = decision(vm, empty)
        empty.phase, empty.state[:] = 0, paid.state[:]
        assert paid.payment.change[6] == -100 and decision(vm, empty).phase == 1
        empty.phase, empty.hits = 2, 1
        with vm.draws(1) as ranges:
            pick = decision(vm, empty)
        assert ranges == [(1,1)] and pick.phase == 3 and pick.pick == 0
        empty.phase, empty.found, empty.match = 3, 1, 7
        granted = decision(vm, empty)
        assert granted.phase == 4 and granted.state[3] == 1 and granted.state[2] == 1
        empty.phase, empty.state[:] = 0, granted.state[:]
        assert decision(vm, empty).phase == 5
        # A legacy save contains the latest buyer only. Visiting with a new
        # player must retain that buyer's usage and the week's free vision.
        quota = new_visit(50, day=7, choice=1, player=7)
        quota.state[:3], quota.wallet.resources[6] = [7,0,3], 500
        assert decision(vm, quota).phase == 5
        quota.phase = 8
        other = decision(vm, quota)
        assert other.payment.change[6] == -100 and other.state[4] == 3 + (1 << 14)
        quota.state[:], quota.player, quota.phase = other.state[:], 0, 5
        assert not decision(vm, quota).action
        quota.day, quota.week, quota.phase = 8, 2, 0
        assert decision(vm, quota).phase == 1
        quota.phase, quota.found, quota.match = 3, 1, 7
        quota.state[:] = decision(vm, quota).state[:]
        assert quota.state[3] == 2 and quota.state[0] == 7
        for quota.player in (0, 7):
            for count in (1, 2, 3):
                quota.phase = 5
                assert decision(vm, quota).phase == 6
                quota.phase = 8
                buy = decision(vm, quota)
                assert buy.payment.change[6] == -100 and buy.state[2] == count
                quota.state[:] = buy.state[:]
        for quota.player in (0, 7):
            for quota.phase in (5, 8):
                stop = decision(vm, quota)
                assert not stop.action and stop.prompt and not stop.payment.change[6] and stop.state[:] == quota.state[:]
        quota.day, quota.phase = 9, 0
        assert decision(vm, quota).phase == 5
        quota.phase = 5
        assert decision(vm, quota).phase == 6
        # Both IF:E questions use the WoG line window with its own heading.
        for phase, value, question, label in ((5, b"", b"artifact", b"0..171"),
                                              (6, b"Scroll", b"0..69", b"Which spell")):
            reply = new_visit(50, phase=phase, choice=5, query=value, heroName=b"Christian")
            r = decision(vm,reply)
            assert (r.action,r.phase,r.box.kind,r.box.cancel) == (15,phase+1,8,1)
            assert question in r.box.text and label in r.box.title
            assert b"Christian" in r.box.text + r.box.title
            reply.phase, reply.query = r.phase, b""
            assert not decision(vm,reply).action
            reply.choice, reply.query = -1, b"5"
            assert not decision(vm,reply).action
        for text,phase,search,number in [(b"Angel Wings",6,0,72),(b"Pandora's Box",6,2,0),
                                        (b"Magic Arrow",7,1,15),(b"91",6,0,91)]:
            e = new_visit(50,query=text,phase=phase,choice=5)
            vm.titles["artifact"][72], vm.titles["spell"][15] = b"Angel Wings", b"Magic Arrow"
            e.state[0] = 1
            r = decision(vm,e)
            assert r.action == 10, (text,r.prompt)
            e.phase, e.wallet.resources[6], e.choice, e.memo[:] = r.phase, 100, 0, r.memo[:]
            refused = decision(vm,e)
            assert not refused.action and not refused.payment.change[6] and refused.state[:] == e.state[:]
            e.wallet.resources[6], e.choice = 99, 1
            poor = decision(vm,e)
            assert not poor.action and b"richer" in poor.prompt and not poor.payment.change[6] and poor.state[:] == e.state[:]
            e.wallet.resources[6] = 100
            pay = decision(vm,e)
            assert pay.payment.change[6] == -100 and pay.state[2] == 1
            e.phase, e.state[:] = pay.phase, pay.state[:]
            r = decision(vm,e)
            assert (r.action,r.search,r.target) == (8,search,number)
            e.phase = r.phase
            missed = decision(vm, e)
            assert not missed.action and not missed.payment.change[6] and missed.state[:] == e.state[:]
        # 66 wog asks before checking the balance even without option 36.
        e = new_visit(50,found=1,match=7,phase=30,mithril=0)
        e.memo[0], e.memo[1], e.rarity[7] = 5, 7, 2
        r = decision(vm,e)
        assert (r.action,r.pictures[0].id) == (10,6)
        e.phase, e.choice = r.phase, 1
        r = decision(vm,e)
        assert (r.action,r.bring,r.payment.change[7],r.pictures[0].id) == (0,0,0,6)
        for rarity,price in [(1,0),(2,6),(4,12),(8,24),(16,0)]:
            e = new_visit(50,found=1,match=7,phase=30,mithril=1)
            e.memo[0], e.memo[1], e.rarity[7], e.wallet.resources[7] = 5, 7, rarity, 100
            r = decision(vm,e)
            assert (r.action, r.pictures[0].id) == ((10,price) if price else (0,7))
            if price:
                e.phase, e.choice = r.phase, 1
                r = decision(vm,e)
                assert r.bring == price and r.payment.change[7] == -price
        # 71:590-617. A lone well still draws once. A covered exit also leads to FU1110.
        tunnel = new_visit(49, phase=41, choice=1)
        search = decision(vm,tunnel)
        assert search.includeSelf and search.underVisitors
        with vm.draws():
            for tunnel.phase in (42,43):
                assert not decision(vm,tunnel).action
        for hits, pick, target, kind in ((1,0,5,49), (2,0,2,34), (2,1,7,49)):
            e = new_visit(49, phase=42, hits=hits, x=5)
            with vm.draws(pick) as ranges:
                r = decision(vm,e)
            assert ranges == [(0,hits-1)]
            assert (r.action,r.phase,r.search,r.pick) == (8,43,3,pick)
            assert r.includeSelf and r.underVisitors and not r.wrapPick
            e.phase, e.targetX, e.match, e.found = r.phase, target, kind, 1
            if target == e.x or kind == 34:
                with vm.draws(0,0,4,0):
                    r = decision(vm,e)
                assert (r.action,r.phase,r.memo[0]) == (10,51,150)
            else:
                with vm.draws():
                    assert decision(vm,e).action == 9
        for random_map in (0,1):
            e = new_visit(49,randomMap=random_map,movement=1300,seed=23,x=31,y=70)
            e.choice,e.phase = 1,1
            kinds = set()
            for i in range(3+random_map):
                r = decision(vm,e)
                kinds.add(r.phase)
                assert r.action==4 and not r.movement and (r.state[0]%16).bit_count()==i+1
                e.state[:] = r.state[:]
            assert kinds == {10,20,30,40} if random_map else kinds == {10,20,30}
            hint = records["LandmarkView"](site=49,randomMap=random_map)
            hint.state[:] = e.state[:]
            for day in (1,28,29):
                e.day = hint.day = day
                assert landmark_text(vm,hint) == ref.say("107085" if day==29 else "107086")
                for e.phase in (0,1):
                    r = decision(vm,e)
                    if day==29:
                        assert r.action == (10 if e.phase==0 else 4)
                        if e.phase:
                            assert r.state[0]//16 == 1 and (r.state[0]%16).bit_count()==1
                    else:
                        assert not r.action and r.state[:] == e.state[:] and r.movement==1300
        # The dragon tales have three images. Every later picture has its own caption.
        for roll,files,first in [(11,["echoes"],107073), (12,["tales1","tales2","tales3"],107074),
                                 (13,["hotday"],107077), (14,["anchor"],107078), (15,["dunking"],107079),
                                 (16,["bobbing"],107080), (17,["eel"],107081), (19,["fish"],107082)]:
            with vm.draws(roll):
                r = decision(vm,new_visit(49,phase=10))
            for i,name in enumerate(files):
                assert r.box.images[i].value == (name+".jpg").encode()
                assert r.box.hints[i].value == ref.say(str(first+i))
        e = new_visit(49,phase=10)
        e.worn[15] = -1
        with vm.draws(18):
            assert decision(vm,e).artifact == 6
        for roll in (0,8):
            for balance in (0,1+roll,2+roll,3+roll):
                e.wallet.resources[6] = balance
                with vm.draws(21,roll) as ranges:
                    r = decision(vm,e)
                lost = min(balance,2+roll)
                assert ranges == [(0,30),(0,8)] and vm.apart == [1]
                assert r.payment.change[6] == -lost and r.pictures[0].id == -100000-lost
                assert b"{%d}" % lost in r.prompt
        for neighbour in (0,1):
            e = new_visit(49,phase=10)
            e.troops[0].unit,e.troops[0].count = 0,3
            e.costs[0], vm.titles["units"][0] = 60,b"Pikemen"
            with vm.draws(25):
                blocked = decision(vm,e)
            assert blocked.phase==13 and visit_stack(e, blocked, 0)[1]==3 and not blocked.payment.change[6]
            e.troops[6].unit,e.troops[6].count = neighbour,1
            with vm.draws(26):
                offer = decision(vm,e)
            assert offer.phase==12 and offer.memo[:3]==[0,3,540]
            e.phase, e.choice, e.memo[:] = offer.phase, 0, offer.memo[:]
            r = decision(vm,e)
            assert visit_stack(e, r, 0)[1]==3 and not r.payment.change[6]
            e.choice = 1
            r = decision(vm,e)
            assert (visit_stack(e, r, 0)[0],visit_stack(e, r, 0)[1],r.payment.change[6]) == (-1,0,540)
            assert visit_stack(e, r, 6) == (neighbour,1)
            e.troops[0].banners = 1
            r = decision(vm,e)
            assert visit_stack(e,r,0)==(0,3) and not r.payment.change[6]
            e.troops[0].banners = 0
            e.troops[0].count = 2
            r = decision(vm,e)
            assert visit_stack(e, r, 0)[1]==2 and not r.payment.change[6]
            e.troops[0].count = 3
            e.troops[6].unit,e.troops[6].count = -1,0
            r = decision(vm,e)
            assert visit_stack(e, r, 0)[1]==3 and not r.payment.change[6]
        e = new_visit(49,phase=31,choice=1,heroName=b"Orrin")
        e.state[4] = 6*16384+3
        e.troops[0].unit, vm.titles["units"][0] = 0,b"Pikemen"
        for count in (1,3,4):
            e.troops[0].count = count
            r = decision(vm,e)
            assert visit_stack(e, r, 0) == (0,1)
            if count==1:
                assert r.prompt == ref.say("107045")
            else:
                assert r.pictures[0].id == (count-1)*65536
        e.troops[0].count = 1
        e.troops[6].unit, e.troops[6].count = 1,1
        r = decision(vm,e)
        assert (visit_stack(e, r, 0)[0],visit_stack(e, r, 0)[1],visit_stack(e, r, 6)[1]) == (-1,0,1)
        for i in range(min(cases,256)):
            kind, gold, res, qty, rarity, darts = [rng.randrange(n) for n in (6,8,7,6,3,3)]
            slot = rng.randrange(7)
            start = records["SiteStart"](site=49)
            start.level[15] = start.level[43] = 1
            with vm.draws(*[j for j in range(70)],slot,kind,gold,res,qty,rarity,darts,65,*[j for j in range(70)],122):
                well = vm.send("SiteStart",start)
            packed = ((kind+1)<<14 | gold<<11 | (7 if res==6 else res)<<8 |
                      qty<<5 | (rarity+1)<<2 | darts+1)
            assert well.state[2:] == [15,slot,packed,72,15,123]
            e = new_visit(49,phase=31,choice=1)
            e.state[:] = well.state[:]
            e.troops[slot].unit,e.troops[slot].count = 9,100
            outcome = decision(vm,e)
            if kind==0: assert visit_stack(e, outcome, slot)[1]==121
            if kind==1: assert outcome.payment.change[6]==(gold+2)*100
            if kind==2: assert outcome.payment.change[7 if res==6 else res]==qty+3
            if kind==3: assert outcome.scroll==15 if rarity==2 else outcome.artifact==72
            if kind==4: assert visit_stack(e, outcome, slot)[0]==8
            if kind==5: assert visit_stack(e, outcome, slot)[1]==100-10*(1+darts)
            # Line 624: a tunnel without another end. The first and the last number are drawn with T.
            e = new_visit(49,phase=41,choice=1)
            e.state[3] = 2
            rolls = [rng.randrange(10), rng.randrange(6), rng.randint(4,8), rng.randrange(2001)]
            with vm.draws(*rolls) as ranges:
                r = decision(vm,e)
            assert ranges == [(0,9),(0,5),(4,8),(0,2000)] and vm.apart == [0,3]
            assert (r.phase, r.memo[:4]) == (51, [(150+rolls[0], 168)[rolls[0]==9], rolls[1], rolls[2], 2000+rolls[3]])
            # Line 332: a hole in the purse, also T.
            e = new_visit(49,phase=10)
            e.wallet.resources[6] = 10
            with vm.draws(21,rolls[0]*8//9) as ranges:
                assert decision(vm,e).payment.change[6] == -2-rolls[0]*8//9
            assert ranges == [(0,30),(0,8)] and vm.apart == [1]


def artificer_orders(vm):
    """Script 52. Product, displaced slot and payment have separate meanings."""
    def computer(phase=0):
        e = new_visit(52, human=0, phase=phase, difficulty=1, movement=300)
        e.worn[:] = [-1]*19
        e.wallet.resources[6] = 10000
        return e

    e = computer(5)
    e.prices[108] = -1
    for i in range(6):
        e.items[i].id = 46+i
    for used in (0, 1, 2):
        e.state[0:2] = [1, used]
        for level in (1, 4):
            e.difficulty = level
            price = 2500//level
            for banned, funds in ((False, price-1), (False, price), (True, price)):
                e.wallet.resources[6], e.banned[108] = funds, banned
                job = decision(vm, e)
                if banned or funds < price or used == 2:
                    assert job.artifact == -1 and not any(job.discard) and not any(job.payment.change)
                    assert job.movement == 300 and job.state[1] == used
                else:
                    assert job.artifact == 108 and sum(job.discard) == 6 and job.movement == 200
                    assert job.payment.change[6:8] == [-price, 0] and job.state[:2] == [1, used+1]

    # Red Dragon Flame Tongue plus Shield of the Dwarven Lords are worth
    # exactly one Dragon Scale Shield. Upgrading the shield alone improves it.
    e = computer()
    e.worn[3:5] = [38, 13]
    e.places[38:40], e.places[13:15] = [4, 5], [5, 5]
    e.worth[38:40], e.worth[13:15] = [4000, 6000], [2000, 3000]
    job = decision(vm, e)
    assert job.artifact == 14 and job.consume[4] and job.doff == -1
    e.worth[39] += 1
    job = decision(vm, e)
    assert job.artifact == 39 and job.consume[3] and job.doff == 4
    assert job.payment.change[6:8] == [-3000, 0] and job.movement == 200
    e.banned[39] = e.banned[14] = True
    assert decision(vm, e).artifact == -1

    # Compare both hands before upgrading a Collar into a Ring.
    e = computer()
    e.worn[2] = 76
    e.places[76:78] = [3, 7]
    e.worth[76:78] = [1000, 4000]
    e.worth[110], e.worth[113] = 1000, 6000
    for rings, slot in (([110, 113], 6), ([113, 110], 7), ([113, -1], -1), ([-1, 113], -1)):
        e.worn[6:8] = rings
        job = decision(vm, e)
        assert job.artifact == 77 and job.doff == slot and job.consume[2]
        assert job.payment.change[6:8] == [-1000, 0]

    # Select the actual cheapest of five miscellaneous slots. Each empty
    # slot has zero cost regardless of the previous occupant's value.
    e = computer()
    e.worn[6], e.worn[9:13], e.worn[18] = 94, [93, 46, 87, 88], 89
    e.places[94], e.places[96] = 7, 9
    e.worth[94], e.worth[96] = 5000, 10000
    e.worth[93], e.worth[46], e.worth[86:90] = 25000, 1000, [20000]*4
    job = decision(vm, e)
    assert job.artifact == 96 and job.consume[6] and job.doff == 10
    assert job.payment.change[6:8] == [-4000, 0]
    for item in e.items:
        item.id = 7
    assert decision(vm, e).artifact == -1
    e.worn[10] = 86
    assert decision(vm, e).artifact == -1
    for slot in (9, 10, 11, 12, 18):
        before, e.worn[slot] = e.worn[slot], -1
        job = decision(vm, e)
        assert job.artifact == 96 and job.doff == -1
        e.worn[slot] = before
    e.phase, e.worn[7] = 1, 94
    assert decision(vm, e).doff == -1
    e.items[63].id = 95
    job = decision(vm, e)
    assert job.doff == 6 and job.discard[63] and job.artifact == 95

    # A spare Hourglass is never exchanged for itself. Its resale value
    # chooses between orders, while the actual tariff controls affordability.
    e = computer(2)
    e.worn[9] = e.items[0].id = 85
    e.worth[85] = 5000
    for level in (1, 2, 4):
        e.difficulty = level
        price = 1500//level
        for used in (0, 1):
            e.state[:2] = [1, used]
            for town, funds in ((0, price-1), (0, price), (4, 8000)):
                e.town, e.wallet.resources[6] = town, funds
                job = decision(vm, e)
                if town == 4 or funds < price:
                    assert job.artifact == -1 and not any(job.payment.change) and not any(job.discard)
                else:
                    assert job.artifact == 84 and job.discard[0] and not any(job.consume)
                    assert job.payment.change[6:8] == [-price, 0] and job.movement == 200
                    assert job.state[1] == used+1
    e.worn[10] = e.items[1].id = 46
    e.worth[46] = 1000
    e.banned[47] = True
    job = decision(vm, e)
    assert job.artifact == 48 and job.discard[1] and job.payment.change[6] == -250
    e.banned[48] = True
    assert decision(vm, e).artifact == -1

    # A product banned between the menu and the answer cannot be granted.
    for service, source, product in ((1, 7, 8), (2, 52, 53)):
        e = new_visit(52, phase=5, choice=1)
        e.worn[:] = [-1]*19
        e.worn[2] = source
        e.wallet.resources[6] = 10000
        e.memo[:3] = [service, source, product]
        e.selection.id, e.selection.slot = source+1, 2
        assert decision(vm, e).artifact == product
        e.banned[product] = True
        job = decision(vm, e)
        assert job.artifact == -1 and not any(job.consume) and not any(job.payment.change)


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
        artificer_orders(vm)

        def answer(e,choice):
            r=decision(vm,e)
            e.phase,e.memo[:]=r.phase,r.memo[:]
            choose_visit(e, r, choice)
            return r
        def order(e,service,choice):
            # The menu, the list, the offer and the work.
            for reply in (service,-1,choice):
                answer(e,reply)
            r=answer(e,-1)
            return r
        # Two copies share a name and a picture, but only one was selected.
        e = new_visit(52, mithril=1)
        e.wallet.resources[6] = 10000
        e.worn[:] = [-1]*19
        e.worn[0] = e.worn[3] = 7
        order(e, 0, 1)
        answer(e, 1)
        assert e.selection.slot == 3
        e.worn[3] = 8
        stale = decision(vm, e)
        assert stale.artifact == -1 and not any(stale.payment.change) and not any(stale.consume)
        e.worn[3] = 7
        upgrade = decision(vm, e)
        assert upgrade.consume[3] and sum(upgrade.consume) == 1
        e = new_visit(52, mithril=1, phase=1, choice=4)
        e.items[1].id = e.items[6].id = 7
        e.worth[7] = 4000
        for row in (1, 1, 1):
            answer(e, row)
        assert e.selection.slot == 6 and e.phase == 9
        e.items[6].id = 8
        stale = decision(vm, e)
        assert not any(stale.discard) and not any(stale.payment.change)
        e.items[6].id = 7
        sale = decision(vm, e)
        assert sale.discard[6] and sum(sale.discard) == 1 and sale.payment.change[6] == 1000
        # 52 wog:540/1252/1560. A shortfall leaves all three gold-only
        # services available, with both prices still enforced when due.
        for service,items,product,gold,bars in (
                (0,[7],8,1000,0), (1,[52],53,1000,0), (2,list(range(46,52)),108,2500,0), (0,[11],12,7500,1)):
            for funds in ((gold,-2), (gold-1,bars), (gold,bars)):
                e=new_visit(52,mithril=1)
                e.wallet.resources[6:8]=funds
                e.worn[:]=items+[-1]*(19-len(items))
                order(e,service,0)
                answer(e,1)
                job=answer(e,-1)
                if funds[0]<gold or (bars and funds[1]<bars):
                    assert job.artifact==-1 and not any(job.consume) and not any(job.payment.change)
                else:
                    assert job.artifact==product and job.payment.change[6:8]==[-gold,-bars]
        for id in sorted(enabled):
            if id not in prices:
                continue
            for times in (1,2):
                e=new_visit(52,mithril=1)
                e.wallet.resources[6:8]=[50000,500]
                e.worn[:]=[-1]*19
                e.worn[2]=id
                e.state[0:2]=[1,times-1]
                order(e,0,0)
                offer=answer(e,1)
                assert (offer.action,offer.pictures[1].id)==(10,-100000-prices[id]*times),(id,offer.prompt)
                job=answer(e,-1)
                assert job.artifact==overrides.get(id,id+1) and job.payment.change[6]==-prices[id]*times, id
                assert job.consume[2] and sum(job.consume)==1
        for items,product in [([37,45],153),(list(range(46,52)),108),(list(range(79,83)),93)]:
            e=new_visit(52,mithril=1)
            e.worn[:]=[-1]*19
            for n,id in enumerate(items):
                if n%2: e.worn[n]=id
                else: e.items[n].id=id
            e.wallet.resources[6:8]=[10000,10]
            order(e,2,0)
            answer(e,1)
            job=answer(e,-1)
            assert job.artifact==product and sum(job.consume)+sum(job.discard)==len(items)
        question,radio,choose=(r"message question popup choose chooseOrCancel radio".split().index(k)+1
                               for k in ("question","radio","chooseOrCancel"))
        def walk(e,*answers):
            """Answers the windows of the tower: 1 for yes, a row or picture from 0, -1 to cancel.
            Returns the texts, all payments and the improvement."""
            answers,paid,told,done=list(answers),[0]*8,[],None
            while True:
                r=decision(vm,e)
                if r.box.kind: told.append(r.box.text.decode())
                for j in range(8):
                    paid[j]-=r.payment.change[j]
                    e.wallet.resources[j]+=r.payment.change[j]
                if r.improve.slot>=0:
                    assert done is None and r.closed and r.state[0] == e.day
                    done=r.improve
                if not r.action:
                    assert not answers
                    return told,paid,done
                choose_visit(e, r, answers.pop(0) if r.box.kind in (question,radio,choose) else 0)
                e.phase=r.phase
                e.memo[:]=r.memo[:]
        names=texts.strings(ref.sources("wog_emerald_tower")[0].with_suffix(".ert"))
        costs={2:(3,15),3:(2,30),4:(5,25),5:(4,25),6:(1,20),7:(0,75),8:(6,1000)}
        def tower_visit(**fields):
            used = fields.pop("used", 0)
            e=new_visit(65, **fields)
            e.state[0]=used
            for s in e.species: s.unit=-1
            e.wallet.resources[:]=[1000]*6+[10000,1000]
            return e
        for i in range(min(cases,400)):
            e=tower_visit(mithril=rng.randrange(2))
            s=e.species[3]
            s.unit,s.value=rng.choice((1,14,64,13)),rng.randint(20,80000)
            s.growth,s.hp,s.damage,s.speed=[rng.randint(1,80) for _ in range(4)]
            s.level,s.charges,s.shots=rng.randrange(7),rng.choice((0,rng.randrange(15))),rng.choice((0,rng.randrange(30)))
            s.shooter,s.archer=rng.randrange(2),s.unit==14 and rng.randrange(2)
            for j in range(11): s.hits[j]=rng.randrange(2)
            before=rng.choice((0,0,1,3))
            steps=[max(1,n//d) for n,d in zip([s.damage,s.hp,s.speed,s.growth],[5,5,4,2])]
            top={4:10,5:15,6:20}.get(s.level,5)
            steps.append(max(top+1-s.charges,2 if top==5 else top-5) if 0<s.charges<=12 else 0)
            if before:
                s.times,steps=before,[rng.randint(1,30) for _ in range(5)]
                s.steps[:]=steps
                s.acquired[4]=rng.randrange(2)
                if rng.randrange(2): s.acquired[rng.choice((2,3))]=1
            fresh=not s.acquired[2] and not s.acquired[3]
            lessons=[n for n in range(1,12) if not s.hits[n-1] and (n!=2 or not s.hits[6]) and (n!=7 or not s.hits[1])
                     and (n not in (3,4) or fresh) and (n!=5 or not s.acquired[4]) and (n!=11 or s.shooter)
                     and (n!=7 or s.unit!=64)]
            offers=[2,3,4,5,6]+[7]*(s.unit!=64)+[8]*(s.shots<24 and bool(s.archer or s.shots and s.unit!=14))
            if e.mithril: offers+=[9]*(steps[4]>0)+[10]*any(n not in (3,4) for n in lessons)
            option=rng.choice(offers)
            lesson=rng.choice(lessons) if option==10 else 0
            kind,amount=costs.get(option) or (7,steps[4] if option==9 else special[lesson-1])
            take=s.growth+max(1,s.growth//2)
            s.count=take+1
            answers=[1,0,option-2]+([lesson-1] if lesson else [])+([1] if before else [])+[1]
            with vm.draws(3) as ranges:
                told,paid,r=walk(e,*answers)
            assert ranges==[(1,4)]
            due=[20*before,10*before,20*before,10*before,10*before,7+10*before,0,0]
            due[kind]+=amount
            trifle=option==8 and s.shots>=12
            if trifle: due[5]-=6
            assert paid==due and r.sacrifice==take and r.slot==3 and list(r.steps)==steps,(paid,due)
            assert ("trivial" in told[-1])==trifle
            gains=[r.attack,r.defense,r.damage,r.hp,r.speed,r.growth,r.shots,r.charges]
            assert gains==[5*(option==2),5*(option==3)]+[steps[n]*(option==n+4) for n in range(4)]+[
                (24-s.shots)*(option==8),int(option==9)] and r.ability==lesson
            percent = 0 if option in (7,8) else 10 if lesson in (1,2,6,7,8) else 5
            assert r.value == s.value * percent // 100
            assert r.title==(4*(option-2) if option<10 else 32+4*(lesson-1))+3
            words=names[144053+r.title]
            assert vm.send("SpeciesTitle",records["SpeciesTitle"](id=r.title)).prefix.decode()==words
            # One creature less, and the Wizard sends the hero away.
            e.phase,e.memo[3]=0,0
            e.wallet.resources[:]=[1000]*6+[10000,1000]
            s.count-=2
            told,paid,r=walk(e,*answers,1)
            assert r is None and paid==[0]*5+[1,0,0] and "isn't enough" in told[-2],told
        for first in (0, 6):
            e = tower_visit()
            s = e.species[3]
            s.unit, s.count, s.growth = 0, 15-first, 10
            if first:
                e.species[5].unit, e.species[5].count = 0, first
            with vm.draws():
                messages, paid, bought = walk(e)
            assert not bought and not any(paid) and "without troops" in messages[0]
            e.species[6].unit, e.species[6].count = 1, 1
            with vm.draws(1):
                _, paid, bought = walk(e, 1, 0, 0, 1)
            assert bought.slot == 3 and bought.sacrifice == 15 and paid[5] == 7
        # Damage +7 still counts. Growth and a 24-shot refill never do.
        for option, lesson in [(4, 0), (7, 0), (8, 0)] + [(10, i) for i in range(1, 12)]:
            e = tower_visit(mithril=1, phase=7, choice=1)
            e.memo[0:3] = 3, option, lesson
            e.selection.id, e.selection.slot = 2, 3
            s = e.species[3]
            s.unit, s.count, s.growth, s.value, s.damage, s.shots = 1, 16, 10, 137, 35, 10
            with vm.draws(2):
                r = decision(vm, e).improve
            assert r.value == (0 if option in (7,8) else 13 if lesson in (1,2,6,7,8) else 6)
        e=tower_visit()
        assert walk(e,0)[1]==[0]*8
        e.phase=0
        told,paid,_=walk(e,1)
        assert paid[5]==1 and "no creatures" in told[-2] and "refund" in told[-1],told
        e.phase,e.wallet.resources[5]=0,6
        assert "enough gems" in walk(e,1)[0][-1]
        e=tower_visit(speciesCount=12)
        for j,unit in enumerate((13,5,13,174)): e.species[j].unit,e.species[j].count=unit,9
        e.species[1].weekly=1
        assert walk(e,1,0,0,1,0,-1,1)[1][5]==1
        # Computer heroes: the kind with the highest value, no price.
        e=tower_visit(mithril=1,used=1)
        e.human=0
        for j,(unit,value,count) in enumerate(((0,999,1),(1,10,50),(64,10,51),(1,10,50))):
            s=e.species[j]
            s.unit,s.value,s.count,s.growth=unit,value,count,10
        assert walk(e)[2] is None
        e.day=29
        for option in range(2,11):
            special_one=option>=8
            picks=[7,*range(1,8)] if special_one else []
            with vm.draws(option,*picks,1) as ranges:
                _,paid,r=walk(e)
            assert r.slot==1 and paid==[0]*8 and r.ability==(10 if special_one else 0), option
            assert ranges==[(2,10)]+[(n,7) for n in range(8)]*special_one+[(1,4)]
        e.mithril=0
        with vm.draws(7,1) as ranges:
            assert walk(e)[2].growth==5
        assert ranges==[(2,7),(1,4)]
        e.species[1].weekly=e.species[3].weekly=1
        assert walk(e)[2] is None
        title=records["SpeciesTitle"](id=1,shooter=1)
        title.gained[:2]=6,1
        assert vm.send("SpeciesTitle",title).details==b"{Emerald Tower}: Shoots twice. Flying. "
        title.described,title.shooter=1,0
        assert vm.send("SpeciesTitle",title).details==b"\n\n{Emerald Tower}: Strikes twice. Flying. "

    # A second service doubles the whole price, including the 1,000
    # gold charge when the artifact boost rules are enabled.
    with vm.profile("wog_artificer","wog_artifact_boost"):
        for item,price in ((57,2500),(58,4000)):
            for visit in (1,2):
                e=new_visit(52,mithril=1)
                e.wallet.resources[6:8]=[20000,0]
                e.worn[:]=[-1]*19
                e.worn[2]=item
                e.state[0:2]=[1,visit-1]
                order(e,0,0)
                offer=answer(e,1)
                assert offer.pictures[1].id==-100000-price*visit
                job=answer(e,-1)
                assert job.artifact==item+1 and job.consume[2] and job.payment.change[6]==-price*visit


def caves(vm,ref,rng,cases):
    script = ref.script("wog_adventure_cave")
    formations = [list(map(int,s.split("/"))) for s in re.findall(r"!!FU738[^:]*:P([0-9/]+);",script)]
    maps = re.findall(r"!!BF:([OM][\d O/]+);",script)
    assert len(formations)==len(maps)==10
    with vm.profile("wog_adventure_cave"):
        # The chamber has already closed by the time the survivor's prize is rolled.
        e = new_visit(57, hero=52, phase=18)
        e.memo[3] = 1
        for slot in e.items:
            slot.id = 7
        with vm.draws(24,9) as draws:
            pending = decision(vm,e)
        assert draws == [(0,99),(0,9)] and pending.artifact == -1 and pending.personal[7] == 52
        e.personal[:], e.phase = pending.personal[:], pending.phase
        with vm.draws(0,0):
            purse = decision(vm,e)
        assert purse.payment.change[6] == 2000 and purse.payment.change[5] == 3 and purse.personal[7] == 52
        e.phase = 0
        with vm.draws() as draws:
            assert decision(vm,e).personal[7] == 52
            e.items[63].id = -1
            prize = decision(vm,e)
        assert not draws and prize.stow and prize.artifact == 52 and not prize.personal[7]
        assert prize.phase == 0 and not any(prize.payment.change)
        # Script 48:2250 uses UN:N1 for each pool, even with a renamed spell.
        for index, spell in enumerate((41, 53, 27, 43)):
            pool = new_visit(57, phase=8)
            pool.state[0], pool.state[1] = 1, 3 + 4 * index
            vm.titles["spell"][spell] = b"Spring's blessing"
            reward = decision(vm, pool)
            assert b"Spring's blessing spell" in reward.prompt and reward.pictures[0].id == spell
        for i,row in enumerate(maps):
            if row.startswith("M"):
                *mask,kind=map(int,row[1:].split("/"))
                cells=[(kind,y*17+x) for y,bits in enumerate(mask) for x in range(17) if bits>>x&1]
            else:
                cells=[tuple(map(int,p)) for p in re.findall(r"O(\d+)/(\d+)",row)]
            encounter=records["BattleDeploy"](stage=6, site=57, severity=i+1, enemies=71)
            for slot in encounter.slots:
                slot.unit = -1
            encounter.slots[2].unit, encounter.slots[2].count = 0, 42
            request=vm.send_one("wog_adventure_cave","BattleDeploy",encounter)
            setup=request.terrain
            assert request.setTerrain and setup.cavern and setup.noMachines and setup.noTactics
            assert list(setup.guards) == [10,10,42 if i == 9 else 10,10,10,10,10]
            encounter.stage = 8
            extra=vm.send_one("wog_adventure_cave","BattleDeploy",encounter).arrivals
            assert sum(bool(n) for n in extra.mines) == (19 if i==2 else 0)
            assert sum(bool(n) for n in extra.sand) == (7 if i==7 else 0)
            assert sum(bool(x.count) for x in extra.stacks) == {0:5,1:8,6:3,8:12}.get(i,0)
            layout=records["BattleDeploy"](stage=0,site=57,severity=i+1)
            plan=vm.send_one("wog_adventure_cave","BattleDeploy",layout)
            assert plan.positions[:]==formations[i]
            # Every second occupied slot is wide. A blocked third slot
            # tests the full two-cell move rather than the anchor alone.
            layout.blocked[formations[i][2]+1]=1
            for slot in range(0,14,2):
                layout.slots[slot].wide=1
            plan=vm.send_one("wog_adventure_cave","BattleDeploy",layout)
            used=set()
            for slot,hex_ in enumerate(plan.positions):
                footprint=[hex_] if slot%2 else [hex_,hex_+(1 if slot<7 else -1)]
                for cell in footprint:
                    assert 0<cell<186 and 0<cell%17<16 and cell not in used and not layout.blocked[cell]
                    used.add(cell)
            assert [(wall.id,wall.hex) for wall in setup.walls if wall.hex]==cells
        turn = records["BattleAction"](stage=10)
        turn.scene.site, turn.scene.expanded, turn.battle.round = 57, 1, 1
        members = turn.scene.members
        members[0].generation, members[0].living = 1, 1
        members[5].generation = 2
        for slot,unit in [(21,116),(23,35),(25,35)]:
            members[slot].generation, members[slot].unit = slot+1,unit
        def cave_action(severity):
            turn.scene.severity = severity
            return vm.send_one("wog_adventure_cave","BattleAction",turn).scene
        assert [(a.source,a.spell,a.hex,a.target) for a in cave_action(7).effects if a.op] == [
            (25,64,25,0),(25,64,93,0),(25,64,161,0),(25,15,0,0),(25,15,0,5)]
        members[23].generation = members[25].generation = 0
        assert [(a.source,a.hex) for a in cave_action(7).effects if a.op] == [(21,25),(21,93),(21,161)]
        assert [(a.spell,a.target) for a in cave_action(18).effects if a.op] == [(71,0)]
        stone = cave_action(14)
        assert [(a.op,a.target,a.power) for a in stone.effects if a.op] == [(1,21,0),(2,0,3),(2,5,3)]
        assert stone.redraw and stone.stacks[0].ally and stone.timing == 1
        assert cave_action(16).timing == 2
        members[21].unit = 137
        assert [a.hex for a in cave_action(13).effects if a.op] == [63,148]
        stages = schema.records["BattleAction"]["stage"].names.split()
        powers = records["BattleAction"](stage=stages.index("round"))
        study = powers.scene.study[0]
        study.lessons[:], study.pools, study.altars = [3]*4, 15, 15
        unit = powers.scene.members[2]
        unit.generation, unit.health = 8, 24
        def use_action():
            return vm.send_one("wog_adventure_cave", "BattleAction", powers)
        for turn in (-1,0,1,20,21):
            powers.battle.round = turn
            r = use_action()
            group = r.scene.groups[0]
            assert r.left[0].write and r.left[0].value == (31 if turn==0 else 15)
            assert not r.right[0].write and not r.scene.groups[1].attack
            assert group.health[2] == (48 if turn==0 else 0)
            assert group.attack == group.defense == group.speed == (2 if 1<=turn<=20 else 0)
            assert [spell.spell for spell in group.spells] == ([41,53,27,43] if turn==0 else [0]*4)
        powers.battle.round = 0
        study.lessons[2] = 2
        assert use_action().left[0].value == 15
        powers.stage = stages.index("spent")
        powers.left[0] = 31
        assert not use_action().scene.refresh
        powers.scene.spent = True
        grant = use_action()
        assert grant.scene.refresh and grant.left[0].write and grant.left[0].value == 15
        powers.left[0] = grant.left[0].value
        assert not use_action().scene.refresh
        powers.stage, powers.spell, powers.target.generation = stages.index("aimed"),15,101
        powers.scene.members[21].generation = 101
        powers.scene.members[24].generation = 102
        powers.scene.mana = 32750
        repeat = use_action().scene
        assert [i for i,chosen in enumerate(repeat.echo) if chosen] == [3] and repeat.loan == 17
        hit = records["BattleStrike"](stage=2,acting=True)
        hit.impact.target.stack.side, hit.impact.target.hp = 1, 25
        hit.impact.target.flying = hit.impact.target.shooting = True
        hit.left[0], hit.right[0] = 2,1
        def contact():
            return vm.send_one("wog_adventure_cave","BattleStrike",hit).target
        change = contact()
        assert change.ground and change.disarm and change.restoreAnswer
        assert change.cue.sound == b"SACRIF1.wav" and change.cue.effect == 51
        for unit in (124,145,146,147,148):
            hit.impact.target.stack.unit = unit
            assert not contact().restoreAnswer
        hit.impact.target.stack.unit,hit.impact.target.retaliations = 0,5000
        assert not contact().restoreAnswer
        hit.acting = False
        assert not contact().disarm
    visits.adventure_cave(vm,ref,rng,cases,records,new_visit,decision)


def scroll_texts(vm, ref):
    """What a right click, battle hover and failed cast say."""
    # The same immutable spell sheet serves the book and the active target.
    # Area spells have no casualty forecast. A ReMagic summon keeps its text.
    for modules in (("wog_living_scrolls",), ("es_remagic",), ("advanced_classes",)):
        with vm.profile(*modules), vm.draws() as draws:
            for spell in range(81):
                result = vm.send("SpellDefinition", records["SpellDefinition"](id=spell), damage=15 <= spell <= 26)
                caption = result.caption
                aim = "stock" if spell >= 70 else "plain"
                if spell in (15, 16, 17, 18, 19, 21, 22, 23, 57):
                    aim = "damage"
                aim = {37:"cure",38:"revive",39:"animate",40:"sacrifice",63:"teleport",64:"obstacle"}.get(spell, aim)
                book = {11:"mine",13:"damage",19:"chain",37:"heal",38:"rise",39:"rise",60:"hypnotize"}.get(
                    spell, "damage" if result.damage else "plain")
                if 66 <= spell <= 69 and "es_remagic" not in modules:
                    book = "summon"
                if "advanced_classes" in modules or spell >= 70:
                    book = "stock"
                assert schema.spellAim.names.split()[caption.aim] == aim, (modules, spell)
                assert schema.bookLine.names.split()[caption.book] == book, (modules, spell)
            assert not draws
    with vm.profile("wog_living_scrolls"), vm.draws() as draws:
        def preview(line, pattern, low, high=0, **stack):
            e = records["ScreenHint"](kind=schema.hintKind.names.split().index("spell"), name=b"50% Ice")
            e.screen = schema.screen.names.split().index("spellbook" if line == "book" else "battle")
            e.preview = records["SpellPreview"](line=schema.previewLine.names.split().index(line),
                pattern=pattern, unit=b"100%s", low=low, high=high, **stack)
            return vm.send_one("engine_combat", "ScreenHint", e).message
        stack = dict(count=3, start=6, health=10, total=25, wound=5)
        assert preview("hit", b"%s : %s = %i%%, %d", 4, 5, **stack) == b"50% Ice : 100%s = 4-5%, 0-1"
        assert preview("hit", b"%s %s %d %d", 25, 45, **stack) == b"50% Ice 100%s 25-45 3"
        assert preview("heal", b"%s %s", 11, **stack) == b"100%s 5"
        for power, count in ((5,0), (6,1), (15,1), (16,2), (35,3), (350,3)):
            assert preview("rise", b"%s %s %i %s", power, **stack) == b"50%% Ice 100%%s %d %d" % (power,count)
        assert preview("loss", b"%s %i %s", 0, **stack) == b"100%s 35 3"
        assert preview("sacrifice", b"%s %d %d %d %d", 16, **stack) == b"100%s 16 35 2 3"
        for n, text in ((9999,b"9999"), (10000,b"10k"), (9999999,b"9999k"), (10000000,b"10M")):
            assert preview("raise", b"%s %s", n) == text + b" 100%s"
            assert preview("book", b"\n%i", n) == b"\n%d" % n
        assert not draws

    with vm.profile("wog_living_scrolls"):
        for spell, name in ((15, "Magic Arrow"), (38, "Resurrection"), (14, "Earthquake")):
            e = records["SpellDefinition"](id=spell, karma=-(spell == 15), name=name.encode())
            r = vm.send("SpellDefinition", e).scroll
            alive = spell != 38
            assert r.description == ref.say(f"wog.33.desc_{int(not alive)}", spellName=name)
            assert r.failure == (ref.say("wog.33.fail", spellName=name) if alive else b"")

    # A reversed module order still classifies the final Land Mine as
    # damage and renders its selected name, without extra script draws.
    with vm.profile("wog_living_scrolls", "es_remagic", "wog_summon_elementals"), vm.draws():
        e = records["SpellDefinition"](id=11, name=b"Mine", sheetName=b"Land Mine")
        definition = vm.send("SpellDefinition",e)
        assert definition.damage and definition.scroll.target == 1
        assert definition.scroll.description == ref.say("wog.33.desc_0", spellName="Land Mine")
        fire = vm.send("SpellDefinition",records["SpellDefinition"](id=13))
        assert fire.damage and fire.scroll.target == 7
        air = vm.send("SpellDefinition",records["SpellDefinition"](id=69))
        assert air.adventure and not air.scroll.target
        assert not vm.send("SpellDefinition",records["SpellDefinition"](id=70)).scroll.description


def mithril(vm, ref, rng, cases):
    script = ref.script("wog_mithril")
    text = ref.texts("wog_mithril")
    costs = [int(n) for n in re.findall(r"VR\(upgCosts\[0\]\):C([0-9/]+);", script)[0].split("/")]
    fields = [int(n) for n in re.findall(r"VRy5&v1=\d+:S(\d+);", script)]
    assert len(fields) == 9
    freq = int(re.findall(r"\(WOG_171_MILL_GARDEN_FREQUENCY\) = (\d+);", script)[0])
    piles = 2 * int(re.findall(r"\(WOG_170_RESOURCE_FREQUENCY\) = (\d+);", script)[0]) - 1
    actions = schema.records["EnhanceResult"]["action"].names.split()
    creature = lambda n: f"units {n}"

    def say(key, **values):
        message = text[key]
        for name, value in values.items():
            message = message.replace(f"@{name}@", str(value)).replace(f"%{name}", str(value))
        return message.encode()

    for setting in (0, 1, 6, 7):
        with vm.profile(f"wog_mithril {setting}"):
            with vm.draws() as ranges:
                setup = vm.send_one("wog_mithril", "Scenario", records["Scenario"]())
            assert not ranges and setup.mithril and setup.mithrilValue == (500 if setting & 1 else 0)
            for human in (0, 1):
                for gold, bars in ((-57, 2), (0, -1), (0, 0), (2147483640, 2), (12, 2147483647)):
                    e = records["Turn"](phase=1, player=0, day=1)
                    e.players[0].human = human
                    e.wallet.resources[6], e.wallet.resources[7] = gold, bars
                    for day in (1, 2):
                        e.day = day
                        with vm.draws() as ranges:
                            r = vm.send_one("wog_mithril", "Turn", e)
                        amount = min(2147483647, 2147483647 - gold, bars * 100)
                        added = max(0, amount) if setting & 1 and not human else 0
                        assert not ranges and list(r.payment.change) == [0]*6 + [added, 0]
                        gold += added
                        e.wallet.resources[6] = gold
                    e.subject = 1
                    assert not any(vm.send_one("wog_mithril", "Turn", e).payment.change)
    with vm.profile("wog_mithril"):
        for bars in range(1, 6):
            e = records["Enhance"](object=98, choice=-1, balance=bars, owned=1, name=b"Ithaca")
            r = vm.send("Enhance", e)
            rows = 9 if bars >= 3 else 7
            assert actions[r.action] == "terrain" and not r.price
            assert r.prompt == say("136031" if rows == 9 else "136032", Z1="Ithaca", Y2=bars, **{"Z-5": "bar" if bars == 1 else "bars"})
            shown = [bytes(c).split(b"\0")[0] for c in r.choices]
            assert shown == [say(str(136033 + i)) for i in range(rows)] + [say("136090")] + [b""] * (9 - rows)
            for i in range(rows + 1):
                e.choice = i
                r = vm.send("Enhance", e)
                if i == rows:
                    assert actions[r.action] == "skip"
                else:
                    assert (actions[r.action], r.value, r.price) == ("terrain", fields[i], 1 if i < 7 else 3)
            e.noTerrain = 1
            r = vm.send("Enhance", e)
            assert actions[r.action] == "refuse" and r.prompt == say("136030", Z1="Ithaca")
            e.owned = 0
            assert not vm.send("Enhance", e).action
        for i in range(cases):
            res, qty, wait = rng.randrange(7), rng.randrange(1,15), rng.choice([0, rng.randrange(1,36)])
            fire = i % 2
            e = records["MithrilFind"](site=fire, resource=res, amount=qty, interval=wait)
            bars = qty if fire else 0 if not 2 <= qty <= 9 else qty // 2 + 1 if res in (0,2,6) else qty
            roll = rng.randrange(36)
            with vm.draws(*[roll] * (bars > 0 and not wait)) as ranges:
                r = vm.send("MithrilFind", e)
            assert ranges == [(0, piles)] * (bars > 0 and not wait)
            assert (r.bars, r.interval) == ((0, wait-1) if wait else (bars, roll if bars else 0))
            price = costs[res] if i % 2 else 4 + 3 * (res == 6)
            e = records["Enhance"](object=53, current=res, existing=rng.randrange(2), allied=rng.randrange(2),
                                   changing=i%2, balance=rng.randrange(12), name=b"Hole")
            r = vm.send("Enhance", e)
            assert r.action == int(e.allied and not e.existing and e.balance >= price)
            if r.action:
                assert (r.price, r.value) == (price, 7)
                assert r.prompt == say(f"wog.36.mine.{-1 if i%2 else res}", mineName="Hole", cost=price, number=e.balance)
            # Gardens and windmills draw, wheels do not.
            site, roll = rng.choice([2, 3, 4]), rng.randrange(1, freq + 1)
            e = records["MithrilFind"](site=site, amount=qty, bonus=i%2)
            with vm.draws(*[roll] * (site != 4)) as ranges:
                r = vm.send("MithrilFind", e)
            assert ranges == [(1, freq)] * (site != 4)
            assert r.doubled == (i%2 and site != 2)
            assert r.bars == ((5 if site == 2 else qty * (1+i%2)) if site != 4 and roll == freq else 0)
            unit, target = rng.sample(range(0, 112), 2)
            e = records["Enhance"](object=17, level=rng.randrange(7), options=1, allied=1, balance=rng.randrange(1, 8),
                                   evolved=i%2, current=unit, target=target, name=b"Hut")
            r = vm.send("Enhance", e)
            cost = (1 + (e.level>3) + (e.level>5)) * (1+i%2)
            assert r.price == (cost if e.balance >= cost else 0)
            if r.price:
                assert r.prompt == say(f"wog.36.dwelling.{int(cost > 1)}", objName="Hut", monName=creature(unit),
                                       upgMonName=creature(target), cost=cost, number=e.balance)
            # The entire Conflux costs four bars regardless of its first creature.
            e.object, e.current = 20, 112
            r = vm.send("Enhance", e)
            assert r.price == (4 if e.balance >= 4 else 0)
            e = records["University"](human=i%2, gold=rng.choice([2999, 3000]))
            e.offered[:] = rng.sample(range(28),4)
            e.skill[:] = [rng.randrange(4) for _ in range(28)]
            r = vm.send("University", e, first=-1, second=-1)
            eligible = [n for n in e.offered if e.skill[n] == 1]
            assert [r.first,r.second] == (eligible+[-1,-1])[:2]
            assert r.price == (3000 if e.human and eligible else 0)
            if r.price:
                assert r.prompt == say("136063" if e.gold == 3000 else "136062")
                assert bool(r.choice) == (len(eligible) > 1)
        for shrine, extra in [(88, 0), (88, 1), (89, 0), (90, 0)]:
            level = shrine - 87 + extra
            # The shuffle for seed 141494689 draws the current spell 10 first,
            # then Titan's Lightning Bolt before the eligible 32 and 16.
            e = records["Enhance"](object=shrine, nearHero=1, visited=1, current=10, roll=141494689,
                                   level=level, balance=level - 1)
            e.allowed[10] = e.allowed[57] = True
            with vm.draws() as ranges:
                assert not vm.send("Enhance", e).action and not ranges
            e.balance = level
            for expected in (-1, 16, 32):
                if expected >= 0:
                    e.allowed[expected] = True
                with vm.draws() as ranges:
                    r = vm.send("Enhance", e)
                    assert not ranges
                if expected < 0:
                    assert not r.action
                else:
                    assert actions[r.action] == "shrine" and r.price == level and r.value == expected
                    assert r.prompt == say(str(136026 + level), Z1="spell 10", Y2=level)
        for bars in range(4):
            r = vm.send("MithrilInfo", records["MithrilInfo"](balance=bars))
            name = say(f"wog.36.description.{int(bars > 1)}").decode()
            assert r.notice == say("wog.36.description.msg", number=bars, name=name) + say("wog.36.description.question")
            assert r.prices == say("wog.36.description.std")
        for place, locked, prefix in [(53, 0, b"Upgraded "), (53, 1, b"Protected "), (104, 0, b"Upgraded "),
                                      (109, 0, b"Upgraded "), (112, 0, b"Upgraded "), (98, 1, b"")]:
            e = records["AdventureLook"](phase=schema.lookPhase.names.split().index("prefix"),
                                         object=place, locked=locked, improved=True)
            assert vm.send("AdventureLook", e).prefix == prefix
            e.popup = True
            assert vm.send("AdventureLook", e).prefix == (b"" if place == 53 else prefix)
            e.improved = False
            assert not vm.send("AdventureLook", e).prefix
            e.improved, e.phase = True, schema.lookPhase.names.split().index("suffix")
            assert not vm.send("AdventureLook", e).prefix
    with vm.profile("wog_mithril 2", "trainer_tile_hint 1"):
        e = records["AdventureLook"](phase=schema.lookPhase.names.split().index("prefix"),
                                     hero=-1, city=-1, object=104, improved=True)
        assert not vm.send("AdventureLook", e).prefix
        e.phase = schema.lookPhase.names.split().index("suffix")
        assert vm.send("AdventureLook", e).suffix
        e.active = -1
        assert not vm.send("AdventureLook", e).suffix


def neutral_city(vm, ref, rng, cases):
    script = ref.script("wog_neutral_town")
    tiers = {(int(i),int(j)):int(u) for i,j,u in re.findall(r"UN:T8/(\d)/(\d)/(\d+);",script)}
    assert len(tiers) == 14
    high = {u for (tier, _), u in tiers.items() if tier >= 4} | {113,125,120,121,130,131}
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
        # Follow the original's own variables through its calls of FU6106.
        y, squares, calls = {9:1}, [], 0
        body = script[script.index("!!UN:P133/?y9"):script.index("!?FU6100;")]
        sites = [int(x) for x in re.findall(r"!!VRy2:S(\d+);", body)]
        assert "!!VRy9:S1 T19;" in script and "!!VRy1&x1=1:S0 R99;" in script
        for draws in (1,20):
            with vm.draws(draws,*range(draws)) as ranges:
                order = vm.send("SettlementOrder",records["SettlementOrder"](policy=policy))
            assert list(order.sites)==sites
            assert ranges==[(1,20)]+[(0,99)]*draws and vm.apart==[0]
        for line in body.splitlines():
            line = line.split("//")[0]
            for i,v in re.findall(r"!!VRy(\d+):S(\d+);",line):
                y[int(i)] = int(v)
            if "!!VRv900:C" in line:
                squares = [int(v) for v in re.search(r"C([-\d/]+);",line).group(1).split("/")]
            call = re.search(r"DO6106/1/y1/1:P0/y2/y(\d)/y(\d)/y(\d)/y(\d)/y7/y8/y9",line)
            if not call:
                continue
            plain, move, upgraded, up_move = (y[int(i)] for i in call.groups())
            for dwellings, roll in itertools.product(range(2),range(4)):
                e = records["Settlement"](site=y[2],policy=policy)
                e.policy.dwellings = dwellings
                with vm.draws(roll) as ranges:
                    r = vm.send("Settlement",e,site=-1,unit=-1)
                last = dwellings and roll == 3
                assert ranges == [(0,3)] and r.move == (up_move if last else move), y[2]
                assert (r.site,r.unit) == ((upgraded,y[8]) if last else (plain,y[7])), y[2]
                selected = squares[6:] if last else squares[:6]
                assert list(r.squares) == [{0:0,1:1,-1:2}[v] for v in selected], y[2]
                assert r.guards == (r.unit in high), y[2]
            calls += 1
        assert calls == 23
        for id in range(128,136):
            r = vm.send("Champion",records["Champion"](hero=id,policy=policy),kind=-1)
            assert r.kind == [4,0,0,5,4,0,1,0][id-128] and not r.title and r.detail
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
            e = records["HeroStart"](hero=int(h), loading=1)
            assert vm.send("HeroStart",e).primary[:] == list(map(int,stats))
        for h,kind,amount in bonuses:
            e = records["LegacyBonus"](hero=int(h))
            property_name = {"7":"mana","9":"experience","21":"gold","65":"movement"}[kind]
            if h == "29" and kind == "65":
                # Script 41 line 462 names gold but passes the code for movement.
                property_name = "gold"
            assert getattr(vm.send("LegacyBonus",e),property_name) == int(amount)
        for phase in range(6):
            for t in (1,14,15,16,21,22,23,100):
                e = records["Turn"](day=t,phase=phase,player=-1 if phase in (0,5) else 0)
                for enhanced in (False,True):
                    e.policy.enhanced = enhanced
                    result = vm.send_one("wog_rebalanced_factions","Turn",e).creature
                    steps = ((t>=15)+(t>=22)) if phase in (0,5) and not enhanced else 0
                    assert (result.unit,result.hp,result.gold) == (109 if steps else 0,20*steps,25*steps)
        for _ in range(cases):
            e=records["HeroStart"](hero=rng.randrange(16,32), random=rng.randint(0,1), loading=1)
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
        # The conditions of lines 44 to 153, in their order.
        words=texts.strings(ref.sources("wog_rebalanced_factions")[0].with_suffix(".ert"))
        options={"39":"specialty","67":"neutral","203":"estates","191":"estatesII","216":"resistance",
                 "210":"resistanceII","205":"learning","202":"eagle","103":"eagle"}
        rules,outer=[],""
        for line in script.split("[CREATURE TWEAKS]")[0].splitlines():
            if line.startswith("!!if&"): outer=line[5:-1]+"/"
            elif line.startswith("!!en"): outer=""
            elif rule:=re.match(r"\s*!!VRz-1&(.*):([S+])z(\d+);",line):
                rules.append(((outer+rule[1]).split("/"),rule[2],words[int(rule[3])]))
        assert len(rules)==105
        for h in range(156):
            for _ in range(8):
                e=records["HeroNote"](hero=h)
                for name in set(options.values()): setattr(e.policy,name,rng.randrange(2))
                expected=words[137000]
                for conditions,how,text in rules:
                    met=True
                    for c in conditions:
                        left,op,right=re.match(r"(.*?)(<>|>=|<=|=)(\d+)$",c).groups()
                        value=h if left=="(hero)" else getattr(e.policy,options[re.search(r"\d+",left)[0]])
                        right=int(right)
                        met&={"=":value==right,"<>":value!=right,">=":value>=right,"<=":value<=right}[op]
                    if met: expected=text if how=="S" else expected+text
                assert vm.send("HeroNote",e).notice.decode("cp1252")==expected,h
        spec=records["Champion"](hero=135)
        r=vm.send("Champion",spec,kind=-1)
        assert r.kind==-1 and not r.title and r.detail.decode("cp1252")==words[137115]
        for u in (45,101,44):
            e=records["Description"](kind=0,id=u)
            assert vm.send("Description",e,text=b"One.").text==(b"One.Shoots twice." if u!=44 else b"One.")
    with vm.profile("wog_rebalanced_factions 2"):
        for phase in (0,5):
            e = records["Turn"](day=22,phase=phase,player=-1)
            assert not vm.send_one("wog_rebalanced_factions","Turn",e).creature.hp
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
        aim, shot, harm, blow, answer, curse, rest = range(7)
        def instinct(step,unit,**values):
            e=records["Instinct"](step=step,unit=unit,living=True,**values)
            return vm.send("Instinct",e,spell=-1,effect=-1)
        for u,spell,chance in [(74,45,10),(75,45,20),(100,73,10),(101,73,20),
                               (170,78,100),(171,21,100),(58,73,20),(60,74,10),
                               (61,74,20),(80,54,20),(26,71,20),(27,70,20),(82,21,20),
                               (132,16,20),(133,15,20),(40,17,20),(83,80,20),(108,1,20),(68,50,20)]:
            shoots=u in (74,75,100,101,170,171)
            for n in range(100):
                r=instinct(shot if shoots else blow,u,count=32,roll=n)
                assert r.spell == (spell if n<chance else -1)
                assert r.hold == (n<chance and not shoots and u not in (26,58,68))
                assert instinct(aim,u,count=32,roll=n).hold == (n<chance and not shoots and u not in (58,108))
        for u,answered in ((82,31),(132,127),(133,191),(40,31),(83,3),(58,3)):
            assert instinct(answer,u,count=32).power == answered
        # The level of a power against Anti-Magic and the Dragons.
        for u,level in ((60,4),(61,4),(80,2),(26,6),(27,3),(82,3),(40,2),(83,6),(68,4)):
            for ward,guard in enumerate((0,3,3,4,5)):
                assert (instinct(blow,u,count=1,ward=ward).spell<0) == (level<=guard)
            for other,guard in ((26,3),(27,4),(83,5),(121,5),(151,5),(155,5)):
                assert (instinct(blow,u,count=1,other=other).spell<0) == (level<=guard)
        assert instinct(curse,141).note and instinct(curse,141,fireproof=True).spell<0
        assert instinct(curse,141).by == instinct(blow,68).by == 2  # Direct application.
        assert instinct(answer,68).by == 1 and instinct(answer,68).effect == -1
        for u in (74,75):
            assert instinct(shot,u).by == 1
        for u in (132,133):
            assert instinct(blow,u).by == instinct(answer,u).by == 1
        assert instinct(shot,171,count=1).power == 1
        assert instinct(shot,171,count=8).power == 4
        for step in (aim, blow, answer):
            for kind in (0, 112, 115, 123, 129, 130):
                for fire in (True, False):
                    r = instinct(step,133,count=1,kind=kind,fireproof=fire)
                    applies = not fire and kind in (0,130)
                    assert (bool(r.hold) if step == aim else r.spell == 15) == applies
        for unit,heal in ((110,20),(111,30)):
            for roll in range(10):
                assert instinct(rest,unit,wounds=5,luck=roll).heal == (heal if roll<5 else 0)
                assert not instinct(rest,unit,luck=roll).heal
        for low in (1,30):
            with vm.draws(low) as ranges:
                r=instinct(rest,144,count=1,initial=2)
            assert ranges==[(1,30)] and r.revive and r.wound==low
        assert not instinct(rest,144,count=2,initial=2).revive
        for _ in range(cases):
            hit=rng.randrange(2**30)
            unit=rng.choice((69,0,66))
            r=instinct(harm,unit,other=69,count=hit)
            assert r.halve == (unit!=69 and hit>0) == bool(r.note)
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
            if e.ability==4 or e.subject in (56,62,146):
                assert r.commander==16*(e.subject==146 and e.ability==1) and r.hp==r.damage==0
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
        for bits in range(16):
            damage,hostile,mass,once=(bits>>i&1 for i in range(4))
            e=records["AutomaticSpell"](original=17,spell=17,level=2,damage=damage,hostile=hostile,
                casterSpell=mass,atOnce=once)
            assert vm.send("AutomaticSpell",e).side == (2 if damage or hostile else 1 if mass or once else 0)
        for ability,subject,kind in ((4,12,1),(4,146,-1),(1,12,-1),(0,12,-1)):
            e=records["Champion"](hero=3,ability=ability,subject=subject)
            r=vm.send("Champion",e,kind=-1)
            assert (r.kind,r.target,r.afterMap)==((1,12,True) if kind==1 else (-1,0,False))
        def note(**fields):
            e=records["HeroSheet"](view=6,hero=b"Gem",level=fields.pop("level",0))
            e.detail=records["HeroDetail"](name=b"Gem",base=b"Old.",**{"upgrade":-1,"spell":-1,**fields})
            return vm.send("HeroSheet",e,pages=1).detail.text.decode()
        table="Gem's level and stats affect all\n%s under %s command:\nAttack: {+%d%%}\nDefense: {+%d%%}"
        assert note(ability=1,subject=12,upgrade=13,tier=5,level=13,female=1)==(
            table % ("{units 12} and {units 13}","her",10,10)+"\nDamage: {+6}\nHealth: {+51%}\nSpeed: +1")
        assert note(ability=1,subject=56,tier=0,level=2)==table % ("{units 56}","his",10,10)+"\nSpeed: +1"
        assert note(ability=1,subject=146)==note(ability=2,subject=6)==note(ability=0,subject=3)=="Old."
        assert "{Fly}" not in note(ability=0,subject=5)
        assert "Gem adds {21 mana}" in note(ability=0,subject=8,level=4)
        assert "Gem reduces {12 mana}" in note(ability=0,subject=26,level=0)
        assert "all 1st" in note(ability=0,subject=11).lower()
        assert "{spell 44} on all allied" in note(ability=0,subject=1)
        assert "{spell 42} on all enemy" in note(ability=0,subject=14)
        text=note(ability=3,subject=19,spell=15,frequency=28)
        assert text.startswith("Old.\n\nRandomly") and "{spell 15}" in text and text.endswith("1 of {28}.")
        assert note(ability=3,subject=19,spell=15,frequency=28,chance=7).endswith("At the moment it is 1 of {7}.")
    with vm.profile("wog_specialization","wog_commanders"):
        assert "{Fly}" in note(ability=0,subject=5) and "{Death Stare}" in note(ability=0,subject=24)
        assert vm.send("Specialist", records["Specialist"](ability=1, subject=146)).commander == 16
        assert note(ability=1, subject=146) == "Old.\n\nCommander of this hero can {Shoot}."
        assert "{Shoot}" not in note(ability=1, subject=12, tier=3)
    with vm.profile("wog_specialization","es_creature_specialists"):
        for hero in (131,143,144,155):
            e=records["Champion"](hero=hero,ability=4,subject=115)
            r=vm.send("Champion",e,kind=-1)
            assert (r.kind,r.afterMap)==((1,True) if hero<=143 else (-1,False))
        e=records["Specialist"](ability=1,subject=12,hp=100,level=5,tier=3)
        # No text: the game keeps its own.
        assert vm.send("Specialist",e).hp==0 and note(ability=1,subject=12,tier=3)==""


def war_machines(vm,ref,rng,cases):
    def tent_order(tents, cast=False, **fields):
        e=records["BattleAction"](stage=2 if cast else 5, order=1 if cast else 0)
        e.actor.unit,e.actor.count,e.actor.life=147,tents,1
        e.aid=records["BattleAid"](**fields)
        return e

    def treatment(e):
        for module, _ in vm.order("BattleAction"):
            r=vm.send_one(module,"BattleAction",e)
            if r.prepare:
                e.treatment=r.treatment
        return e.treatment

    # Both callers of WOG_GetMaxPrimarySkillValue see prima in the GEM profile.
    for extra,limit in (((),99),(("gem_fixes",),249)):
        with vm.profile("wog_war_machines_2","wog_artifact_boost",*extra):
            for defense in (99,100,127,128,249,250):
                effective=defense if defense<=limit else 0
                tent=tent_order(2,defense=defense,skill=1,wounded=1)
                with vm.draws(1,25) as ranges:
                    assert treatment(tent).power==52+2*min(defense,limit)
                assert ranges==[(1,25)]*2
                week=records["Turn"](phase=1,day=8,weekday=1,subject=1)
                week.hero.inspected,week.hero.raw[1]=1,defense
                week.hero.inventory.body[:]=[92,92]+[-1]*17
                week.hero.inventory.pack[:]=[-1]*64
                gift=vm.send_one("wog_artifact_boost","Turn",week).join
                assert (gift.units[0],gift.amounts[0])==(103,2*(1+effective//10))

    for modules in (("wog_war_machines_1","wog_war_machines_2"),
                    ("wog_war_machines_2","wog_war_machines_1")):
        with vm.profile(*modules):
            for skill in range(4):
                e = records["MachineStack"](machine=3, amount=0, skill=skill, attack=4, defense=5)
                stack = vm.send("MachineStack",e)
                assert stack.count == stack.full == skill
                assert stack.shots == (2**skill if skill else 0)
                if skill:
                    assert (stack.health,stack.low,stack.high) == (250,5,19)
                e.away = 1
                stack = vm.send("MachineStack",e)
                assert stack.count == skill and stack.shots == 0

    for option in (1,2,3):
        module="wog_war_machines_"+str(option)
        script=ref.script(module)
        with vm.profile(module):
            config=vm.send("MachineRules")
            assert (config.levels,config.field,config.numbers)==(option==1,option==2,option==3)
            assert list(config.prices)==([0]*3 if option==1 else [1000]*3 if option==2 else [1500,750,750])
            if option != 3:
                field=vm.send("Creature",records["Creature"](id=124))
                assert (field.fight,field.cost[6],field.attack,field.defense)==(650,1000,10,10)
                assert (field.hitPoints,field.shots)==((500,2) if option==1 else (250,24))
            for _ in range(cases):
                level,owned,skill,count=rng.randint(1,74),rng.randint(1,40),rng.randrange(4),rng.randint(1,12)
                attack,defense=rng.randrange(100),rng.randrange(100)
                spec=rng.randrange(2)
                machine=rng.randrange(4)
                e=records["MachineStack"](machine=machine,skill=skill,amount=count if machine!=3 else 0,attack=attack,
                    defense=defense,owned=owned,level=level,trained=spec)
                stack=vm.send("MachineStack",e,count=count if machine!=3 else 0)
                # Only the third rule draws again after a hero spell.
                def tent(*draws,**fields):
                    with vm.draws(*draws) as ranges:
                        e=tent_order(**dict(dict(level=level,owned=owned,skill=skill,tents=count,
                            defense=defense,specialist=spec,wounded=1),**fields))
                        if e.stage==2:
                            e.treatment.power=77
                            e.treatment.reroll=77 if option==3 else 0
                        r=treatment(e)
                    assert r.reroll==(r.power if option==3 else 0)
                    return r,r.power,list(ranges)
                if option==1:
                    assert "WOG_54_UPGRADE_LIMIT" in script
                    full=(skill+owned)*20+80
                    base=(skill+1)*full//4
                    assert tent()[1]==base+(count-1)*base//10 and tent(cast=1)[1]==77
                    if machine==3 and skill:
                        assert (stack.count,stack.health,stack.shots)==(1,500+skill*skill*50+50*level,2**skill)
                    if machine==0:
                        assert (stack.damagePercent,stack.health)==(full,200+owned*50)
                        speed=rng.randint(1,9)
                        done=vm.send("MachineDone",records["MachineDone"](machine=0,skill=skill,unit=12,count=count,
                                                                        speed=speed),speed=speed)
                        slows=skill>0 and speed>1
                        assert done.speed==(max(1,speed-skill) if slows else speed) and not done.fireball
                        assert done.note==((b"units 12 slow down!" if count>1 else b"unit 12 slows down!") if slows else b"")
                    if machine==2:
                        assert stack.mana==0
                    if machine==1:
                        assert (stack.mana,stack.health)==(owned,90+owned*10)
                    if machine!=3:
                        used=rng.randrange(4)
                        gold=rng.randrange(20000)
                        e=records["StockOrder"](phase=0,slot=machine,human=True,heroLevel=level,used=used,name=b"Adela")
                        e.wallet.resources[6]=gold
                        offer=e.offers[machine]
                        offer.built,offer.counter,offer.owned,offer.level=True,1,1,owned
                        offer.skill,offer.machine,offer.price[6]=skill,machine,1000
                        offer.title,offer.building=b"Ballista",b"Smithy"
                        r=vm.send_one(module,"StockOrder",e)
                        cost=1000*(owned+1)//(5,4,3)[machine]
                        bought=int(used<3 and level>owned and gold>=cost)
                        assert r.action==1 and r.cost==cost and r.quantities[machine]==bought
                        assert r.payment.change[6]==-cost*bought
                        text=r.text.decode()
                        assert text.startswith("{Smithy}\n\nUpgrade Adela's") and ("tomorrow" in text)==(used==3)
                        assert ("too low" in text or "to low" in text)==(used<3 and level<=owned)
                        assert ("money" in text)==(used<3 and level>owned and gold<cost)
                        e.step=1
                        assert bool(vm.send_one(module,"StockOrder",e).text)==bool(bought)
                        e.human,e.phase,e.step=False,1,0
                        r=vm.send_one(module,"StockOrder",e)
                        assert r.quantities[machine]==max(0,min(level-owned,3-used))
                        assert not any(r.payment.change)
                    done=vm.send("MachineDone",records["MachineDone"](machine=3,skill=skill,speed=5),speed=5)
                    assert done.fireball and done.speed==5
                    e=records["MachineNote"](machine=machine,level=owned,heroLevel=level,skill=skill,name=b"Adela",
                                             title=b"Cart",old=b"Old.",mana=33)
                    notes=[]
                    for kind in range(4):
                        e.kind=kind
                        notes.append(vm.send("MachineNote",e).text.decode())
                    assert notes[0]=="Cart level: %d"%(skill if machine==3 else owned)
                    assert notes[3].startswith("Old.\n") == (machine!=3) and ("33" in notes[3] or machine!=1)
                    assert "Do you wish to {Disable}?" in notes[2] and "\n\n" in notes[1]
                elif option==2:
                    assert "WOG_55_PlaceCatapult" in script
                    if machine==3 and skill:
                        assert (stack.count,stack.high)==(skill,attack+defense+10)
                    rolls=[rng.randint(1,25) for _ in range(count)]
                    _,power,ranges=tent(*rolls)
                    assert power==sum(rolls)*(skill+1)+count*defense and ranges==[(1,25)]*count
                    assert tent(wounded=0)[1]==0 and tent(cast=1)[1]==77
                    assert tent(*rolls,defense=100)[1]==sum(rolls)*(skill+1)+count*99
                    e=records["MachineHit"](machine=3,count=count,level=level,targets=2)
                    limit=min(74,level*count//2)
                    for roll in (0,limit,min(99,limit+1)):
                        with vm.draws(roll) as ranges:
                            hit=vm.send("MachineHit",e)
                        assert hit.slain==(roll<=limit) and bool(hit.note)==(roll<=limit) and list(ranges)==[(0,99)]
                    e.targets=1
                    assert not vm.send("MachineHit",e).slain
                else:
                    assert "WOG_73_BattleFunc_CalculateHealingPower" in script
                    if machine!=3:
                        e=records["MachineNumber"](machine=machine,amount=count,owned=owned)
                        assert vm.send("MachineNumber",e,count=count).count==count+owned-1
                        crowd=rng.randrange(1,10**6)
                        e.crowd=crowd
                        assert vm.send("MachineNumber",e,count=count).count==count+max(1,crowd//750)
                        e.bank=1
                        assert vm.send("MachineNumber",e,count=count).count==count
                    low,high=(skill+1+2*spec*level)*count,((skill+1)*25+2*spec*level)*count
                    r,power,ranges=tent(high,cast=1)
                    assert (power,r.low,r.high)==(high,low,high) and ranges==[(low,high)]
                    assert r.machines and r.reroll==high
                    stock=rng.randrange(151)
                    built,factory,first=rng.randrange(2),rng.randrange(2),rng.randrange(2)
                    e=records["StockOrder"](phase=4,day=1 if first else 8,town=-1 if factory else 0)
                    offer=e.offers[0]
                    offer.counter,offer.built,offer.stock=(3 if factory else 1),built,stock
                    r=vm.send_one(module,"StockOrder",e)
                    old=0 if first else stock
                    assert r.action==4 and r.quantities[0]==(2 if factory else 1 if not built else old+2 if old<=148 else old)
                    yard,visit,gold=rng.randrange(2),rng.randrange(2),rng.randrange(100000)
                    offer.counter,offer.price[6],offer.room=1+yard,1500,1000000
                    e.phase,e.town,e.slot,e.day=(1 if visit else 3),0,-1,3
                    e.wallet.resources[6]=gold
                    r=vm.send_one(module,"StockOrder",e)
                    assert r.action==3 and r.quantities[0]==(min(stock,gold//1500) if built else 0)
                    assert r.payment.change[6]==-1500*r.quantities[0]
                    note=vm.send("TentNote",records["TentNote"](low=2,high=50,few=0,many=0)).text
                    assert b"2-50" in note and b"0-0" not in note
                    e=records["MachineCount"](name=b"Adela",count=owned,title=b"Ballistas")
                    assert vm.send("MachineCount",e).text==b"Adela has {%d} Ballistas"%owned
    # Upgrades run before the purchase listener regardless of profile order.
    one,three="wog_war_machines_1","wog_war_machines_3"
    for modules in ((one,three),(three,one)):
        with vm.profile(*modules):
            assert [name for name,_ in vm.order("StockOrder")]==[one,three]
            e=records["StockOrder"](phase=1,slot=-1,heroLevel=12,day=3)
            e.wallet.resources[6]=1500
            e.wallet.resources[0]=1
            for index in (0,1):
                line=e.offers[index]
                line.counter,line.machine,line.built=2-index,index,True
                line.stock,line.owned,line.room,line.level=2,1,100,1
                line.price[6]=1500 if index==0 else 750
            e.offers[1].price[0]=1
            r=vm.send_one(one,"StockOrder",e)
            assert list(r.quantities)==[3,0,0] and not any(r.payment.change)
            r=vm.send_one(three,"StockOrder",e)
            assert list(r.quantities)==[0,1,0] and (r.payment.change[0],r.payment.change[6])==(-1,-750)
            e.phase=3
            r=vm.send_one(three,"StockOrder",e)
            assert list(r.quantities)==[1,0,0] and r.payment.change[6]==-1500
            e.visitor=e.garrison=True
            assert vm.send_one(three,"StockOrder",e).action==0
            e.garrison=False
            e.day=4
            assert vm.send_one(three,"StockOrder",e).action==0
            e.human,e.slot,e.phase=True,1,0
            assert vm.send_one(three,"StockOrder",e).action==2
            e.step,e.offers[1].selected=2,1
            r=vm.send_one(three,"StockOrder",e)
            assert list(r.quantities)==[0,1,0] and (r.payment.change[0],r.payment.change[6])==(-1,-750)

    # A single Catapult stack and one treatment from the combined options.
    # Option 73 sets the purchase prices and redraws only its own contribution.
    with vm.profile(*["wog_war_machines_"+str(option) for option in (1,2,3)]):
        config=vm.send("MachineRules")
        assert config.levels and config.field and config.numbers and list(config.prices)==[1500,750,750]
        field=vm.send("Creature",records["Creature"](id=124))
        assert (field.hitPoints,field.shots)==(250,24)
        direct=vm.send("MachineStack",records["MachineStack"](machine=3,amount=1,trained=1))
        assert (direct.penetration,direct.noRange)==(50,True)
        for skill in (1,2,3):
            e=records["MachineStack"](machine=3,skill=skill,attack=4,defense=5,level=6)
            stack=vm.send("MachineStack",e)
            assert (stack.count,stack.shots,stack.health,stack.low,stack.high)==(skill,2**skill,250,5,19)
            e.away=1
            assert vm.send("MachineStack",e).count==skill
            # TrainerX 2048 gives troops. The existing Catapults get their HP
            # under option 54, but only a new field machine gets option 55.
            e.away,e.amount=0,4
            troops=vm.send("MachineStack",e,count=4)
            assert (troops.count,troops.health,troops.shots,troops.high)==(4,800+50*skill*skill,0,0)
            base=(skill+1)*((skill+2)*20+80)//4
            assert vm.order("BattleAction")==[("wog_war_machines_1",240),
                ("wog_war_machines_2",230),("wog_war_machines_3",50)]
            e=tent_order(3,level=6,owned=2,skill=skill,defense=5)
            with vm.draws(40) as ranges: r=treatment(e)
            held=base+2*base//10
            low,high=(skill+1)*3,(skill+1)*75
            assert (r.power,r.reroll,r.low,r.high)==(held+40,40,held+low,held+high)
            assert list(ranges)==[(low,high)]
            e=tent_order(3,level=6,owned=2,skill=skill,defense=5,wounded=1)
            with vm.draws(1,2,3,40) as ranges: r=treatment(e)
            held+=6*(skill+1)+15
            assert (r.power,r.reroll,r.low,r.high)==(held+40,40,held+low,held+high)
            assert list(ranges)==[(1,25)]*3+[(low,high)]
            e.stage,e.order=2,1
            with vm.draws(39) as ranges: r=treatment(e)
            assert (r.power,r.reroll,r.low,r.high)==(held+39,39,held+low,held+high)
            assert list(ranges)==[(low,high)]
            e.stage,e.order=1,6
            assert vm.send_one("wog_war_machines_3","BattleAction",e).command==1
            e.battle.placement=1
            assert not vm.send_one("wog_war_machines_3","BattleAction",e).command



def guilds_and_cards(vm,ref,rng,cases):
    script=ref.script("wog_freelancers")
    divisor=int(re.search(r"VRy7:Sy5 \*y3 :(\d+)",script)[1])
    with vm.profile("wog_freelancers","wog_tavern_gambling"):
        for i in range(cases):
            e=records["Contracts"]()
            e.units[:]=[rng.randrange(2) for _ in range(197)]
            # The original shuffles the whole list and takes the last six.
            pool=[u for u in range(197) if e.units[u] and u not in (122,124,126,128)
                  and not (145<=u<150 or 160<=u<=163 or 174<=u<=191)]
            places=[rng.randint(n,len(pool)-1) for n in range(len(pool))]
            with vm.draws(*places) as ranges:
                units=vm.send("Contracts",e).offers[:]
            assert ranges==[(n,len(pool)-1) for n in range(len(pool))]
            for n,other in enumerate(places): pool[n],pool[other]=pool[other],pool[n]
            assert units==pool[:-7:-1]
            f=records["Freelancers"](unit=units[0],tier=rng.randrange(7),day=rng.randint(1,365),
                                     price=rng.randrange(20000),one=b"Imp",many=b"Imps")
            r=vm.send("Freelancers",f)
            n=min(4095,max(1,(7-f.tier)**2*f.day//2))
            assert (r.count,r.cost)==(n,f.price*n//divisor)
            assert r.line.decode()==f"{n} {'Imps' if n>1 else 'Imp'} ({r.cost} gold to hire)"
            for topic in range(22):
                talk=vm.send("HirerTalk",records["HirerTalk"](topic=topic,count=n,one=b"Imp",many=b"Imps",
                                                              name=b"Gem",female=1))
                assert talk.text and b"%" not in talk.text
            e=new_visit(98,phase=20,day=9,movement=rng.randrange(300,800),luck=rng.randint(-3,3))
            players,luck,e.choice=rng.randint(2,5),rng.randint(-5,9),rng.randrange(2)
            e.memo[0],e.memo[1],e.wallet.resources[6],e.personal[0]=players,luck,5000,5
            roll,prize,extra=rng.randint(1,100),rng.randrange(9),rng.randint(0,50)
            stake,result=players*(1000 if e.choice else 100),roll+7*luck
            delta,score=((-stake,3) if result<=30 else (-(stake//2),4) if result<=60 else (0,5) if result<=75
                         else (stake,6) if result<=95 else (2*stake,7))
            # The cards (282) and the quarrel (351-357) are drawn with T, the prize with R.
            rolls=[(roll,1,100,1)]
            if result>95: rolls+=[(prize,0,8,0),(0,0,5,0)]
            if result>100:
                unit=rng.choice((122,124,126,128,rng.randrange(120)))
                rolls+=[(unit,0,144,1)]
                if unit>121: rolls+=[(rng.randrange(122),0,121,1)]
                rolls+=[(extra,0,50,1)]
            with vm.draws(*[n[0] for n in rolls]) as ranges:
                r=decision(vm,e)
            assert ranges==[n[1:3] for n in rolls] and vm.apart==[n for n,row in enumerate(rolls) if row[3]]
            assert (r.payment.change[6],r.personal[0],r.artifact)==(delta,score,100+prize if result>95 else -1)
            assert (r.luck,r.movement)==(-e.luck,e.movement-4)
            assert (r.phase==21)==(result>100 and result+extra>140)
            if r.phase == 21:
                e.phase, e.memo[:], e.choice = 22, r.memo[:], 0
                returned = decision(vm,e)
                assert returned.returnPrize and returned.payment.change[6] == -delta
                e.choice = 1
                fight = decision(vm,e)
                assert fight.phase == 23 and not fight.returnPrize and not fight.payment.change[6]


def garrisons(vm,ref,rng,cases):
    script=ref.script("wog_garrisons")
    guards={}
    for var,ground,k,n in re.findall(r"VRy([2345])&y1=(\d)/y6=(\d+):S(-?\d+);",script):
        guards.setdefault(int(ground),{}).setdefault(int(k),{})[int(var)]=int(n)
    assert sum(map(len,guards.values()))==43
    artifacts=[int(n) for n in re.findall(r"VRy5&y1=4/y7=\d+:S(\d+);",script)]
    assert len(artifacts)==16
    sizes=[len(guards[t]) for t in range(8)]
    cast=re.search(r"!\?FU\(WOG_42_SetUpFireWalls\);.*?\n-", script, re.S)[0]
    with vm.profile("wog_garrisons 3"):
        for t,table in guards.items():
            for k,raw in table.items():
                # The original draws for every terrain, one after the other.
                with vm.draws(*[k if t==u else 1 for u in range(8)]) as ranges:
                    r=vm.send("Garrison",records["Garrison"](terrain=t))
                assert ranges==[(1,n) for n in sizes]
                assert (r.wings,r.flanks,r.center,r.line)==tuple(raw[i] for i in range(2,6))
            r=vm.send("GarrisonField",records["GarrisonField"](terrain=t))
            assert {o.id for o in r.rocks}=={int(re.search(fr"VRv2&v1={t}:S(\d+)",script)[1])}
            assert [o.hex for o in r.rocks]==[int(h) for row in re.findall(r"!!DO10861/.*?:Pv1/v2/([\d/]+);",script)
                                              for h in row.split("/")]
            for turn in range(4):
                e=records["GarrisonFight"](terrain=t, round=turn)
                r=vm.send("GarrisonFight",e)
                if turn==0:
                    assert r.mines[:]==[int(n) for n in re.findall(r"Q1/(\d+)/0",script)]
                    assert not (r.sand or r.forget or r.walls[0].hex or r.fields[0] or r.cold[0].hex)
                    continue
                assert r.sand==(32 if t in (1,4) else 0) and r.forget and not r.mines[0]
                walls=[(w.hex,w.mastery) for w in r.walls if w.hex]
                assert walls==([(int(a),int(b)) for a,b in re.findall(r"C13/(\d+)/(\d)/3/0",cast)]
                               if t==7 and turn%2 else [])
                cold=[(w.hex,w.mastery) for w in r.cold if w.hex]
                assert cold==([(int(a),int(b)) for a,b in re.findall(r"C20/(\d+)/(\d)/3/0",script)]
                              if t==3 and turn%2 else [])
                assert r.fields[:]==([43,27,9,179,163,145,114,98,80]
                                     if t in (0,2,5,6) and turn%2 else [0]*9)
        for i in range(cases):
            e=records["GarrisonWeek"]()
            e.count[:]=[rng.randrange(5000) for _ in range(7)]
            assert vm.send("GarrisonWeek",e).add[:]==[max(1,v//20) if v else 0 for v in e.count]
        def loot(*rolls):
            with vm.draws(*(v for v,*_ in rolls)) as ranges:
                r=vm.send("GarrisonLoot",second=-1,artifact=-1)
            assert ranges==[(low,high) for _,low,high in rolls]
            assert r.message==b"Searching the garrison turns up some hidden treasure!"
            return r.first,r.firstCount,r.second,r.secondCount,r.gold,r.artifact
        # Each tuple is a draw and its range in the order of FU10862.
        assert loot((1,1,5),(0,0,6),(4,2,4),(8,5,8),(0,0,1),(625,0,625),(16,1,16))==(0,16,-1,0,1250,-1)
        assert loot((2,1,5),(6,0,6),(2,2,4),(1,0,1),(0,0,625),(16,1,16))==(7,2,-1,0,1250,-1)
        assert loot((3,1,5),(2,0,6),(4,2,4),(5,5,8),(0,0,1),(0,0,6),(4,2,4),(7,3,7),(9,0,625),(1,1,16))==(2,5,0,7,634,-1)
        assert loot((3,1,5),(1,0,6),(4,2,4),(1,0,1),(6,0,6),(3,2,4),(9,0,625),(1,1,16))==(1,4,7,3,634,-1)
        assert loot((5,1,5),(1,0,6),(4,2,4),(0,0,1),(9,0,625),(1,1,16))==(1,4,-1,0,634,-1)
        for i,item in enumerate(artifacts):
            assert loot((4,1,5),(3,0,6),(3,2,4),(1,0,1),(0,0,625),(i+1,1,16))==(3,3,-1,0,625,item)
    for d in range(4):
        with vm.profile(f"wog_garrisons {d}"):
            for size in range(1,8):
                for i in range(1,size+6):
                    for roll in range(3):
                        with vm.draws(roll) as ranges:
                            r=vm.send("PassSite",records["PassSite"](width=size*36,ordinal=i))
                        assert ranges==[(0,2)] and r.antiMagic==(roll==2)
                        assert r.build==(d>0 and i>=(0,size+5,size+2,1)[d]) and r.reset==(i==size+5)


def investments(vm,ref,rng,cases):
    script=ref.script("wog_castle_upgrading")
    income=int(re.search(r"wog_45_goldBonus\^:S(\d+);",script)[1])
    cost=int(re.search(r"wog_45_goldCost\^:S(\d+);",script)[1])
    with vm.profile("wog_castle_upgrading"):
        def project(e):
            return vm.send_one("wog_castle_upgrading", "TownProject", e)

        # 33 wog:337/466, WOG_Player_CheckEnoughResources:834-842.
        # A zero cost never requires paying off a negative balance.
        for bars in (0,-2):
            e=records["TownProject"](step=2, faction=0, slot=0, hall=1, mithril=1)
            e.tiers[0].built, e.tiers[0].growth = 1, 10
            e.tiers[0].price[6]=100
            e.wallet.resources[:]=[5,0,5,0,0,5,5000,bars]
            assert project(e).action == 3
            e.wallet.resources[2]=4
            assert project(e).action == 1
            e.step,e.wallet.resources[2]=0,5
            assert project(e).action == 1
            e.mithril=0
            assert project(e).action == 3
            e.reserve=1000000
            assert project(e).action == 1 and not project(e).increase
            e.step, e.tiers[0].weekBonus = 2, 4
            assert project(e).increase == 3
        for day, computer, locked in ((1,1,0), (2,1,1), (2,0,0)):
            e=records["TownProject"](step=3, day=day, computer=computer, locked=locked)
            with vm.draws() as rolls:
                assert not project(e).action
            assert not rolls
        for i in range(cases):
            slot=rng.randrange(-1,7)
            e=records["TownProject"](step=0 if slot<0 else 2, faction=rng.randrange(9),slot=max(0,slot),
                hall=1,mithril=rng.randrange(2),sale=rng.randrange(2),locked=rng.random()<0.1)
            tier=e.tiers[slot if slot>=0 else 6]
            tier.built,tier.growth=1,rng.randrange(30)
            issued=rng.randrange(20)
            if slot<0:
                issued*=income
                e.reserve=issued
            else:
                tier.issued=issued
            tier.price[:]=[rng.randrange(8) for _ in range(6)]+[rng.randrange(50,6000)]
            e.wallet.resources[:]=[rng.choice((20,50,100,1000)) for _ in range(6)]+[rng.choice((5000,20000,10**7)),rng.randrange(30)]
            r=project(e)
            counts=[0]*8
            rare=next((k for k in (1,3,4,5) if tier.price[k]),0)
            if slot<0:
                n=issued//income+5
                counts[6]=n*cost
                if e.mithril:
                    counts[7]=n
                else:
                    counts[0]=counts[2]=counts[rare or (5,4,5,1,1,3,4,3,1)[e.faction]]=n
                assert r.increase==income
            else:
                growth=min(max((tier.growth+1)//2,1),10)
                n=issued//growth+1
                for idx in (0,2):
                    counts[idx]=tier.price[idx] if tier.price[idx]>=5 else 5*n
                if rare:
                    counts[rare]=tier.price[rare]*growth*5
                counts[6]=tier.price[6]*growth*5*n*(1+e.sale)//100*100
                assert r.increase==growth
            assert r.cost[:]==counts and r.slot==slot
            rich=all(a>=b for a,b in zip(e.wallet.resources,counts))
            assert (r.action==3)==(rich and not e.locked)
            text=r.message.decode("cp1252")
            assert ("already been improved today" in text)==bool(e.locked)
            assert ("have enough resources" in text)==(not e.locked and not rich)
            assert "@" not in text and f"by {{{income} gold.}}"*(slot<0) in text
            # 509: one draw for the chance, a second one only for a dwelling.
            f=records["TownProject"](step=3,hall=rng.randrange(2),day=2,computer=1)
            for row in f.tiers:
                row.built,row.growth=rng.randrange(2),rng.randrange(30)
            chance,level=rng.choice((rng.randint(1,1000),rng.randint(1,200),50,51,150,151)),rng.randrange(7)
            draws=[chance]+[level]*(50<chance<=150)
            with vm.draws(*draws) as ranges:
                r=project(f)
            assert ranges==[(1,1000),(0,6)][:len(draws)] and (r.action in (4,5))==(chance<=150)
            if chance<=50 and f.hall: assert (r.action,r.slot,r.increase)==(5,-1,income)
            elif 50<chance<=150 and f.tiers[level].built:
                assert (r.action,r.slot,r.increase)==(5,level,min(10,max(1,(f.tiers[level].growth+1)//2)))
            else: assert r.action in (0,4) and not r.increase
        for built,locked in itertools.product((0,1),(0,1)):
            e=records["TownProject"](step=1,locked=locked)
            e.tiers[3].built=built
            text=project(e).message.decode("cp1252")
            assert ("Select the type" in text)==bool(built) and ("already been improved" in text)==bool(built and locked)
            e.step=0
            assert "{City Hall} must be built" in project(e).message.decode("cp1252")


def espionage(vm,ref,rng,cases):
    script=ref.script("wog_espionage")
    tiers,levels={},{}
    for clause,level in re.findall(r"VRy1&y1=([^;:]+):S([1-7]);",script):
        for unit in re.findall(r"\d+",clause):
            tiers.setdefault(int(unit),int(level))
    for clause,level in re.findall(r"VRy5\|(vx1=[^:]+):S([1-5]);",script):
        for spell in re.findall(r"vx1=(\d+)",clause):
            levels[int(spell)]=int(level)
    assert tiers.get(92)==4 and len(levels)==69 and 57 not in levels
    chances=dict(map(lambda m:(int(m[0]),int(m[1])),re.findall(r"VRy6&y5=(\d)/v2106<(\d+):S1",script)))
    assert chances=={1:81,2:71,3:61,4:51,5:41}
    assert 91 not in tiers
    tiers[91],tiers[92]=4,5
    actions="report resource scroll garrison dwelling sabotage".split()
    shield=[(1,21)]*5
    def assign(event):
        return vm.send_one("wog_espionage","HeroAssignment",event)

    def resolve(target):
        return assign(records["HeroAssignment"](stage=3,target=target,task=target.action+4)).outcome

    with vm.profile("wog_espionage"):
        click=records["HeroCommand"](skill=3,mastery=2,held=-1,down=True)
        assert vm.send_one("wog_espionage","HeroCommand",click).action
        for field,value in (("right",1),("view",2),("part",1),("owner",1),("held",0),("mastery",0)):
            bad=records["HeroCommand"].from_buffer_copy(click)
            setattr(bad,field,value)
            assert not vm.send_one("wog_espionage","HeroCommand",bad).action
        # Base creatures 91/92 have tiers four/five. New creatures use
        # their supplied tier, not their number. Keep explicit neutral ranks.
        for unit in range(197):
            e=records["TownTarget"](action=3,success=24)
            e.units[3],e.counts[3]=unit,100
            e.tiers[3]=tiers[unit] if unit<112 else 3
            with vm.draws(1,1,1,1,1,3):
                assert resolve(e).left==100-20//tiers.get(unit,3), unit
        for fort,affiliation,town in itertools.product(range(4),(-1,0,8),(0,8)):
            e=records["TownTarget"](town=town,affiliation=affiliation,fort=fort)
            with vm.draws(10,10,10,10,10):
                assert resolve(e).exposure==50+5*fort-10*(affiliation==town)
        for exposure in (80,81,95,96):
            e=records["TownTarget"](affiliation=-1,attempts=1)
            with vm.draws(19,19,19,19,exposure-76):
                r=resolve(e)
            assert (r.resources,r.lost,r.attempts)==(exposure<=80,exposure>95,int(exposure<=95))
        for i in range(cases):
            what=actions[i%5]
            e=records["TownTarget"](action=actions.index(what),affiliation=rng.randrange(-1,9),
                town=rng.randrange(9),fort=rng.randrange(4),guard=rng.randrange(2),
                success=rng.randrange(42),attempts=rng.randrange(9),index=rng.randrange(7),
                available=rng.choice((0,2,rng.randrange(20000))),spell=rng.randrange(70))
            for j in range(7):
                e.units[j]=rng.randrange(-1,197)
                e.counts[j]=0 if e.units[j]<0 else rng.randrange(1,60)
                e.tiers[j]=tiers[e.units[j]] if 0<=e.units[j]<112 else rng.randrange(11)
            dice=[rng.randint(1,21) for _ in range(5)]
            slot=rng.randrange(7)
            with vm.draws(*dice,*[slot]*(what=="garrison")) as ranges:
                r=resolve(e)
            assert ranges==shield+[(0,6)]*(what=="garrison")
            attempts=e.attempts+(what!="report")
            score=sum(dice)-2*e.success+5*e.fort+30*e.guard+16*max(0,attempts-1)
            score-=10*(e.affiliation==e.town)
            score=min(100,max(1,score))
            assert r.exposure==score
            limit=95 if what=="report" else chances.get(levels.get(e.spell),1)-1 if what=="scroll" else 90
            assert r.lost==(score>limit)
            if r.lost:
                assert not (r.amount or r.attempts or r.left)
                assert r.note=={"report":158047,"resource":158048,"scroll":158086,"garrison":158049}.get(what,158050)
                continue
            assert r.attempts==attempts
            gain=0
            if what=="resource":
                gain=min(e.available,(e.available//10+e.success*(100 if e.index==6 else 1))//2)
                assert r.amount==gain and r.note==(158053 if gain else 158051 if e.available else 158052)
            elif what=="garrison":
                unit,count=e.units[slot],e.counts[slot]
                rank=tiers.get(unit,e.tiers[slot])
                gain=min(count-1,max(0,e.success-4)//rank) if rank and count else 0
                assert (r.slot,r.left,r.amount)==(slot,count-gain,gain)
                assert r.note==(158058 if not count else 158057 if gain else 0)
            elif what=="dwelling":
                gain=min(e.available,max(0,e.success-3)//(e.index+1))
                assert r.amount==gain and r.note==(158055 if not e.available else 158054 if gain else 158056)
            elif what=="report":
                assert r.resources==(score<81) and not r.note
            elif what=="scroll":
                gain=1
                assert r.note==158087
            else:
                assert not r.note
            assert r.success==e.success+(gain>0)
        # A previous withdrawal or theft cannot outlive this answer.
        for level in range(1,4):
            e=records["HeroAssignment"](stage=1,step=5,reply=1,scouting=level,trained=1,elapsed=3)
            menu=assign(e)
            assert menu.step==6 and menu.keys[:menu.box.count]==[1,2]+[4]*(level>1)+[16]*(level>2)+[0]
            assert menu.box.rows[menu.box.count-1].value==b"Cancel"
        guard=records["HeroAssignment"](scouting=3,trained=1,elapsed=9,guarding=1)
        assert not assign(guard).task and assign(guard).step==4
        home=records["HeroAssignment"](scouting=1,trained=1,elapsed=3,home=1)
        assert assign(home).task==3
        for key,agreed,neutral in itertools.product((0,1,2,4,16,32),(0,1),(0,1)):
            e=records["HeroAssignment"](stage=1,step=6 if agreed else 5,reply=key if agreed else 0,
                                         neutral=neutral,scouting=3,trained=1,elapsed=3)
            r=assign(e)
            assert (r.task==3,b"neutral town" in r.box.text)==(bool(agreed and key==1),bool(agreed and neutral and key==4))
        for waiting,visible,own,occupied in itertools.product(range(2),repeat=4):
            e=records["HeroAssignment"](stage=2,scouting=3,trained=1,waiting=waiting,elapsed=3,
                                         revealed=visible,home=own,occupied=occupied)
            e.task=1
            assert assign(e).accept==bool(waiting and visible and not own)
            e.task=2
            assert assign(e).accept==bool(waiting and own and not occupied)
        t=records["HeroAssignment"](stage=4)
        t.survey.kind=1
        t.survey.revealed=True
        t.survey.values[:]=range(11,19)
        text=assign(t).box.text.decode("cp1252")
        assert "{11} wood" in text and "{17} gold" in text and "{18} mithril" in text
        t.survey.revealed=False
        assert b"could not learn" in assign(t).box.text and b"11" not in assign(t).box.text
        t.survey.kind=5
        t.survey.name=b"Rion"
        t.survey.values[:5]=[7,1,2,3,4]
        text=assign(t).box.text.decode("cp1252")
        assert "visiting hero {Rion} is level {7}" in text and "knowledge - {4}" in text
        t.survey.kind=3
        t.survey.guild=2
        t.survey.library=True
        t.survey.spells[5].value=b"Library"
        text=assign(t).box.text
        assert text.count(b"Library")==1 and text.count(b"None")==10
        t.survey.library=False
        assert b"Library" not in assign(t).box.text
    with vm.profile("wog_espionage 1"):
        e=records["HeroAssignment"](stage=1,step=5,reply=1,scouting=2,trained=1,elapsed=3)
        menu=assign(e)
        assert menu.keys[:menu.box.count]==[1,2,4,8,0]
        for roll,built in itertools.product(range(33),(0,1)):
            e=records["TownTarget"](action=5,success=9)
            target=roll+4 if roll in (7,8,9,26,27,28,29) else roll+1 if roll in (5,10,20) else roll
            e.built[target]=built
            trials=1 if built else 21
            with vm.draws(*([roll,1,1,1,1,1]*trials)) as ranges:
                r=resolve(e)
            assert ranges==([(0,32)]+shield)*trials and (r.demolish,r.retry)==((target,0) if built else (-1,1))
            assert r.attempts==1


def sorcery(vm,ref,rng,cases):
    script=ref.script("wog_sorcery")
    divisor,base=map(int,re.search(r"VR\(maxRange\):\s*:(\d+)\s*\+(\d+)",script).groups())
    with vm.profile("wog_sorcery"):
        pile = records["AdventureQuote"](sorcery=2, notices=1, name=b"Gem")
        pile.visit.level, pile.visit.human = 6, 1
        pile.visit.wallet.resources[7] = -2
        pile.goods.kind, pile.goods.resource, pile.goods.unit = 2, 7, 1
        pile.goods.original, pile.goods.quantity, pile.goods.limit = 4, 4, 5000
        pickup = vm.send_one("wog_sorcery", "AdventureQuote", pile)
        assert pickup.increase == 1 and b"by 1 bar to a total of 5 bars" in pickup.notice
        assert b"3 sparkling bars" in pickup.notice
        pile.sorcery, pile.visit.wallet.resources[7] = 3, 7
        pickup = vm.send_one("wog_sorcery", "AdventureQuote", pile)
        assert pickup.increase == 2 and b"by 2 bars to a total of 6 bars" in pickup.notice
        assert b"13 sparkling bars" in pickup.notice
        for i in range(cases):
            e=records["AdventureLook"](object=rng.choice([55,61,100,32,109,112]),
                level=rng.randrange(1,101),mastery=rng.randrange(4),
                visible=int(i%11!=0),sameLevel=int(i%5!=0),human=1,mine=int(i%3==0),
                amount=rng.randrange(2),name=b"Mill")
            radius=e.level//divisor+base+2*e.mastery
            e.distanceSquared=radius**2+rng.randint(-2,1)
            eligible=e.visible and e.sameLevel and e.mastery and e.distanceSquared<radius**2
            seen=e.amount or e.mastery==3 and not e.mine
            e.flagged=e.object in (55,109,112)
            inspect=vm.send("AdventureLook",e)
            assert inspect.action==(0 if not eligible or not seen else 3 if e.mastery==3 else 1)
            assert not inspect.movement and inspect.radius==(3 if e.flagged and inspect.action==3 else 0)
            e.human=0
            ai=vm.send("AdventureLook",e)
            assert ai.action==(3 if eligible and e.mastery==3 else 0)
            assert ai.movement==(ai.action==3) and ai.radius==(3 if e.flagged and ai.action==3 else 0)
            e.object=113
            reveal=vm.send("AdventureLook",e)
            assert reveal.action==(2 if eligible else 0) and not reveal.movement and not reveal.radius
            e.phase=2
            assert not vm.send("AdventureLook",e).action
            x = records["AdventureQuote"](sorcery=e.mastery)
            x.visit.level = e.level
            goods = x.goods
            resource = rng.randrange(-1,8)
            goods.kind, goods.resource = (1, 6) if resource < 0 else (2, resource)
            goods.unit = 500 if resource < 0 else 100 if resource == 6 else 1
            goods.limit = 15 if resource < 0 else 10000
            goods.original = goods.quantity = rng.randint(1,15)
            n = max(1,e.level//(4 if resource in (0,2,6) else 6)) + (e.mastery == 3)
            if resource < 0:
                n = min(e.mastery-1,15-goods.original)
            result = vm.send_one("wog_sorcery", "AdventureQuote", x)
            assert result.increase == (n if e.mastery > 1 else 0) and not result.notice


def practice(vm,ref,rng,cases):
    script=ref.script("wog_eagle_eye_i")
    divisor,offset=map(int,re.search(r"VR\(bonus:y\):S\(skillLvl\) \*(\d+) \+(\d+)",script).groups())
    with vm.profile("wog_eagle_eye_i","wog_learning_i","wog_scouting_i","wog_estates_i",
                    "wog_scholar","wog_learning_ii","wog_tactics","wog_resistance_i"):
        for defender, enemy in ((b"", b"the neutral Monsters"), (b"Halon", b"Halon's creatures")):
            e = records["DisarmNotice"](hero=b"Clancy", female=0, defender=defender)
            assert vm.send("DisarmNotice", e).message == (
                b"Clancy's powers of Resistance let him ignore the upgrades of some of " + enemy + b"!")
        for i in range(cases):
            # Script 75, line 222: the array is shuffled only for more than two spells.
            q=records["HeroLevel"](phase=5,book=1,interactive=True,name=b"Ayden")
            q.ranks[11],q.ranks[7]=1+i%3,rng.randrange(4)
            q.spells[:]=[-1]*70
            known=sorted(rng.sample(range(70),i%4))
            for j in known:
                q.spells[j]=1
            swaps=[rng.randrange(j,3) for j in range(3)] if len(known)==3 else []
            with vm.draws(*swaps) as ranges:
                r=vm.send_one("wog_eagle_eye_i","HeroLevel",q,first=-1,second=-1)
            assert ranges==[(j,2) for j in range(len(swaps))]
            order=known[:]
            for j,k in enumerate(swaps):
                order[j],order[k]=order[k],order[j]
            assert (r.first,r.second)==((order[0],order[min(1,len(order)-1)]) if order else (-1,-1))
            # Lines 314-323: the skill is drawn only after a hit.
            x=records["HeroLevel"](phase=5)
            x.ranks[21]=1+i%3
            x.room[:]=(126,)*4
            x.stats[0].value,x.stats[1].value,x.stats[2].value,x.stats[3].value=b"A",b"D",b"P",b"K"
            roll,skill=rng.randint(1,100),rng.randrange(4)
            hit=roll<=x.ranks[21]*divisor+offset
            with vm.draws(*([roll,skill] if hit else [roll])) as ranges:
                r=vm.send_one("wog_learning_i","HeroLevel",x)
            assert ranges==([(1,100),(0,3)] if hit else [(1,100)])
            assert list(r.gains)==[int(hit and stat==skill) for stat in range(4)] and bool(r.note)==hit
            m=records["Turn"](phase=1,subject=1,day=1+i,weekday=1+i%7)
            m.players[0].human=not i%2
            m.memory[0]=i%3==0
            m.hero.skills[:]=[rng.randrange(4) for _ in range(28)]
            m.hero.inventory.body[9]=52 if i%2 else -1
            m.hero.inventory.body[10]=53 if i%3==1 else -1
            scouts=vm.send_one("wog_scouting_i","Turn",m).join
            expected=m.hero.skills[3]*2-1+i%2+(i%3==1) if i and m.hero.skills[3] and (i%2 or i%3) else 0
            assert (scouts.count,scouts.units[0],scouts.amounts[0])==(bool(expected),143 if expected else 0,expected)
            q=records["Disarm"](resistance=i%4)
            q.loss[:]=[rng.randrange(15) for _ in range(7)]
            w=vm.send("Disarm",q)
            assert sorted(q.loss[j] for j in range(7) if w.replace[j])==sorted(filter(bool,q.loss))[:i%4]


def field_skills(vm,ref,rng,cases):
    script=ref.script("wog_artillery")
    patches={int(key): int(value)
             for key,value in re.findall(r"!!UN:C(\d+)/\(UNC_INT\)/(\d+);",script)}
    with vm.profile("wog_armorer","wog_sorcery_ii","wog_resistance_ii","wog_pathfinding","wog_navigation","wog_luck","wog_mysticism_ii","wog_eagle_eye_ii","wog_artillery","wog_first_aid","wog_scouting_ii"):
        for rank in range(6):
            factors=vm.send("SkillRules",records["SkillRules"](rank))
            level=min(rank,3)
            assert [factors.factor[i] for i in [23,26,25]]==[
                patches[addr+4*(level-1)] if level else 0 for addr in [6547980,6548044,6548092]]
            assert list(factors.speed)==[5+level if level and i<8 else 0 for i in range(21)]
            assert list(factors.setPieces)==[57,58,59] and factors.suppressor==93 and factors.setBonus==20
            assert factors.seaAttack==factors.seaDefense==level
        scouting(vm,ref,rng)
        for i in range(cases):
            rank=i%4
            counter(vm,ref,rng)
            mana=rng.randrange(32768)
            r=vm.send("SkillClash",records["SkillClash"](rank,mana,b"Alamar",b"Bron"))
            percent=[100,80,70,60][rank]
            assert r.sealed==mana-mana*percent//100
            assert r.notice==(filled(ref,"148009",Z1="Alamar",Z3="Bron",Y1=percent) if rank else b"")
            e=records["FieldRescue"](rank,rng.randint(1,75),rng.randrange(2),hero=b"Gem")
            e.health[:]=[rng.randint(1,750) for _ in range(7)]
            e.losses[:]=[rng.randrange(25) for _ in range(7)]
            heal,first=rng.randrange(50),rng.randrange(7)
            with vm.draws(heal,first) as ranges:
                r=vm.send("FieldRescue",e,slot=-1)
            assert ranges==[(0,49),(0,6)]
            hp=(e.level+heal+1)*(rank+1+e.ammo)
            valid=[j for j in range(7) if e.losses[j] and e.health[j]<=hp]
            slot=min(valid,key=lambda j:(j-first)%7,default=-1)
            assert r.slot==slot and r.count==(min(e.losses[slot],hp//e.health[slot]) if slot>=0 else 0)
            assert r.notice==(b"" if slot<0 else filled(ref,"148007",Z1="Gem") if r.count==1
                              else filled(ref,"148008",Z1="Gem",Y5=r.count))
            e=records["OpeningShot"](rank)
            e.targets[:]=[rng.randrange(i%19+1) for _ in range(21)]
            r=vm.send("OpeningShot",e,target=-1)
            best=max(e.targets)
            assert (r.target,r.factor)==((e.targets[:].index(best),rank) if rank and best else (-1,0))
            assert r.log==(filled(ref,"wog.201.ballista_log") if rank and best else b"")
            fortune(vm,rng,rank)


def filled(ref,key,**values):
    """A text of script 30 with its values. Ref keeps every number and every named text."""
    text=ref.texts("wog_artillery")[key]
    for name,value in values.items():
        assert f"%{name}" in text,(key,name)
        text=text.replace(f"%{name}",str(value))
    assert not re.search(r"%[A-Z]-?\d",text),(key,text)
    return text.replace("%%","%").encode("cp1252")


def counter(vm,ref,rng):
    """Lines 336 to 470. The chances come from WOG_202_CalcCounterSpellChance."""
    e=records["CounterSpell"](caster=rng.randrange(2),hero=b"Sephinroth",victim=b"Monks")
    chances=[]
    for side in range(2):
        rank,bird,watchman,emblem=rng.randrange(4),*[rng.randrange(2) for _ in range(3)]
        e.ranks[side],e.bird[side],e.watchman[side],e.emblem[side]=rank,bird,watchman,emblem
        chances.append(rank and 10*rank+5*bird+10*watchman+15*emblem+20*(bird and watchman and emblem))
    if not any(chances):
        with vm.draws():
            assert not vm.send("CounterSpell",e).cancel
        return
    roll=rng.choice([0,99,chances[1-e.caster],max(0,chances[1-e.caster]-1)])
    with vm.draws(roll) as ranges:
        r=vm.send("CounterSpell",e)
    assert ranges==[(0,99)] and r.cancel==(roll<chances[1-e.caster])
    log=ref.texts("wog_artillery")["wog.202.battleLog"].replace("@hero@","Sephinroth").replace("@victim@","Monks")
    assert "@" not in log and r.log==(log.encode("cp1252") if r.cancel else b"")


def fortune(vm,rng,rank):
    """Lines 290 to 330: shuffled slots, taken from the end, each with its own roll."""
    e=records["LuckyRanks"](rank)
    e.unit[:]=[rng.choice([-1,0,1,50]) for _ in range(7)]
    pool=[i for i,unit in enumerate(e.unit) if unit>=0]
    size=len(pool)
    draws,ranges=[],[]
    if rank and size:
        for i in range(size-1):
            k=rng.randint(i,size-1)
            pool[i],pool[k]=pool[k],pool[i]
            draws.append(k)
            ranges.append((i,size-1))
        # A range of one number needs no draw.
        chosen=set()
        for _ in range(min(rank,size)):
            slot,roll=pool.pop(),rng.choice([1,10*rank,10*rank+1,100])
            draws.append(roll)
            ranges.append((1,100))
            if roll<=10*rank:
                chosen.add(slot)
    else:
        chosen=set()
    with vm.draws(*draws) as asked:
        r=vm.send("LuckyRanks",e)
    assert asked==ranges and {i for i,lucky in enumerate(r.fortune) if lucky}==chosen


def scouting(vm,ref,rng):
    """Lines 1008 to 1175. Each find with its draws, amounts and text."""
    words=ref.texts("wog_artillery")
    def said(key,female,**values):
        text=words[str(key)]
        for name,value in dict(Z700="Tyris",Z701=words[str(148017+female)],Z702=words[str(148019+female)],
                               Z703=words[str(148021+female)],**values).items():
            text=text.replace(f"%{name}",value)
        assert not re.search(r"%[A-Z]\d",text)
        return text.encode("cp1252")
    names="none mana resource recruits morale luck experience movement sight patrol camp".split()
    for rank,human,female,opened,find in itertools.product(range(1,4),(0,1),(0,1),(0,1),(0,*range(1,14),599)):
        e=records["ScoutLand"](rank,opened,human,female,level=9,owner=2,hero=b"Tyris")
        top=[1199,799,599][rank-1]
        draws,asked=[find],[(0,top)]
        expected=("none",0,0,b"")
        if opened:
            if find==1:
                expected=("mana",0,20,said(148023,female))
            elif find==2:
                draws.append(7); asked.append((0,24))
                expected=("resource",6,800,said(148024,female))
            elif find in (3,4):
                kind,n=rng.randrange(6),rng.randrange(3)
                draws+=[kind,n]; asked+=[(0,5),(0,2)]
                expected=("resource",kind,(n+(1 if find==3 else 4))*(2 if kind in (0,2) else 1),
                          said(148025 if find==3 else 148026,female))
            elif find==5:
                expected=("recruits",0,0,b"")
            elif find in (6,7):
                expected=(names[find-2],0,1,said(148023+find,female))
            elif find==8:
                draws.append(20); asked.append((0,20))
                expected=("experience",0,29*50,said(148031,female))
            elif find==9:
                expected=("movement",0,400,said(148032,female))
            elif find==10:
                expected=("sight",0,3*rank+16,said(148033,female))
            elif find in (11,12) and human:
                expected=("patrol" if find==11 else "camp",0,0,b"")
        with vm.draws(*draws) as ranges:
            r=vm.send("ScoutLand",e)
        assert ranges==asked
        assert (names[r.find],r.kind,r.amount,r.notice)==expected
    for find,count in itertools.product(("recruits","patrol","camp"),(0,1,8)):
        for female in (0,1):
            e=records["ScoutBand"](names.index(find),count,b"Tyris",female,b"Imp",b"Imps")
            both=dict(Z704="Imp",Z705="Imps")
            text={"recruits":b"" if not count else said(148027 if count==1 else 148028,female,**both),
                  "patrol":said(148034,female,**both)+said(148035,female,**both),
                  "camp":said(148036,female,**both)+said(148037,female,**both)}[find]
            assert vm.send("ScoutBand",e).notice==text
    # WOG_GetRandomMonster: Blood Dragon is 154. Refused numbers are drawn again.
    for week,tier in ((1,2),(2,5),(3,6),(9,6)):
        e=records["Stray"](week)
        e.tier[:]=[tier]*197
        e.high[:]=[5]*197
        e.fight[:]=[100]*197
        e.tier[7],e.high[8],e.fight[9],e.fight[10]=tier+1,0,0,101
        e.fight[154]=101
        refused=[7,8,9,10,122,124,126,128,145,149,160,163,174,191,154]
        for unit in (0,6,150,173,192,196):
            with vm.draws(*refused,unit) as ranges:
                assert vm.send("Stray",e,unit=-1).unit==unit
            assert ranges==[(0,196)]*(len(refused)+1)


def skill_week(vm,ref,rng,cases):
    """Lines 194 to 230 and 880 to 1000: Learning, Estates and Scholar."""
    with vm.profile("wog_learning_ii","wog_estates_i","wog_scholar"):
        for rank,players in itertools.product(range(4),range(9)):
            assert vm.send("LearningDay",records["LearningDay"](rank,players)).experience==(
                100*rank if players>=2 else 0)
        for i in range(cases):
            rank=1+i%3
            e=records["EstateWeek"](rank,hero=b"Halon")
            e.goods[:]=[rng.randint(-1,5) for _ in range(3)]
            goods,draws,ranges=e.goods[:],[],[]
            for j in range(rank):
                if goods[j]<0:
                    goods[j]=rng.randrange(6)
                    draws.append(goods[j])
                    ranges.append((0,5))
            amounts=[rng.randint(1,2) for _ in range(3)]
            result=records["EstateWeekResult"]()
            result.goods[:]=e.goods[:]
            with vm.draws(*draws,*amounts) as asked:
                r=vm.send("EstateWeek",e,result)
            assert asked==ranges+[(1,2)]*3 and r.goods[:]==goods
            assert r.amount[:]==[amounts[j]*(2 if goods[j] in (0,2) else 1) if j<rank else 0 for j in range(3)]
            assert r.notice==filled(ref,str(148012+rank),Z700="Halon")
            e=records["Research"](rank,rng.randrange(4),int(i%7!=0),hero=b"Halon")
            e.level[:]=[rng.randrange(6) if j<i%12 else 0 for j in range(70)]
            pool=[j for j,n in enumerate(e.level) if n and n<=2+e.wisdom and n<=1+rank]
            roll=rng.choice([0,99,69-10*rank,70-10*rank])
            draws,ranges=[roll],[(0,99)]
            spell=-1
            if e.book and roll+10*(rank-1)>59 and pool:
                pick=0
                if len(pool)>1:
                    pick=rng.randrange(len(pool))
                    draws.append(pick)
                    ranges.append((0,len(pool)-1))
                spell=pool[pick]
            with vm.draws(*draws) as asked:
                r=vm.send("Research",e,spell=-1)
            assert asked==ranges and r.spell==spell
            assert r.notice==(filled(ref,"148016",Z700="Halon") if spell>=0 else b"")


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
    for first, second, spies, compact in itertools.product((0, 1), repeat=4):
        profile = [f"wog_skill_text {compact}"]
        if first:
            profile.append("wog_scouting_i")
        if second:
            profile.append("wog_scouting_ii")
        if spies:
            profile.append("wog_espionage 0")
        with vm.profile(*profile):
            for rank in range(1, 4):
                tip = label(3, rank)
                line = rows[130 if compact else 108]
                assert tip.count(line) == spies
                if spies:
                    assert tip.endswith(line)
                if not compact and not (first or second):
                    assert tip == b"Original" + line * spies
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
    endl,off=ref.say("wog.endl"),b" "+ref.say("wog.101.dlg.disabled")
    # 77 wog, lines 107-139. Mode 4 shuffles only the checked rules,
    # even with none checked. Mode 3 ignores the marks.
    draw_pair=1<<22
    any_pair=draw_pair | (1<<24)
    for setting, candidates in (
        (all_rules,all_rules), (2**21,0), (2**21+2**19+5,2**19+5), (2**24+2**21+3,0),
        (draw_pair,0), (draw_pair+3,3), (draw_pair+2**20,2**20), (draw_pair+2**19,2**19),
        (any_pair,all_rules), (any_pair+3,all_rules),
    ):
        with vm.profile(f"wog_map_rules {setting}"):
            for i in range(max(4,cases//8)):
                e=records["MapCharter"](i%2,(i//2)%2,-1,-1)
                pool=candidates
                if e.conflux: pool &= ~(1<<19)
                if not e.banner: pool &= ~(1<<20)
                order=[bit for bit in range(21) if pool>>bit&1]
                n=len(order) if setting&draw_pair and pool.bit_count()>1 else 0
                fed=[rng.randrange(k,n)-k for k in range(n)]
                fed=[k+x for k,x in enumerate(fed)]
                with vm.draws(*fed) as ranges:
                    r=vm.send("MapCharter",e)
                assert ranges==[(k,n-1) for k in range(n)] and (setting&2**21 or not r.mask&~pool)
                if setting & draw_pair:
                    for k,x in enumerate(fed): order[k],order[x]=order[x],order[k]
                    assert r.mask==sum(1<<bit for bit in order[:2])
                elif setting & 2**21:
                    # Lines 219 to 238. Only the default picker shows the marks,
                    # even for rules that line 255 excludes on this map.
                    assert r.prompt and r.mask==candidates
                else:
                    assert r.mask==pool
                shut=[bit==19 and e.conflux or bit==20 and not e.banner for bit in range(21)]
                assert [not x for x in r.eligible]==[bool(x) for x in shut]
                assert [t.value for t in r.title]==[ref.say(f"wog.101.dlg.{bit}")+off*bool(shut[bit]) for bit in range(21)]
                assert [t.value for t in r.heading]==[ref.say("wog.101.dlg.title0"),ref.say("wog.101.dlg.title1")]
                # Lines 261 to 292.
                e.selected,e.log=rng.choice((r.mask,rng.randrange(2**21))),i%3==0
                told=vm.send("MapCharter",e)
                story=[ref.say(f"wog.101.description.{bit}") for bit in range(21) if e.selected>>bit&1]
                said=ref.say("wog.101.description.head")+(endl+ref.say("wog.101.description.also")).join(story)
                if e.log: said+=endl+endl+ref.say("wog.101.description.papyrus")
                assert told.mask==e.selected and told.story==(said if story else b"")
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
            for draw,human in ((0,0),(0,1),(1,0),(1,1)):
                e=records["AdventureEnter"](mapRules=1<<16,water=obj%2,name=b"Rion")
                e.visit.object,e.visit.human,e.visit.level,e.visit.day=obj,human,5,15
                with vm.draws(*[draw]*(obj in ambush)) as ranges:
                    r=vm.send_one("wog_map_rules","AdventureEnter",e,enemy=-1)
                assert ranges==[(0,15 if human else 63)]*(obj in ambush)
                hit=obj in ambush and draw==0
                assert r.count==(80 if hit else 0) and r.payment.change[6]==(1100 if hit and not e.water else 0)
                assert r.rememberRaid == hit
                assert r.enemy==(-1 if not hit else 115 if e.water else 143)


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
    # Script 53, lines 406-424. Only generated maps can release the Vial and Blade.
    for bans in range(4):
        with vm.profile(f"wog_artifact_bans {bans << 18}"):
            for generated in (0, 1):
                r = records["MapOptionsResult"]()
                r.artifacts[127] = r.artifacts[128] = -1
                vm.send("MapOptions", records["MapOptions"](generated, 1, 1), r)
                for bit in (0, 1):
                    inherited = 0 if generated else -1
                    assert r.artifacts[127 + bit] == (1 if bans & (1 << bit) else inherited)
    with vm.profile("wog_extended_upgrades","wog_universal_upgrades","wog_neutral_towns 266",
                    "wog_build_twice","wog_hidden_skills","wog_buy_all"):
        for u in range(197):
            e=records["HillFort"](creature=u)
            assert vm.send("HillFort",e,upgrade=-1).upgrade==upgrades.get(u,fort.get(u,-1))
            e.elsewhere=1
            upgrade=vm.send("HillFort",e,upgrade=-1).upgrade
            assert upgrade==upgrades.get(u,-1)
            t=records["TownUpgrade"](creature=u,upgrade=upgrade,upgradedDwelling=1)
            assert vm.send("TownUpgrade",t,target=-1).target==upgrade
            assert vm.send("TownUpgrade",t,target=7).target==7
        # Always draw the first remaining spell. The old retry loop gave
        # duplicates in both the fourth and fifth level of a new Tower.
        e=records["TownSelection"](6,allowed=1<<2)
        e.tiers[:]=[-1]*7
        with vm.draws(0,0,0,0,0,0) as ranges:
            r=vm.send("TownSelection",e)
        assert ranges==[(0,0),(0,13),(0,12),(0,11),(0,8),(0,7)]
        assert list(r.fourth)==[19,58,23] and list(r.fifth)==[18,36]
        e.disabled[:]=[1]*70
        e.disabled[7]=0
        with vm.draws(0,0) as ranges:
            r=vm.send("TownSelection",e)
        assert ranges==[(0,0),(0,0)]
        assert list(r.fourth)==[7,-1,-1] and list(r.fifth)==[-1,-1]
        for i in range(cases):
            e=records["TownSelection"](i%9)
            e.tiers[:]=[rng.randint(-1,7) for _ in range(7)]
            for spell in (6,7,8,9):
                e.disabled[spell]=rng.random()<.4
            # Lines 1409 to 1424: the player marks the types that the towns may have.
            q=records["TownTypes"](last=rng.choice((-1,rng.randrange(1,512))))
            for n,name in enumerate(q.names): name.value=b"Town %d"%n
            box=vm.send("TownTypes",q)
            assert shown(box.box,"check",ref.say("wog.220.header"))==[b"Town %d"%n for n in range(9)]
            assert [bool(x) for x in box.box.marks[:9]]==[bool((266 if q.last<0 else q.last)>>n&1) for n in range(9)]
            assert box.deny==ref.say("wog.220.deny")
            e.allowed=rng.randrange(1,512)
            eligible=[n for n in range(9) if e.allowed>>n&1]
            fourth=fifth=False
            asked,fed=[],[]
            def pick(high):
                asked.append((0,high))
                fed.append(rng.randint(0,high))
                return fed[-1]
            line,guild=[-1]*7,[]
            if e.faction not in eligible:
                faction=eligible[pick(len(eligible)-1)]
                for j,tier in enumerate(e.tiers):
                    if tier>=0:
                        upgraded=pick(1)
                        if tier<7: line[j]=tier+7*upgraded
                def several(names,places,gate):
                    listed={int(a):int(b) for a,b in re.findall(
                        r"!!VRy%s&y%s=(\d+):S(\d+);"%names,script)}
                    choices=[listed[k] for k in sorted(listed) if listed[k] not in gate]
                    choices.extend(s for s in gate if not e.disabled[s])
                    return [choices.pop(pick(len(choices)-1)) for _ in range(places)]
                # Lines 1453 to 1462: from three levels of the guild to four or five, from four to five.
                old,few=e.faction,(6,7)
                fourth=old in few and faction not in few
                fifth=faction not in (0,*few) and old in (0,*few)
                if fourth: guild.append(several((13,17),2+(faction==2),(7,9)))
                guild.append(several((9,8),1+(faction==2),(6,8)) if fifth else [])
            r=records["TownSelectionResult"](faction=-1)
            r.line[:],r.fourth[:],r.fifth[:]=[-1]*7,[-1]*3,[-1]*2
            with vm.draws(*fed) as ranges:
                r=vm.send("TownSelection",e,r)
            assert ranges==asked
            if e.faction in eligible:
                assert r.faction==-1
            else:
                assert r.faction==faction and list(r.line)==line
                assert r.allowFourth==fourth and r.allowFifth==fifth
                assert r.level==(3 if faction in (6,7) else 4 if faction==0 else 5)
                assert list(r.fifth)==(guild[-1]+[-1]*2)[:2]
                assert list(r.fourth)==((guild[0] if r.allowFourth else [])+[-1]*3)[:3]
            c=records["Construction"](i%3,i%5,i%2)
            c.prices[:]=[rng.randrange(10001) for _ in range(7)]
            r=vm.send("Construction",c)
            assert bool(r.allowSecond)==(c.built==0)
            for price,refund in zip(c.prices,r.refund):
                assert refund==(price*(c.difficulty+1)//5 if c.built==1 and c.ai else 0)
            s=records["HiddenSkill"](slot=1,hero=b"Gem")
            learned=rng.sample(range(28),rng.randint(1,28))
            for n,skill in enumerate(learned):
                s.level[skill]=rng.randint(1,3)
                if n<8: s.order[skill]=n+1
            s.count=min(8,len(learned))
            hidden=sorted(learned[8:])
            def ask():
                out=records["HiddenSkillResult"](other=-1)
                out.pictures[:],out.order[:]=[-1]*8,s.order[:]
                return vm.send("HiddenSkill",s,out)
            s.click=1
            r=ask()
            assert sorted(learned[:8],key=lambda x: r.order[x])==(learned[:8][-1:]+learned[:8][:-1])
            s.click=0
            for page in range(max(1,(len(hidden)+7)//8)):
                s.step=page
                r=ask()
                part=hidden[page*8:page*8+8]
                assert [x for x in r.pictures if x>=0]==[x*3+2+s.level[x] for x in part]
                assert bool(r.more)==(len(hidden)>page*8+8) and (b"(none)" in r.text)==(not hidden)
            s.click=2
            for skill in range(28):
                s.step=skill
                s.slot=rng.randint(1,9)
                r=ask()
                assert bool(r.found)==(skill in hidden and s.slot<9)
                if r.found: assert r.other==learned[s.slot-1]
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
                line.cost[:]=[rng.randrange(6) if rng.random()<0.3 else 0 for _ in range(7)]+[0]
                line.one,line.many=b"one",b"many"
            order.town=b"Tidewood"
            plan=vm.send("BulkOrder",order,picture=-1)
            assert bool(plan.ask)==any(plan.purchase)!=bool(plan.notice)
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


def stack_size(vm, module, unit, band):
    e = records["MapSite"](stage=schema.siteStage.names.split().index("strength"),
                           object=54, subtype=unit, monster=band)
    r = vm.send_one(module, "MapSite", e)
    assert r.action in (0, schema.siteAction.names.split().index("strength"))
    return r.count if r.action else band.count


def neutral_units(vm,ref,rng,cases):
    script=ref.script("wog_neutral_units")
    # Script 21 switches option 900 on for the encounter, even on day
    # one. The Difficulty Mod's highest preset includes computer fights.
    initial=records["Challenge"](day=1,ai=-1,guards=-1,neutrals=-1,reward=-1)
    for profile,human,computer in (
        (("wog_neutral_units 0",),False,False),
        (("wog_neutral_units 2",),True,False),
        (("difficulty_neutrals 0","wog_neutral_units 2"),True,False),
        (("difficulty_neutrals 0","difficulty_guards 262144"),True,False),
        (("difficulty_neutrals 6","wog_neutral_units 0"),True,True),
    ):
        with vm.profile(*profile):
            for player,expected in ((1,human),(0,computer)):
                for obj,subtype,applies in ((54,0,True),(16,0,True),(34,0,False),(53,7,True),(53,6,False),
                        (24,0,True),(24,1,False),(85,0,True),(85,1,False),(86,0,True),(86,1,False)):
                    e=records["GuardTraining"](object=obj,subtype=subtype,human=player,options=initial)
                    assert vm.send("GuardTraining",e).enabled==(expected and applies)
                for obj, subtype, owned, town_owned, applies in (
                        (33,0,1,0,True), (98,0,0,0,True), (98,0,0,1,False),
                        (98,0,1,0,False), (53,7,1,0,False), (54,0,1,0,False)):
                    e=records["GuardTraining"](object=obj,subtype=subtype,human=player,options=initial,
                                               owned=owned,townOwned=town_owned)
                    with vm.draws():
                        decision=vm.send("GuardTraining",e)
                        assert decision.neutral==applies and decision.enabled==(expected and applies)
            if human:
                # The Genie's first rank costs 5,000 even when the map
                # omits the permanent stack experience module.
                for points,rank in ((0,0),(4999,0),(5000,1),(87500,10)):
                    stack=records["StackProfile"](creature=36,tier=5,experience=points)
                    progress=vm.send("StackProfile",stack)
                    assert (progress.rank,progress.steps[10],progress.steps[11])==(rank,87500,113750)
                setup=vm.send("Scenario", portrait=-1, maxHeroes=8, maxSkills=8)
                assert setup.temporaryRanks and not setup.persistentRanks
        # Classify the fight at the cave even when script 48 starts it
        # during the visit. The next unrelated object gets no training.
        with vm.profile(*profile,"wog_adventure_cave"):
            for player,expected in ((1,human),(0,computer)):
                for subtype in (0,15,57,1):
                    e=records["GuardTraining"](object=63,subtype=subtype,human=player,options=initial)
                    assert vm.send("GuardTraining",e).enabled==(expected and subtype!=1)
                e=records["GuardForce"](day=100,difficulty=1,heroLevel=5,object=63,subtype=57,
                        side=1,human=player,neutral=1,attacker=player,unit=143,tier=1,health=10,options=initial)
                assert bool(vm.send("GuardForce",e,health=e.health,extra=-1).rank)==expected
    sizes=[int(x) for x in re.findall(r"^!!VRy6[1-8]:S(\d+);",script,re.M)]
    assert sizes==[20,18,15,12,8,6,5,3]
    powers={int(unit):(int(spell),int(mastery)) for unit,spell,mastery in
            re.findall(r"BMx1&y1=(\d+)/y3>0:M(\d+)/100/(\d+);",script)}
    assert len(powers)==19
    town,mine,event,bank,chamber=1,2,3,4,5
    replace,timer,refill=1,2,3

    def guards(kind,**kwargs):
        view=records["GuardView"](kind=kind,**kwargs)
        view.officers[:]=[-1]*9
        for slot in view.army:
            slot.unit=slot.faction=slot.level=-1
        return view

    def grow(module,view,week,weekday=1,site=16):
        e=records["Turn"](subject=3,day=max(2,(week-1)*7+weekday),week=week,
                          weekday=weekday,player=-1,options=initial,guard=view)
        e.site.kind=site
        return vm.send_one(module,"Turn",e).guard

    def enter(module,view,human=False):
        e=records["AdventureEnter"](guard=view)
        e.visit.object,e.visit.subtype,e.visit.human=53,7,human
        return vm.send_one(module,"AdventureEnter",e,enemy=-1).guard

    # OB53/7 runs FU5413 on a computer visit independently of option 235.
    # Emptying the last six slots still consumes the two rolls per slot.
    for profile in (("wog_neutral_units 0",),("difficulty_neutrals 0","wog_neutral_units 0")):
        with vm.profile(*profile):
            module=profile[0].split()[0]
            e=guards(mine,ghosts=1)
            for slot in e.army:
                slot.unit,slot.count=159,200
            with vm.draws():
                assert not grow(module,e,2,site=53).action
                assert not enter(module,e,True).action
                if len(profile)>1:
                    assert not enter("wog_neutral_units",e).action
            with vm.draws(*([3,102]*7)) as ranges:
                r=enter(module,e)
            assert ranges==[(1,3),(101,103)]*7 and r.action==replace
            assert [(s.unit,s.count) for s in r.guards]==[(70,207)]+[(-1,0)]*6
    # Script 21 checks option 70 before touching a Death Chamber's timer.
    for growth in ("wog_neutral_units 8","difficulty_neutrals 2"):
        module=growth.split()[0]
        for extra in ((),("wog_death_chamber",)):
            with vm.profile(growth,*extra):
                for day,weekday in ((1,1),(8,1),(9,2)):
                    summary=records["Turn"](day=day,weekday=weekday,player=-1,options=initial)
                    order=vm.send_one(module,"Turn",summary)
                    if day==1:
                        assert not order.walk
                        continue
                    assert order.walk==4
                    kinds=[16,24,25,84,85,53]+([98,26,6] if weekday==1 else [])
                    rows=order.objects.rows[:order.objects.count]
                    assert [(row.kind,row.subtype) for row in rows]==[(k,-1) for k in kinds]+([(63,15)] if extra else [])
                    assert all(not row.together and not row.exposedOnly for row in rows)
                for empty,monday in ((1,0),(0,1),(0,0)):
                    e=guards(chamber,empty=empty,timer=1)
                    r=grow(module,e,2,1 if monday else 2,63)
                    assert (r.timer if r.action else e.timer)==(1+monday-empty if extra else 1)
                    assert (r.action==refill)==bool(extra and empty)
                if extra:
                    e=guards(chamber,empty=1,timer=28)
                    for day in range(1,29):
                        r=grow(module,e,2,1 if day%7==0 else 2,63)
                        assert r.timer==28-day and r.action==(refill if day==28 else timer)
                        e.timer=r.timer
    # The daily boost and the rank clock can each be enabled alone.
    for setting in range(4):
        with vm.profile(f"wog_neutral_units {setting}"):
            boosted=bool(setting&1)
            for difficulty,step in enumerate((14,7,5,4,3)):
                for unit,tier in ((3,1),(36,4)):
                    first=step*(tier//2+1)
                    for day in (1,first,first+1,first+2,500):
                        e=records["GuardForce"](day=day,difficulty=difficulty,heroLevel=2,object=54,
                                side=1,human=1,neutral=1,attacker=1,unit=unit,tier=tier,health=40,
                                living=1,shooter=unit==3)
                        rank=min((day-1)//first,2+difficulty) if setting&2 else 0
                        gain=day//4+1 if boosted else 0
                        for stage in range(4):
                            e.stage=stage
                            r=vm.send("GuardForce",e,health=e.health,extra=-1)
                            entering=stage in (0,3)
                            assert r.rank==(rank if entering else 0)
                            assert r.attack==r.defense==r.fifteenths==(gain if entering else 0)
                            assert r.bless==(boosted and entering)
                            assert r.precision==(boosted and entering and e.shooter)
                            assert (r.extra,r.mastery)==(powers.get(unit,(-1,0)) if boosted and entering else (-1,0))
    # The banks of the Difficulty Mod only have other rates.
    for setting in (-1,2,3,5):
        mod="wog_neutral_units" if setting==-1 else f"difficulty_neutrals {setting}"
        with vm.profile(mod):
            view=guards(bank,empty=1,timer=1,dragons=1)
            r=grow(mod.split()[0],view,3,2,25)
            assert [(t.unit,t.count) for t in r.guards[4:6]]==[(151,3),(155,3)]
        with vm.profile(mod,"wog_dragonmaster"):
            bound=max(197,cases//3)
            for i in range(bound if setting<0 else 0):
                unit=i%197
                d=rng.randint(1,475)
                e=records["GuardForce"](day=d,difficulty=i%5,heroLevel=4,object=54,
                        side=1,human=1,neutral=1,attacker=1,unit=unit,tier=i%7,faction=i%9,
                        health=rng.randint(1,510),living=i%2,shooter=(i//2)%2,stage=3*(i%3==0))
                r=vm.send("GuardForce",e,health=e.health,extra=-1)
                base=(d-1)//[14,7,5,4,3][e.difficulty]
                leader=174<=unit<=191
                rank=0 if leader else min(10,4+e.difficulty,base//(e.tier//2+1))
                assert (r.rank,r.exact)==(rank,rank>0)
                assert (r.extra,r.mastery)==powers.get(unit,(-1,0))
                assert r.bless==e.living and r.precision==e.shooter
                gain=d//4+1
                assert r.attack==r.defense==r.fifteenths==gain and r.health==e.health
                assert r.mind==(e.tier==6) and r.fire==(unit==153 or e.tier==6 and e.faction==3)
                e.object=8
                r=vm.send("GuardForce",e,health=e.health,extra=-1)
                assert not r.rank and r.health==e.health and not r.attack
                e=records["SiteMonster"](tier=i%7,fight=199+i%2,comparison=200,locked=i%5==1,
                                         count=rng.randint(1,4095),mood=i%11)
                still=e.locked or e.count>=3800 or not e.mood
                draws,asked=[],[]
                if not still: draws.append(rng.randint(0,4)); asked.append((0,4))
                with vm.draws(*draws) as ranges:
                    result=stack_size(vm,"wog_neutral_units",unit,e)
                assert ranges==asked
                if still:
                    assert result==e.count
                else:
                    assert result==e.count+sizes[7 if e.tier==6 and i%2 else e.tier]+draws[0]
            module=mod.split()[0]
            e=guards(bank,empty=1,dragons=1)
            for day in range(1,29):
                r=grow(module,e,3,2,25)
                e.timer=r.timer
                assert r.action==(refill if day==28 else timer) and r.timer==28-day
            assert [(t.unit,t.count) for t in r.guards[:6]]==[(134,3),(135,2),(133,2),(132,1),(154,4),(196,1)]
            assert r.loot==70000 and r.quality==4 and r.artifacts==7 and not r.reverse
            e.timer=1
            r=grow(module,e,3,2,84)
            assert r.action==refill and r.loot==6000 and r.artifacts==2 and r.reverse
            # Even a read of CB:M writes back the clamped reward type.
            for week in (0,1,2,3,4,6):
                e=guards(bank,rewardUnit=-1)
                r=grow(module,e,week)
                assert r.action==replace and (r.rewardUnit,r.troops)==(0 if week in (3,6) else -1,0)
            percent=10 if setting<0 else [10,13,15,20,25,30,30][setting&7]
            for week in range(1,33):
                e=guards(bank,rewardUnit=12,troops=week)
                e.officers[0]=183
                e.army[0].unit,e.army[0].count,e.army[0].faction=0,week,0
                for i in range(7):
                    e.rewards[i]=rng.randint(0,35)
                r=grow(module,e,week)
                assert r.guards[0].count==week+max(1,week*percent//100)
                assert r.guards[6].unit==183 and r.guards[6].count==1
                assert r.rewardUnit==12 and r.troops==week+(week%3==0)
                for a,b in zip(e.rewards,r.rewards):
                    assert b==a+max(a//10,int(week%3==0 and a>0))
                # Catch-up on a fresh roll is equivalent to weekly visits.
                # The leader splits on week one, before later increases.
                assert not grow(module,e,week,2).action
                e.fresh=True
                r=grow(module,e,week,2)
                lead,other,wood=week,0,e.rewards[0]
                for passed in range(1,week+1):
                    lead=min(500000,lead+max(1,lead*percent//100))
                    other=min(500000,other+max(1,other*percent//100)) if other else lead//2+1
                    wood+=max(wood//10,int(passed%3==0 and wood>0))
                assert (r.guards[0].count,r.guards[1].count,r.guards[6].count)==(lead,other,1)
                assert r.rewards[0]==wood and r.troops==week+week//3
            if setting>=0: continue
            e=guards(event)
            e.army[1].unit,e.army[1].count=3,10
            assert grow(module,e,2,site=26).guards[1].count==11
            assert not grow(module,e,2,2,6).action
            # 5404: an empty slot is filled once, and only a filled slot draws for the upgrade.
            for i in range(200):
                week=rng.randint(2,9)
                e=guards(town)
                for j in range(7):
                    e.base[j],e.upgraded[j],e.growth[j]=14+j,100+j,rng.randint(1,20)
                    if rng.random()<0.5:
                        e.army[j].unit,e.army[j].count,e.army[j].level=j if j%2 else 14+j,rng.randint(1,400),j
                want,rolls=[],[]
                fresh=False
                for j in range(7):
                    unit,count=e.army[j].unit,e.army[j].count
                    tier=j if count else min(j,week)
                    if count: count+=max(1,count//10)
                    elif not fresh: unit,count,fresh=e.base[tier],max(1,e.growth[tier]*3//2),True
                    if count:
                        rolls.append(rng.choice((1,rng.randint(1,10))))
                        if rolls[-1]==1 and unit==e.base[tier]: unit=e.upgraded[tier]
                    want.append((unit,count))
                with vm.draws(*rolls) as ranges:
                    r=grow(module,e,week,site=98)
                assert ranges==[(1,10)]*len(rolls)
                assert [(s.unit if s.count else -1,s.count) for s in r.guards]==[(u if n else -1,n) for u,n in want]
                # 5413: every slot of a mine draws, also when a computer hero empties it.
                e=guards(mine,ghosts=1)
                for slot in e.army:
                    slot.count=rng.choice((0,rng.randint(1,900)))
                    slot.unit=159 if slot.count else -1
                rolls=[f(*x) for _ in range(7) for f,x in ((rng.randint,(1,3)),(rng.randint,(101,103)))]
                with vm.draws(*rolls) as ranges:
                    r=enter(module,e) if i%2 else grow(module,e,week,site=53)
                assert ranges==[(1,3),(101,103)]*7
                for j,s in enumerate(r.guards):
                    n=max(50,e.army[j].count)
                    n=max(n+1,n*rolls[2*j+1]//100)+rolls[2*j]
                    if i%2: assert (s.unit,s.count)==((70,n) if j==0 else (-1,0))
                    else: assert (s.unit,s.count)==(159,n)
            # Before-battle trigger 751: the commander that waits in the last slot of a bank.
            spells=[37,27,44,29,53,43,46,53,58]
            for i in range(300):
                d,unit=rng.randint(1,400),182+i%10
                e=records["GuardForce"](day=d,difficulty=i%5,heroLevel=9,object=rng.choice((16,24,25,84,85)),
                        side=1,human=1,neutral=1,attacker=1,unit=unit,tier=6,faction=-1,health=40)
                r=vm.send("GuardForce",e,health=40,extra=-1,spell=-1)
                w=max(1,(d-1)//7)
                assert r.commander==(unit>182)
                if unit==182: continue
                assert (r.attack,r.defense,r.high,r.low)==(2*w+6,2*w+6,2*w+9,(2*w+9)//2)
                assert (r.health,r.speed,r.power,r.resistance)==(50*w+50,6+w//3,min(6,2+w//3),2*w+3)
                assert r.spell==spells[unit-183] and bin(r.abilities).count("1")==min(6,w//3+1)-(unit==188 and w>=15)
                assert r.info.decode()=="Abilities: "+"".join(c for j,c in enumerate("DOMNSEAIB2PRGCF") if r.abilities>>j&1)
                e.attacker=0
                assert not vm.send("GuardForce",e,health=40,extra=-1,spell=-1).commander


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
        e = records["WorldStack"](unit=source, width=width, count=count, tier=level-1, locked=locked, mood=mood)
        expected, ranges = (-1, 0), [(0, 99)]
        if percentile < 50 and source <= 144 and mood not in (0, 10) and not (locked and count == 1):
            if setting & 16:
                ranges.append((0, 2))
            values = dict(v955=source, v956=level, x1=percentile // 2 if width < 80 else percentile,
                          x3=int(bool(setting & 32)), y1=extra)
            for checks, target, divisor in rules:
                if target != 159 and not setting & 16:
                    continue
                if all(op(values[name], n) for name, op, n in checks):
                    expected = (target, max(1, count // divisor))
        with vm.draws(*(percentile, extra)[:len(ranges)]) as asked:
            got = vm.send("WorldStack", e, unit=-1)
        assert ((got.unit, got.count), asked) == (expected, ranges), (
            source, level, width, percentile, extra, count, locked, mood, setting, expected, got.unit, got.count)

    # Castle levels 1-7, both sides of the map-size threshold and every
    # percentile. The independent switches include the launcher's WoG preset.
    for setting in (16, 32, 127):
        with vm.profile(f"wog_world {setting}"):
            for level, width, draw in itertools.product(range(1, 8), (72, 80, 144), range(100)):
                compare(2 * (level - 1), level, width, draw, 0)
            for original, qty, third in itertools.product(
                    (13, 27, 41, 55, 69, 83, 97, 111, 131, 134, 135, 150, 196),
                    (0, 1, 2, 3, 179, 4095), range(3)):
                compare(original, 7, 144, 0, third, qty, locked=1)
                compare(original, 7, 144, 49, third, qty)
            for disposition in (0, 10):
                compare(69, 7, 144, 0, 2, mood=disposition)


def conversions(vm, ref, rng, cases):
    """Compare every table of script 78 for many sets of options and frequencies."""
    script = ref.script("wogify")
    assert len(wogify.original(script)) == 16
    # Include Sanctuary, Sphinx and their combination on both map origins.
    fixed = [set(wogify.OPTIONS), set(wogify.OPTIONS), {76}, {141}, {76,141}]
    for i in range(max(24, cases // 4)):
        options = fixed[i] if i < len(fixed) else {o for o in wogify.OPTIONS if rng.random() < .5}
        rate = None if i == 1 else 100 if i < len(fixed) else rng.choice((0, 1, 33, 50, 99, 100, 150, 1000))
        modules, bits = [f"wogify {rate}"] if rate is not None else [], 0
        for option in sorted(options):
            name, bit = wogify.OPTIONS[option]
            bits |= bit
            if not bit and name != "stones":
                modules.append(name)
        with vm.profile(*modules, f"wog_world {bits}"):
            for placed in (False, True):
                expected = list(wogify.expected(script, options, rate, placed))
                assert wogify.actual(vm, records, 196 in options, placed) == expected, (rate, options, placed)
    header = (ROOT / "tests/wogify.h").read_text(encoding="ascii")
    assert wogify.written_shares(header) == wogify.shares(script)


def world_changes(vm,ref,rng,cases):
    script=ref.script("wogify")
    assert "WOG_IFY_InitExpereinceModifiers" in script and "wog.138.lostBottle0" in script
    # Lines 499 to 512, and the values the engine has for every difficulty.
    names=("army","garrison","base","human")
    def rates(difficulty=0,saved=(0,0,0,0)):
        e=records["TrainingRates"](difficulty)
        e.saved[:]=saved
        with vm.draws():
            r=vm.send("TrainingRates",e).rates
        return tuple(getattr(r,name) for name in names)
    for tier,values in enumerate(((0,0,0),(100,10,50),(200,25,100),(300,50,200),(400,75,300),(500,100,400)),1):
        with vm.profile(f"wog_ai_experience {tier}","wog_ai_garrison 25","wog_human_multiplier 175"):
            assert {rates(d) for d in range(5)}=={(*values,100)}
    config=("wog_ai_experience 7","wog_ai_garrison 25","wog_human_multiplier 175",
            "wog_ai_multiplier 260","wog_ai_base 30")
    for args in (config,config[::-1]):
        with vm.profile(*args):
            assert rates()==(260,25,30,175)
            assert rates(saved=(1,10001,0,176))==(0,10000,30,175)
            assert rates(saved=(-1,10002,71,91))==(260,25,70,90)
    with vm.profile("wog_ai_experience 7"):
        assert rates(2)==(300,50,200,100)
    with vm.profile("wog_world 0"):
        ask=vm.send("LostBottle").text
        told=vm.send("LostBottle",records["LostBottle"](b"Beware of the frogs.")).text
        assert ask==b"Would you like to pick up the bottle?"
        assert told==b"The bottle held a hidden message, it reads:\nBeware of the frogs."
    neutral_replacements(vm,script)
    world_items(vm,script,rng,cases)
    with vm.profile("wog_world 511"):
        for spell,level,guarded in ((-1,0,0),(0,0,0),(15,3,0),(9,4,0),(6,5,0),(0,1,1)):
            with vm.draws() as ranges:
                untouched=vm.send("WorldScroll",records["WorldScroll"](spell,level,guarded))
            assert not ranges and untouched.action==0 and untouched.amount==0
        for kind,roll in itertools.product(range(2),range(100)):
            # Lines 1987 to 2037. The amounts are hundreds and chest sizes.
            pick=roll%6 if kind else roll
            with vm.draws(kind,pick) as ranges:
                r=vm.send("WorldScroll",records["WorldScroll"](0 if roll%2==0 else 17,1+roll%2,0))
            assert ranges==[(0,1),(0,5) if kind else (0,99)]
            action=r.action
            assert (action,r.amount)==((3,5+pick) if kind else (2,0) if roll>94 else
                                      (1,2 if roll<32 else 3 if roll<64 else 4))
        for obj,roll in itertools.product((16,24,25,84,85),range(2)):
            with vm.draws(roll):
                assert vm.send("BankBanner",records["BankBanner"](obj)).banners==roll+(obj==25)
        for width,x,y,pick in itertools.product((36,144),(0,31),(0,32),range(9)):
            with vm.draws(x,y,pick) as ranges:
                r=vm.send("TerrainPatch",records["TerrainPatch"](width))
            assert ranges==[(0,width-4),(0,width-4),(0,8)]
            land=[222,21,224,226,227,228,229,46,231][pick]
            assert (r.x,r.y,r.land,r.water,r.single)==(x,y,land,225,land in (21,46))


def world_items(vm,script,rng,cases):
    """Follow the counters of FU677 for a long row of artifacts."""
    body=script.split("!?FU677;",1)[1].split("!?FU678;",1)[0]
    limits={int(n):int(v) for n,v in re.findall(r"!!(?:FU|if|UN)&(?:y4=\d+/)?x(\d)>=(\d+)/",body)}
    assert limits=={1:5,4:10,5:5} and "!!FU&x2<5:E;" in body and body.count("x3>=8")==2
    # Option 237 prevents both scripted placement of the fifth combination
    # and assembling the axe. Ordinary map placement stays off either way.
    for banned in (False, True):
        with vm.profile("wog_world 64",f"wog_artifact_bans {int(banned) << 22}"):
            opts=vm.send("MapOptions",records["MapOptions"](1,1,1))
            assert opts.artifacts[158]==1
            assert {i for i in range(171) if opts.noAssembly[i]}==({10,16,28,22} if banned else set())
            e=records["WorldItem"](id=129,quality=16)
            result=records["WorldItemResult"](id=-1)
            result.counters[4]=4
            r=vm.send("WorldItem",e,result)
            assert (r.id,r.counters[4],r.counters[7])==((-1,5,0) if banned else (158,0,1))
    new=(141,142,143,159,160)
    for case in range(max(8,cases//8)):
        with vm.profile("wog_world 64"):
            available=[0]*171
            for i in (*new,146,155,156,157,158):
                available[i]=case==0 or rng.random()<.8
            commanders=case==0 or rng.random()<.7
            officers=commanders and available[146]
            start=[rng.randrange(n) for n in (6,6,8,10,4)]
            with vm.draws(*start) as ranges:
                counters=vm.send("WorldItems").counters
            assert ranges==[(0,5),(0,5),(0,7),(0,9),(0,3)]
            x={**dict(zip(range(1,6),start)),7:0,8:0,9:0}
            for _ in range(300):
                quality=rng.choice((2,4,8,16,1))
                item=rng.choice((rng.randrange(7,128),rng.randrange(129,141),rng.randrange(171)))
                e=records["WorldItem"](id=item,quality=quality,custom=rng.random()<.1,
                                       banned=rng.random()<.1,commanders=commanders)
                e.available[:]=available
                want,asked,fed=-1,[],[]
                if not (item<7 or item==128 or item>=141 or e.banned or e.custom):
                    def pick(low,high):
                        asked.append((low,high))
                        fed.append(rng.randint(low,high))
                        return fed[-1]
                    if item>=129:
                        x[5]+=1
                        if x[5]>=5 and x[9]<2:
                            want=158; x[9]+=1; x[5]=0
                    elif quality==16:
                        x[2]+=1
                        pool=[i for i in new if available[i]]
                        if x[2]>=5 and pool:
                            want=pool[pick(0,len(pool)-1)]; x[2]=0
                    else:
                        x[3]+=quality==8
                        x[4]+=quality==4
                        if quality==8 and x[3]>=8:
                            pool=[(157,7)]*bool(available[157])+[(155,8)]*bool(available[155] and officers)
                            if pool:
                                kind,count=pool[pick(0,len(pool)-1)]
                                if x[count]<2: want=kind
                                x[count]+=1
                                if x[count]<=2: x[3]=0
                        if quality==4 and x[4]>=10 and available[156]:
                            want=156; x[4]=0
                        if want<0 and officers:
                            x[1]+=2<=quality<=8
                            if x[1]>=5:
                                want=146+pick(0,8); x[1]=0
                with vm.draws(*fed) as ranges:
                    r=vm.send("WorldItem",e,id=-1,counters=counters)
                assert (r.id,ranges,r.minor)==(want,asked,146<=want<=154),(item,quality,x,want,r.id)
                counters=r.counters


def cheat_controls(vm,ref,rng,cases):
    texts=ref.texts("wog_cheat_menu")
    names=schema.editCommand.names.split()
    steps=schema.cheatStep.names.split()
    lists=schema.cheatList.names.split()
    operations=schema.cheatOperation.names.split()
    boxes=schema.boxKind.names.split()
    known=dict(creature=[("Pikeman","Pikemen"),("Halberdier","Halberdiers"),("Silver Pegasus","Silver Pegasi")],
               artifact=[("Spell book",),("Spell Scroll",),("Grail",),("Centaur's Axe",)],
               spell=[("Summon Boat",),("Scuttle Boat",),("Visions",),("Slow",)],
               skill=[("Pathfinding",),("Archery",),("Logistics",),("Eagle Eye",)],
               building=[("Mage Guild Level 1",),("Mage Guild Level 2",),("Tavern",)])

    def is_text(got,key):
        parts=re.split(r"%[XYZV]-?\d+",texts[str(key)])
        return re.fullmatch(".*".join(re.escape(p.rstrip() if i==len(parts)-1 else p) for i,p in enumerate(parts))+r"\s*",
                            got.decode("cp1252"),re.S)

    def look(kind,words,part):
        w=words.lower().strip()
        for i,forms in enumerate(known[kind]):
            for name in forms:
                n=name.lower()
                if (n==words.lower() if not part else w and w in n): return i
        return -1

    def play(entry,*answers,**fields):
        """Runs the menu like era_editor.cpp. A text is typed, a number chosen."""
        e=records["CheatMenu"](entry=names.index(entry),slot=-1,unit=-1,uses=3,cheatMode=1,path=b"C:\\dump.txt")
        for key,value in {"name":b"Solmyr",**fields}.items():
            if isinstance(value,(list,tuple)): getattr(e,key)[:]=value
            else: setattr(e,key,value)
        answers,done,uses,shown=list(answers),[],0,[]
        while True:
            r=vm.send("CheatMenu",e)
            for c in r.changes[:r.count]:
                done.append((operations[c.operation],c.id,c.value)+((True,) if c.assign else ())
                            +((c.unit,) if c.unit>=0 else ()))
            uses+=r.uses
            step=steps[r.action]
            if step=="close": break
            line,reply=b"",0
            if step=="find":
                reply=look(lists[r.kind],bytes(r.words).split(b"\0")[0].decode(),r.part)
            elif step=="name":
                line=known[lists[r.kind]][r.id][-1].encode()
            else:
                kind=boxes[r.box.kind]
                shown.append((kind,bytes(r.box.text).split(b"\0")[0]))
                assert shown[-1][1]
                if kind=="line":
                    assert r.box.title and r.box.cancel
                    line=answers.pop(0)
                    if isinstance(line,tuple): line,reply=line[0].encode(),-1
                    else: line,reply=line.encode(),5
                elif kind!="message": reply=answers.pop(0)
            e.replies[e.asked]=reply
            e.lines[e.asked].value=line
            e.asked+=1
        assert not answers,answers
        return done,uses,shown

    def check(result,done,uses,last=None):
        got=[c for c in result[0] if c[0]!="remember"]
        assert (got,result[1])==(done,uses),result
        kind,text=result[2][-1]
        if last: assert kind=="message" and is_text(text,last),(text,last)
        else: assert kind!="message",result

    def click(event):
        return issue(vm, "wog_cheat_menu", event)

    with vm.profile("wog_cheat_menu 1", "wog_options 4096"):
        hotkey = screen_event(device=1, down=1, role="radar", alt=1, clicks=2)
        assert not click(hotkey).action
        assert play("town",uses=999)==([],0,[])
    with vm.profile("wog_cheat_menu 0"):
        for screen, role in ((0, "radar"), (0, "heroLocator"), (0, "townLocator"), (2, "spellbook")):
            trigger = screen_event(screen=screen, device=1, down=1, role=role, alt=1,
                                   clicks=2, cheatMode=1, network=1, slot=0)
            r = click(trigger)
            assert not r.action and r.clicks == 2
            trigger.network = 0
            assert requested(click(trigger)) == "edit"
        for uses in (0,998,999,1000,2147483647):
            assert play("town",12,uses=uses)[0]==[("remember",2,12)]

        # Each toggle consumes exactly three clicks.
        trigger = screen_event(device=1, down=1, role="radar", alt=1)
        for i in range(7):
            r = click(trigger)
            assert requested(r) == ("edit" if i%3==2 else "consume") and r.clicks == (i+1)%3
            assert names[r.entry]==("toggle" if i%3==2 else "close")
            trigger.clicks=r.clicks
        trigger.device=2
        assert click(trigger).clicks == 0
        trigger = screen_event(device=1, down=1, role="heroLocator", alt=1, slot=0, clicks=2)
        r = click(trigger)
        assert (r.action, r.clicks) == (0, 0)
        for role, name in (("heroPortrait", "hero"), ("heroLocator", "hero"), ("townLocator", "town")):
            for i in range(5):
                trigger = screen_event(device=1, down=1, role=role, slot=i, alt=1, cheatMode=1)
                r = click(trigger)
                assert (requested(r), names[r.entry], r.selection) == ("edit", name, i)
        for shift, ctrl, entry in ((1, 0, "reveal"), (0, 1, "hide"), (1, 1, "close")):
            trigger = screen_event(device=1, down=1, role="radar", shift=shift, ctrl=ctrl, alt=1, cheatMode=1)
            assert names[click(trigger).entry] == entry
        for role, entry, index in ([("army", "slot", i) for i in range(7)] +
                [("artifact", "gear", -1), ("spellbook", "spells", -1), ("backpack", "gear", -1),
                 ("luck", "luck", -1), ("morale", "morale", -1), ("mana", "mana", -1),
                 ("experience", "experience", -1), ("experienceIcon", "experience", -1)] +
                [("primary", "primary", i) for i in range(4)]):
            trigger = screen_event(screen=2, device=1, down=1, role=role, slot=index, alt=1, cheatMode=1)
            r = click(trigger)
            assert (requested(r), names[r.entry], r.selection) == ("edit", entry, index)
        trigger = screen_event(screen=2, device=1, down=1, skillsArea=1, alt=1, cheatMode=1)
        assert names[click(trigger).entry] == "skills"
        trigger.skillsArea = 0
        assert requested(click(trigger)) == "consume"

        for mode,uses,text in ((0,0,177006),(1,0,177007),(1,1,177007),(1,999,177007)):
            done,_,shown=play("toggle",1,cheatMode=mode,uses=uses)
            assert done==[("switch",0,1-mode)] and is_text(shown[0][1],text)
            assert (b"1 time " in shown[0][1])==(uses==1)
            assert (b"999 times " in shown[0][1])==(uses==999)
            assert play("toggle",0,cheatMode=mode,uses=uses)[0]==[("forget",0,1-mode)]
        check(play("reveal",1),[("reveal",0,0)],1)
        check(play("hide",1),[("hide",0,0)],1)
        check(play("hide",0),[],0)

        # The menu of a hero, with the row of last time marked.
        done,_,shown=play("hero",12)
        assert done==[("remember",0,12)]
        for line,want,uses,last in (
                ("45 Silver Pegasi",[("unit",2,45)],1,None),("45 silver peg",[("unit",2,45)],1,None),
                ("3 Dragons",[],0,177031),("-3",[],0,None),("197",[],0,177033+1),("Dragon",[],0,177032),("   ",[],0,None),
                (("7 Pikeman",),[],0,None)):
            check(play("hero",1,line),want,uses,last)
        check(play("hero",1,"Pikeman","12"),[("unit",0,12)],1)
        for line in ("0","-1","x","1x",("1",)):
            check(play("hero",1,"0",line),[],0)
        check(play("hero",1,"0","5"),[("unit",0,5)],1)
        check(play("hero",1,"0 Pikemen"),[],0,177200)
        for line,mode,value in (("500",3,500),("=500",2,500),("3 ranks",4,3),("=3 rank",12,3),
                ("-20",3,-20),("=0",2,0),("=0 ranks",12,0),("=11 ranks",12,11),("-1 rank",4,-1),
                ("10 RANKS",4,10),("134750",3,134750),("134751",3,134751),
                ("161700",3,161700),("=161700",2,161700)):
            check(play("hero",2,line),[("training",-1,value,mode)],1)
            check(play("slot",2,line,slot=4,unit=1,count=1,unitName=b"Halberdier"),[("training",4,value,mode)],1)
        for line,last in (("161701",177042),("=161701",177042),("11 ranks",177043),("=12 ranks",177043),
                          ("-11 ranks",177043),("12 ranks",177043),("x",None),("2 weeks",None)):
            check(play("hero",2,line),[],0,last)
        for line,want,uses,last in (
                ("Grail",[("artifact",2,1)],1,None),("centaur",[("artifact",3,1)],1,None),
                ("delete Grail",[("loss",2,1)],1,None),("DeLeTe  2",[("loss",2,1)],1,None),
                ("e grail",[],0,177048),("delete",[],0,177048),("0 Grail",[],0,177048),
                ("170",[("artifact",170,1)],1,None),("171",[],0,177047),
                ("1070",[("artifact",1070,1)],1,None),("1071",[],0,177047),("0",[("artifact",0,1)],1,None),
                ("delete 0",[("loss",0,1)],1,None),("del 1070",[("loss",1070,1)],1,None),
                ("Visions",[("artifact",1003,1)],1,None),("delete Visions",[("loss",1003,1)],1,None),
                ("xyz",[],0,177048)):
            check(play("gear",line),want,uses,last)
        for answers,want,uses,last in (
                (("1","70"),[],0,177052),(("1","slow"),[("artifact",1004,1)],1,None),
                (("Spell Scroll","Slow"),[("artifact",1004,1)],1,None),(("scroll","1070"),[("artifact",1070,1)],1,None),
                (("delete scroll","Slow"),[("loss",1004,1)],1,None),(("delete scroll","xyz"),[],0,177053),
                (("Spell Scroll","xyz"),[],0,177053),(("c",("",)),[],0,None),(("c",("x",)),[],0,None),
                (("Spell Scroll","Gra"),[],0,177053),(("delete Spell Scroll","Gra"),[],0,177053),
                (("1","Gra"),[],0,177053)):
            check(play("gear",*answers),want,uses,last)
        for verb,op in (("","artifact"),("delete ","loss")):
            for term in ("1","Spell Scroll","scroll"):
                for spell in (0,1,68,69,1001,1070):
                    encoded=spell+1001 if spell<1001 else spell
                    check(play("gear",verb+term,str(spell)),[(op,encoded,1)],1)
                for answer in ("", "  ", ("Slow",)):
                    check(play("gear",verb+term,answer),[],0)
        # XP belongs to the game. Explicit level gaps must leave it untouched.
        for level in (*range(1,76),88):
            check(play("experience",f"={level} levels"),[("level",0,level)],1)
            if level>=2:
                check(play("experience","1 level",level=level-1),[("level",0,level)],1)
        for level in range(76,88):
            done,count,shown=play("experience",f"={level} levels")
            assert not done and not count and b"1 through 75" in shown[-1][1]
            check(play("experience",f"{level-75} levels",level=75),[("level",0,88)],1)
        for line,want,last in (("250",("experience",0,250),None),("=250",("experience",0,250,True),None),("0",None,177058),
                ("-1 levels",None,177059),("2073739176",None,177060),("2073739176 levels",None,177061),
                ("=89 levels",None,177061),("89 levels",None,177061),("=123456789123 levels",None,177061)):
            check(play("experience",line),[want] if want else [],int(want is not None),last)
        check(play("experience","1 level",level=88),[],0,177061)
        for kind,word,none in (("luck","luck",177089),("morale","morale",177091),("movement","move",177093),
                ("mana","spell points",177096),("mana","mana",177096)):
            for line,want,last in ((f"3 {word}",(kind,0,3),None),(f"={word}",None,None),(f"=-3 {word}",(kind,0,-3,True),None),
                    (f"0 {word}",(kind,0,0),none),(f"=0 {word}",(kind,0,0,True),None)):
                if want: check(play("hero",5,line),[want],1,last)
            check(play("hero",5,word,"7"),[(kind,0,7)],1)
            check(play("hero",5,word,"x"),[],0,177104)
            check(play("hero",5,word,"0"),[(kind,0,0)],0,177105)
        check(play("hero",5,"5"),[],0,177087)
        check(play("hero",5,"xyz"),[],0,177097)
        for line,want,last in (("69",("spell",69,1),None),("70",None,177110),("0",("spell",0,1),None),("delete 0",("spell",0,0),None),
                ("DEL 69",("spell",69,0),None),("delete",None,177111),("del 70",None,177110),
                ("del Slow",("spell",3,0),None),("boat",("spell",0,1),None),("xyz",None,177111)):
            check(play("spells",line),[want] if want else [],int(want is not None),last)
        for line,want,last in (("5 gold",("resource",6,5,4),None),("=5 all",("resource",10,5,True,4),None),
                ("0 ore",("resource",2,0,4),177122),("9",None,177114),("xyz",None,177133)):
            check(play("hero",10,line,owner=4),[want] if want else [],int(want is not None),last)
        for listed,owner in itertools.product((0,1),range(8)):
            check(play("hero",10,"mithril","=6",owner=owner,listed=listed),[("resource",7,6,True,owner)],1)
        check(play("town",10,"gems","0",owner=4),[("resource",5,0,4)],0,177149)
        def skills(*values): return [("primary",i,v,True) for i,v in enumerate(values) if v is not None]
        now=(5,6,2,98)
        for line,want,uses,last in (
                ("3 all",skills(8,9,5,99),1,None),("-9 attack",skills(0),1,None),("-9 power",skills(None,None,1),1,None),
                ("=300 defence",skills(None,99),1,None),("=-1 knowledge",skills(None,None,None,1),1,None),
                ("=0 power",skills(None,None,1),1,None),("=0 spell power",skills(None,None,1),1,None),
                ("=0 attack",skills(0),1,None),("0 attack",[],0,177159),("=0 defense",skills(None,0),1,None),
                ("=0 all",skills(0,0,1,1),1,None),("4",[],0,177152),("xyz",[],0,177160)):
            check(play("hero",7,line,primary=now),want,uses,last)
        for kind in range(4):
            check(play("primary","2",index=kind,primary=now),[("primary",kind,min(99,now[kind]+2),True)],1)
            check(play("primary","x",index=kind,primary=now),[],0,177168)
            check(play("primary","0",index=kind,primary=now),[],0,177169)
            check(play("primary","=0",index=kind,primary=now),[("primary",kind,int(kind>=2),True)],1)
            check(play("primary","=250",index=kind,primary=now),[("primary",kind,99,True)],1)
        for answers,want,uses,last in (
                (("advanced Eagle Eye",),("skill",3,2),1,None),(("delete Archery",),("skill",1,0),1,None),
                (("basic Archery",),("skill",1,1),1,None),(("exp logis",),("skill",2,3),1,None),(("Archery",4),("skill",1,3),1,None),
                (("Archery",5),None,0,None),(("1",1),("skill",1,0),1,None),(("28",),None,0,177176),(("xyz",),None,0,177177),
                (("delete 0",),("skill",0,0),1,None),(("Expert 0",),("skill",0,3),1,None),
                (("delete basic Archery",),None,0,177177),(("e Archery",),None,0,177177),
                (("expert",),None,0,177177),(("advanced 28",),None,0,177176)):
            check(play("skills",*answers),[want] if want else [],uses,last)
        for row,previous in itertools.product(range(1,10),range(8)):
            owner=-1 if row==9 else row-1
            for entry,choice in (("hero",9),("town",2)):
                changed=owner!=previous
                check(play(entry,choice,row,owner=previous),
                      [(entry+"Owner",0,owner)] if changed else [],int(changed))
        check(play("town",2,9,owner=-1),[],0)
        check(play("town",2,1,owner=-1),[("townOwner",0,0)],1)
        assert play("hero",11,1)[0]==[("remember",0,11),("report",0,0)]

        # Lines 1284 to 1383: a slot of the army.
        full=dict(slot=2,unit=1,count=9,unitName=b"Halberdiers")
        for line,want,uses,last in (
                ("5",("stack",2,5,1),1,None),("-5",("stack",2,-5,1),1,None),("=5",("stack",2,5,True,1),1,None),
                ("=0",("stack",2,0,True,1),1,None),("0",None,0,None),("Pikeman",("stack",2,0,0),1,None),
                ("4 pikemen",("stack",2,4,0),1,None),("=4 pikemen",("stack",2,4,True,0),1,None),("xyz",None,0,177198)):
            check(play("slot",1,line,**full),[want] if want else [],uses,last)
        for line,want,uses,last in (
                ("5",None,0,177196),("0",None,0,177197),("4 Pikemen",("stack",2,4,0),1,None),("Pikemen",None,0,177199),
                ("0 Pikemen",None,0,177200),("-1 Pikemen",None,0,177201)):
            check(play("slot",line,slot=2),[want] if want else [],uses,last)

        # Lines 1413 to 1560: a town.
        for line,want,uses,last in (
                ("Tavern",("build",2,1),1,None),("remove Tavern",("build",2,0),1,None),("rem mage guild level 2",("build",1,0),1,None),
                ("build tav",("build",2,1),1,None),("43",("build",43,1),1,None),("44",None,0,177215),("remove 0",("build",0,0),1,None),
                ("rem 43",("build",43,0),1,None),("remove 44",None,0,177215),("BUILD 0",("build",0,1),1,None),
                ("all",("buildAll",0,1),1,None),("remove all",("buildAll",0,0),1,None),("xyz",None,0,177217)):
            check(play("town",1,line),[want] if want else [],uses,last)

    with vm.profile("wog_cheat_menu 1","gem_fixes"):
        check(play("primary","=250",index=0,primary=now),[("primary",0,249,True)],1)
        check(play("hero",7,"=250 all",primary=now),skills(249,249,249,249),1)
        check(play("hero",7,"100 knowledge",primary=now),skills(None,None,None,198),1)


def battlefields(vm,rng):
    """Window 448 of "custom battlefield.erm", lines 20 to 51."""
    pane,now=Pane(vm,"battlefield"),0
    with vm.draws() as draws:
        for i,field in enumerate([6,7,8,7,7,1,9]+[rng.randint(1,9) for _ in range(40)]):
            item=field+(41 if i%2 else 1)
            pane.do("press",item)
            lit={mark for (mark,op),frame in pane.items.items() if op=="frame" and frame}
            assert lit=={field+41} and (38,"frame") not in pane.items
            assert pane.sound==(b"Button.wav" if field!=now else b"") and pane.values[0]==field
            assert pane.do("release",item).close=="stay" and pane.values[0]==field
            now=field
        assert pane.do("press",38).close=="stay" and pane.values[0]==now
    assert not draws
    assert pane.do("release",30722).close=="accept" and pane.values[0]==now
    with vm.draws(7) as ranges:
        assert pane.do("release",38).close=="accept" and pane.values[0]==7
    assert ranges==[(1,9)]


def trainer_controls(vm,ref,rng,cases):
    script=erm.Erm(ref.root)
    for name in "1000 trainerx - consts.erm","1000 trainerx - stdlib.erm","trainer.erm":
        script.load(name,"TrainerX/Data/s/lib")
    def ask(name,*params):
        answer=erm.Ref(script,"v",1)
        script.call(name,[*params,answer])
        return answer.of
    invalid=set()
    for line in ref.script("trainer").splitlines():
        if "Array_Push" in line and "invalidObjects" in line:
            invalid.update(map(int,re.findall(r"/(\d+)",line)))
    assert 114 in invalid and 205 in invalid and "/202/205/(OBJ_HERO);" in ref.script("trainer")
    commands=schema.editCommand.names.split()
    mods=("trainer","trainer_battlefield","trainer_tile_hint 0","wog_cheat_menu")
    def dialog(cmd,answer="",index=-1,level=1,**keys):
        e=records["EditDialog"](trainer=1,command=commands.index(cmd),index=index,slot=-1,
                                answer=answer.encode(),level=level,choice=-1,top=3,asked=answer!="",**keys)
        return vm.send("EditDialog",e)
    for order in (mods,mods[::-1]):
        with vm.profile(*order):
            bars = records["EditDialog"](trainer=1, command=commands.index("resources"), index=7,
                                         slot=-1, level=1, choice=-1, top=3, ctrl=1, mithril=1)
            bars.stocks[7] = -2
            added = vm.send("EditDialog", bars)
            assert added.action == 3 and added.value == 98
            for screen, button, op in [(0, "F2", "selectHero"), (0, "F3", "scanner"), (0, "F6", "tools"),
                                       (1, "F2", "terrain"), (1, "F3", "battle")]:
                e = screen_event(screen=screen, down=1, localSide=1, key=button)
                source = "trainer_battlefield" if op == "terrain" else "trainer"
                r = issue(vm, source, e)
                assert requested(r) == "trainer" and commands[r.entry] == op
                e.down = 0
                assert not issue(vm, source, e).action
            for tool in range(10):
                e = screen_event(down=1, scanner=1, alt=1, role="map", device=1, tool=tool)
                r = issue(vm, "trainer", e)
                assert (requested(r), commands[r.entry], r.selection) == ("trainer", "map", tool)
            for obj,name in ((53,b"Gold Mine"),(34,b"Gem"),(98,b"Steadwick")):
                e=records["EditDialog"](trainer=1,command=commands.index("map"),index=2,
                                        slot=-1,level=1,choice=-1,top=3,object=obj,recipient=1,name=name)
                e.names[1].value,e.names[7].value=b"Blue",b"Pink"
                r=vm.send("EditDialog",e)
                assert r.title.startswith(b"Choose a new owner for "+name+b".")
                assert (b"8 active heroes" in r.title)==(obj==34)
                assert r.value==1 and r.labels[7].value==b"Pink" and r.ids[8]==8
            for obj in (55,109,112):
                for holder in (0,1,8):
                    for mills in (0,1):
                        r=dialog("map",index=2,object=obj,holder=holder,mills=mills,recipient=0,alt=1)
                        assert r.action==(3 if mills and holder!=0 else 0)
                    r=dialog("owner",index=0,object=obj,holder=holder,mills=1)
                    assert r.action==(3 if holder!=0 else 0)
            for status in (0,1,2):
                npc=records["Commander"](status=status)
                dismiss=dialog("commander",shift=1,commander=npc,officers=1)
                assert dismiss.action==(3 if status==1 else 0)
                if status==1:
                    assert dismiss.value==2
                for modifier in ("ctrl","alt"):
                    revive=dialog("commander",commander=npc,officers=1,**{modifier:1})
                    assert revive.action==(3 if status==2 else 0)
                    if status==2:
                        assert revive.value==1
                plain=dialog("commander",commander=npc,officers=1,subject=b"Gem")
                assert plain.action==(0 if status==1 else 3)
                assert plain.notice==(b"Gem recruits a new commander.",b"",b"The commander is revived!")[status]
            battlefields(vm,rng)
            for button in (4,5):
                yes=dialog("spells",index=button,agreed=1)
                shift=dialog("spells",index=button,shift=1,agreed=-1)
                assert (yes.action,shift.action)==(3,3)
                assert (yes.value,shift.value)==((1,0) if button==4 else (0,1))
                assert commands[shift.command]=="spellsAll" and shift.index==-1
                assert not dialog("spells",index=button,agreed=0).action
            for creature,machine in ((146,4),(147,6),(148,5)):
                for route in (-1,creature):
                    r=dialog("troops",index=route,found=creature,agreed=-1)
                    assert (r.action,commands[r.command],r.index)==(5,"gear",machine)
                    r=dialog("troops",index=route,found=creature,agreed=1)
                    assert (r.action,commands[r.command],r.index,r.value)==(3,"gear",machine,1)
                    assert not dialog("troops",index=route,found=creature,agreed=0).action
            for item in (1,7):
                r=dialog("gear",index=item,found=item,owned=1,shift=1)
                assert (r.action,r.mode,r.index)==(3,2,item) and r.sound.startswith(b"pickup")
                r=dialog("gear",index=item,found=item,owned=0,shift=1)
                assert not r.action and not r.sound
            # Cancel never returns to the handler. OK on a blank line repeats like Alt.
            repeat_place=records["EditDialog"](trainer=1,command=commands.index("map"),index=4,
                                                  object=0,level=1,top=3)
            assert vm.send("EditDialog",repeat_place).action==2
            repeat_place.asked=1
            r=vm.send("EditDialog",repeat_place)
            assert (r.action,r.target)==(3,b".")
            assert dialog("map",index=4,alt=1).target==b"."
            for i in range(232):
                r=dialog("map",str(i)+" 2",4)
                assert (r.action==3)==(i not in invalid|{0,34})
            for i in range(cases//2):
                # Lines 1379 to 1424: a typed number, a step of ten with Control or Shift, 74 with Alt and the arrows.
                now,new=(rng.choice((rng.randint(1,120),rng.randint(1,6424))) for _ in range(2))
                now=ask("trainer_GetFixedLv",now,0)
                for r,goal,up in ((dialog("levels",str(new),level=now),new,0),(dialog("levels",level=now,ctrl=1),now+10,1),
                                  (dialog("levels",level=now,shift=1),now-10,0),(dialog("levels",level=now,alt=1),74,0),
                                  (dialog("levels",level=now,index=1),now+1,1),(dialog("levels",level=now,index=2),now-1,0)):
                    level=ask("trainer_GetFixedLv",goal,up)
                    assert r.level==level and (r.action==3)==(level!=now),(now,goal,up,level)
                    # Up to level 74 the game itself knows the experience.
                    assert r.amount==(ask("trainer_GetExpRequirementOfLevel",level) if level>74 else 1508362195 if r.amount else 0)
            for i in range(cases//2):
                month,week,day=rng.randrange(90000),rng.randrange(9),rng.randrange(12)
                r=dialog("day",f"{month}/{week}; {day}")
                assert (r.month,r.week,r.day)==(max(1,min(month,65535)),max(1,min(week,4)),max(1,min(day,7)))
            # "-1000 trainerx - tile hint.erm": a hero counts instead of the subtype, a town has its number.
            for kind,number,hero,city in (98,7,-1,12),(34,0,155,-1),(5,20,-1,-1):
                e=records["AdventureLook"](phase=schema.lookPhase.names.split().index("suffix"),
                    x=17,y=2,z=1,object=kind,subtype=number,hero=hero,city=city,active=1)
                line=ref.say("trainer.hintCoord",x=17,y=2,z=1,objType=kind,objSubtype=hero if kind==34 else number)
                assert vm.send("AdventureLook",e).suffix==line+(b" [12]" if kind==98 else b"")
                e.popup=True
                assert not vm.send("AdventureLook",e).suffix
                e.popup=False
                for e.active in -1,0:
                    assert not vm.send("AdventureLook",e).suffix
                e.active,e.phase=1,schema.lookPhase.names.split().index("prefix")
                assert not vm.send("AdventureLook",e).suffix


def f32(x):
    return struct.unpack("<f",struct.pack("<f",x))[0]


def float_bits(x):
    return struct.unpack("<i",struct.pack("<f",x))[0]


def bits_float(x):
    return struct.unpack("<f",struct.pack("<i",x))[0]


def formations(vm, ref, rng, cases):
    script=ref.script("mixed_neutrals")
    consts=(ref.root/"Mods/Era Erm Framework/Data/s/lib/9999 era - consts.erm").read_bytes().decode("latin1")
    const={k:int(v) for k,v in re.findall(r"DC\((\w+)\)\s*=\s*(-?\d+)\b",consts)}
    # The registered creatures, the towns they move to and the allies.
    regular=set()
    for a,b in re.findall(r"RegularMonsterRange\):P\((\w+)\)/\((\w+)\)",script):
        regular|=set(range(const[a],const[b]+1))
    towns={const[a]:const[b] for a,b in re.findall(r"!!MA:O\((\w+)\)/\((\w+)\);",script)}
    towns.update({i:i-150 for i in range(150,159)})
    towns.update({i:8 for i in range(164,168)})
    allies={}
    for line in re.findall(r"mix_SetFactionAllies\):P(\S+);",script):
        row=line.replace("(","").replace(")","").split("/")
        allies[const[row[0]]]=[(const[a],int(b)) for a,b in zip(row[::2],row[1::2])]
    assert len(regular)==166 and len(allies)==9 and allies[3]==[(3,100),(4,50),(5,50)]
    weights=[None]+[[int(x) for x in m.split("/")] for m in re.findall(r"VR\(weights\)&\(preset\)=\d:C([\d/]+);",script)]
    path=ref.root/"Mods/Mixed Neutrals/Lang/mixed neutrals stack count.json"
    custom=json.loads(path.read_text(encoding="utf-8-sig"))["mix"]["stackCount"]
    assert int(custom["enabled"])>0
    weights.append([int(custom.get(f"chance{i}",0)) for i in range(1,8)])
    places=[[int(x) for x in m.split("/")] for m in re.findall(r"stackPosTable\[\d+\]\):C([\d/]+);",script)]
    with vm.profile("mixed_neutrals"):
        for unit in range(197):
            e=records["Creature"](id=unit)
            r=vm.send("Creature",e,town=-1,mixTown=-1)
            assert r.town==-1 and r.mixTown==towns.get(unit,-1)
        for i in range(cases):
            e=records["MixSeed"](count=rng.randint(1,4095),preset=i%5)
            e.unit=rng.choice([x for x in regular if x!=130])
            for n in range(197):
                e.faction[n]=towns.get(n,-1 if n==130 else n%9)
                e.tier[n],e.fight[n]=rng.randrange(7),rng.randint(20,9000)
            if i%3==0:
                # No creature of these levels lives in one of the towns.
                for n in range(197):
                    if e.faction[n]==(allies[e.faction[e.unit]][1][0]): e.tier[n]=(e.tier[e.unit]+3)%7
            rolls,asked=[],[]
            def roll(a,b):
                rolls.append(rng.randint(a,b)); asked.append((a,b)); return rolls[-1]
            count=roll(2,4)
            target=0
            if e.preset:
                n=roll(1,sum(weights[e.preset]))
                for target,w in enumerate(weights[e.preset],1):
                    n-=w
                    if n<=0: break
                count=min(count,target)
            share=f32(1/count)
            slots=[[-1,0.0] for _ in range(7)]
            for k,at in enumerate(places[count-1]):
                who=e.unit
                if k:
                    low,high=max(0,e.tier[e.unit]-1),min(6,e.tier[e.unit]+1)
                    choices=[]
                    for town,w in allies[e.faction[e.unit]]:
                        pool=sorted((x for x in regular if e.faction[x]==town and low<=e.tier[x]<=high),
                                    key=lambda x:(e.tier[x],x))
                        if pool: choices.extend([pool]*w)
                    pool=choices[roll(1,len(choices))-1]
                    who=pool[roll(1,len(pool))-1]
                slots[at]=[who,share]
            sources=[k for k in range(7) if slots[k][0]>=0]
            free=[k for k in range(7) if slots[k][0]<0]
            if target>len(sources):
                for k,at in enumerate(sources):
                    parts=target//len(sources)+(k<target%len(sources))
                    slots[at][1]=f32(slots[at][1]/parts)
                    for _ in range(parts-1): slots[free.pop(0)]=list(slots[at])
            init=records["MixSeedResult"]()
            for row in init.slots: row.unit=-1
            with vm.draws(*rolls) as ranges:
                r=vm.send("MixSeed",e,init)
            assert ranges==asked and r.known and r.count==e.count
            assert [[x.unit,bits_float(x.weight)] for x in r.slots]==slots
            assert {x.spread for x in r.slots}=={0 if target else 4}
            place=records["MixArmy"](unit=e.unit,count=e.count,fight=e.fight[e.unit],x=5,y=3,z=1,seed=i,slots=r.slots)
            place.values[:]=[e.fight[x.unit] if x.unit>=0 else 0 for x in r.slots]
            empty=records["MixArmyResult"]()
            empty.units[:]=[-1]*7
            formed=vm.send("MixArmy",place,empty)
            parts=mix_army(e.count,e.fight[e.unit],[(x.unit,bits_float(x.weight),x.spread) for x in r.slots],e.fight)
            assert formed.known and (list(formed.units),list(formed.counts))==parts[:2], (i,parts)
            assert bits_float(formed.reserve)==parts[2]
            # Ten thousand creatures of the Difficulty Mod behind a stack of 4000.
            place.count,place.full=4000,10000
            big=vm.send("MixArmy",place,empty)
            assert list(big.counts)==mix_army(10000,place.fight,[(x.unit,bits_float(x.weight),x.spread) for x in r.slots],e.fight)[1]
            fate=records["MixResult"](unit=e.unit,count=e.count,reserve=formed.reserve)
            left=0.0
            whole=0.0
            for k in range(7):
                u,n=formed.units[k],formed.counts[k]
                stay=rng.randint(0,n) if u>=0 else 0
                fate.original[k].unit,fate.original[k].count=u,n
                fate.survivors[k].unit,fate.survivors[k].count=(u if stay else -1),stay
                if u>=0:
                    fate.original[k].fight=fate.survivors[k].fight=e.fight[u]
                    whole=f32(whole+f32(e.fight[u]*n))
                    if stay: left=f32(left+f32(e.fight[u]*stay))
            spare=bits_float(formed.reserve)
            now=0 if left<=0 else min(e.count,int(max(1,min(4095,f32(f32(f32(f32(left+spare)/f32(whole+spare))*e.count)+f32(.99))))))
            assert vm.send("MixResult",fate).count==now
        q = records["AdventureQuery"](purpose=schema.queryPurpose.names.split().index("disposition"))
        q.offer.visit.object = 54
        with vm.draws():
            for mood in range(32):
                q.disposition = mood
                r = vm.send_one("mixed_neutrals", "AdventureQuery", q)
                assert r.handled and r.mood == min(mood, 10) and not r.stay
            q.mix.chosen, q.mix.enabled, q.mix.relentless = 1, 1, 1
            q.disposition, q.mix.aggression = 5, -2
            for q.band.left in (0, 1):
                r = vm.send_one("mixed_neutrals", "AdventureQuery", q)
                assert r.handled and r.mood == 3 and r.stay == (not q.band.left)
            q.purpose = 1
            assert not vm.send_one("mixed_neutrals", "AdventureQuery", q).handled
        view=records["MixView"](count=1500,hint=1,name=b"Archers")
        for k in range(3): view.parts[k]=float_bits(1/3)
        assert vm.send("MixView",view).text==b"A Legion (1000+) of Archers"
        view.count,view.full=4000,9000
        assert vm.send("MixView",view).text==b"8K+ Archers"
        view.full=0
        view.parts[2]=0
        assert vm.send("MixView",view).text==b"2K+ Archers"


def mix_army(count,fight,slots,values):
    """mix_ReadTileNeutrals in plain steps, for the two spreads in use."""
    total=f32(f32(count)*fight)
    units,amounts=[-1]*7,[0.0]*7
    spread=[]
    for i,(unit,weight,way) in enumerate(slots):
        if unit<0: continue
        units[i],amounts[i]=unit,f32(f32(total*weight)/values[unit])
        if way: spread.append(i)
    free=[i for i in range(7) if units[i]<0]
    if free and spread:
        each,extra=divmod(len(free),len(spread))
        for i in (3,2,4,1,5,0,6):
            if i not in spread: continue
            n=each+(extra>0)
            extra=max(0,extra-1)
            if not n: break
            unit,part=units[i],f32(amounts[i]/(n+1))
            units[i],amounts[i]=-1,0.0
            free=sorted(free+[i])
            gap,more=divmod(len(free)-n-1,n)
            at=0
            for k in range(n+1):
                if k:
                    at+=gap+(more>0)
                    more=max(0,more-1)
                slot=free.pop(at)
                units[slot],amounts[slot]=unit,part
    numbers,rest=[0]*7,{}
    for i in range(6,-1,-1):
        if units[i]<0: continue
        amount=f32(amounts[i]+rest.get(units[i],0.0))
        numbers[i]=int(amount)
        rest[units[i]]=f32(amount-numbers[i])
    real=sum(n>0 for n in numbers)
    kept=[u if n else -1 for u,n in zip(units,numbers)]
    if not real:
        i=min((k for k in range(7) if slots[k][0]>=0),key=lambda k:(values[slots[k][0]],k))
        kept[i],numbers[i]=slots[i][0],1
        return kept,numbers,0.0
    spare=0.0
    for unit,part in rest.items(): spare=f32(spare+f32(part*values[unit]))
    while spare>0:
        share,added=int(spare)//real,0
        for i in range(7):
            if not numbers[i]: continue
            n=share//values[kept[i]]
            spare=f32(spare-n*values[kept[i]])
            numbers[i]+=n
            added+=n
        if not added: break
    if spare>0:
        for i in range(7):
            if numbers[i]:
                extra=int(spare)//values[kept[i]]
                numbers[i]+=extra
                spare=f32(spare-extra*values[kept[i]])
    return kept,numbers,spare


def exploration(vm, ref, rng, cases):
    with vm.profile("advanced_classes"):
        advanced.scouting(vm, ref, rng, cases)


def spell_practice(vm, ref, rng, cases):
    root=ref.root / "Mods/Advanced Classes Mod"
    # An older copy of the table that the game loads, with other costs for 20 spells and other
    # schools for Disguise and Dispel. EraIntegration compares these with the archive of the mod.
    raw=(root/"Help and Readme Files/sptraits/sptraits currently used by ACM.txt").read_bytes()
    sheets=[row.split(b"\t") for row in raw.splitlines() if row.count(b"\t")>=28]
    table=[row for row in sheets if row[2].isdigit()][:70]
    assert len(table)==70
    with vm.profile("advanced_classes 9"):
        for i,row in enumerate(table):
            effect=vm.send("SpellDefinition",records["SpellDefinition"](id=i))
            assert effect.level==int(row[2])
            if i not in (4,35):
                assert effect.schools==sum(1<<j for j,x in enumerate(reversed(row[3:7])) if x.strip()==b"x")
            assert [effect.power,*effect.effect,*effect.probability,*effect.value]==[
                int(x.strip() or b"0") for x in row[11:29]]
        advanced.lessons(vm, ref, rng, cases)


def specialists(vm, ref, rng, cases):
    path=ref.root / "Mods/Advanced Classes Mod/Data/s/advanced classes skills.erm"
    lines=path.read_text("utf-8-sig",errors="replace").splitlines()
    source="\n".join(s for s in lines[28959:29554] if s.startswith("!#"))
    single=lambda n: struct.unpack("<f",struct.pack("<f",n))[0]
    with vm.profile("advanced_classes"):
        # The script names a picture, or the game takes that of the skill or
        # spell from its tables at 0x799448 and 0x7997F8.
        pictures={int(hero): int(n) for hero,n in re.findall(r"!#UN(?:&y1=0)?:G2/(\d+)/1/(\d+);",source)}
        assert len(pictures)>50
        skills=(300,0,23,302,295,3,297,304,41,299,294,13,69,4,145,292,305,296,301,303,293,298,102,16,26,62,20,8)
        spells={57: 317, 69: 308, 17: 315, 67: 322}
        found=0
        for match in re.finditer(r"!#HE(\d+)(?:&y1=0)?:X(\d+)/(\d+);",source):
            hero,kind,goal=map(int,match.groups())
            result=vm.send("Champion",records["Champion"](hero=hero))
            assert (result.kind,result.target)==(kind,goal)
            if hero not in pictures: pictures[hero]=(skills if kind==0 else spells)[goal]
            found+=1
        assert found==41
        for hero,picture in pictures.items():
            assert vm.send("Champion",records["Champion"](hero=hero)).picture==picture,(hero,picture)
        for hero,skill,rank in re.findall(r"!#HE(\d+)(?:&y1=0)?:S(\d+)/(\d+);",source):
            r=vm.send("HeroPreset",records["HeroPreset"](hero=int(hero)))
            assert (int(skill),int(rank)) in list(zip(r.skill,r.level)),(hero,skill,rank)
        abilities={int(hero): 1 << int(bit) for hero,bit in re.findall(r"!#CO(\d+):B1/(\d+)/1;",source)}
        assert len(abilities)==3
        with vm.draws():
            for hero in range(156):
                inactive=vm.send("HeroPreset",records["HeroPreset"](hero=hero,absent=True))
                assert not inactive.commanderAbilities and not any(inactive.count)
        for hero in range(156):
            r=vm.send("HeroPreset",records["HeroPreset"](hero=hero))
            assert r.commanderAbilities==abilities.get(hero,0),hero
        for _ in range(cases):
            e=records["CreatureSpecialty"](creature=5,level=rng.randint(1,100),tier=rng.randint(0,6),
                health=rng.randint(1,2000),attack=rng.randrange(50),defense=rng.randrange(50))
            r=vm.send("CreatureSpecialty",e)
            assert r.replace and r.speed==1
            # Lines 9951 to 9995, with the single precision numbers of the script.
            assert r.health==int(single(single(e.health/100)*(9+e.level)))
            assert r.damage==e.level//[16,15,13,12,10,7,5][e.tier]
            # Line 9863: a twentieth for each level and creature level, and one more.
            share=single(single(e.level/(e.tier+1))*single(0.05))
            for stat in ("attack","defense"):
                assert getattr(r,stat)==int(single(share*getattr(e,stat)))+1+e.level//7+1
        advanced.casters(vm,ref,rng,cases)


def magic_weeks(vm, ref, rng, cases):
    advanced.weeks(vm, ref, rng, cases)


def school_effects(vm, ref, rng, cases):
    with vm.profile("advanced_classes 9"):
        advanced.struck(vm, ref, rng, cases//2)
        advanced.wards(vm, ref, rng, cases)


def blows(vm, ref, rng, cases):
    with vm.profile("advanced_classes"):
        advanced.blows(vm, ref, rng, cases)
        advanced.shells(vm, ref, rng, cases)
        advanced.orders(vm, ref, rng, cases)


def career_visits(vm, ref, rng, cases):
    diplomacy=schema.siteStage.names.split().index("diplomacy")
    with vm.profile("advanced_classes 256"):
        map_scan(vm,"advanced_classes",diplomacy)
    with vm.profile("advanced_classes"):
        map_scan(vm,"advanced_classes",diplomacy,54)
        for mood in (0,1,10,31):
            e=records["MapSite"](stage=diplomacy,object=54)
            e.monster.mood=mood
            with vm.draws():
                r=vm.send_one("advanced_classes","MapSite",e)
            assert bool(r.action)==bool(mood) and r.mood==(10 if mood else 0)
        for rank in range(1,6):
            result=vm.send("SkillRules",records["SkillRules"](rank=rank))
            assert result.aim==result.unity==max(0,rank-2)
            assert result.minLand==(1900 if rank==5 else 1700 if rank==4 else 0)
            assert result.teach==(5 if rank==5 else min(rank+1,4))
            assert result.learn==min(rank+1,5)
            assert not any(result.factor) and not any(result.speed)
        for _ in range(cases):
            obj=rng.choice([5,12,16,53,54,79,101])
            path=rng.randrange(1,7)
            tier=rng.choice([4,5])
            luck=rng.randrange(101)
            month=rng.randrange(1,30)
            n=rng.randrange(month+1)
            chest=rng.randrange(1,4)
            cost=rng.choice((0, 100, 149, 150, 151, 225, 300))
            e = records["AdventureQuote"](month=month, classes=1)
            e.visit.object = obj
            e.leader.career.path, e.leader.career.level = path, tier
            goods = e.goods
            goods.kind = {101:1, 79:2, 12:3, 16:4}.get(obj, 0)
            goods.saved, goods.movement = 900, 900 - cost
            goods.limit, goods.unit = (15, 500) if obj == 101 else (100000, 1)
            eligible = path in (4,5) and (obj != 54 or (tier == 5 and path == 4))
            bonus = eligible and luck >= 50
            draws, expected = ([luck], [(0,100)]) if eligible else ([], [])
            if bonus and goods.kind:
                draws.append(n)
                expected.append((0,month))
                if obj == 16:
                    draws.insert(1, month - n)
                    expected.append((0,month))
                elif obj == 101:
                    draws.append(chest-1)
                    expected.append((0,2))
            with vm.draws(*draws) as ranges:
                r = vm.send_one("advanced_classes", "AdventureQuote", e)
            assert ranges == expected
            discounted = 0 if cost < 150 else cost//2
            assert cost - r.refund == (discounted if eligible and luck < 50 else cost)
            assert r.increase == ({12:n,79:n,101:chest,16:(n+1)*1000}.get(obj,0) if bonus else 0)
        # 16167: both backpack arrows open artifact sets on right click.
        for arrow in (0, 1):
            e = screen_event(screen=2, device=2, role="backpackArrow", slot=arrow, down=1, hero=0)
            r = issue(vm, "advanced_classes", e)
            assert (requested(r), r.selection) == ("career", 9)
            e.device = 1
            assert not issue(vm, "advanced_classes", e).action
        # 35045: the right click on the kingdom overview.
        changes = [rng.randrange(-3000, 3000) for _ in range(7)]
        e = screen_event(device=2, role="kingdom", down=1, stockChanges=tuple(changes))
        r = issue(vm, "advanced_classes", e)
        text = ref.say("AC_Misc.No_Kingdom_Overview", **{f"Y{40+i}":n for i,n in enumerate(changes)})
        assert requested(r) == "notice" and r.popup and r.notice == advanced.drawn(text.decode("cp1252"))


DIFFICULTY="Mods/Difficulty Mod/Data/s/new game difficulty.erm"


def difficulty_options(**levels):
    """One difficulty_neutrals value whose presets have levels of their own."""
    value=levels.get("size",0)|levels.get("flags",0)|levels.get("boost",0)<<7
    for name,shift in (("stats",11),("ranks",15),("banks",18)):
        value|=(levels.get(name,0)+1)<<shift
    return value


def difficulty_turns(vm, ref, rng, cases):
    script=(ref.root/DIFFICULTY).read_bytes().decode("latin1")
    def column(pattern):
        return [0]+[int(x) for x in re.findall(pattern,script)]
    # Give_AI_Experience, Give_AI_Spell_Points and Give_AI_Creatures.
    xp=[0]+[int(x) for x in re.findall(r"VRy2&y1=[1-5]:S(\d+);",script[script.index("!?FU(Give_AI_Experience)"):])[:5]]
    assert xp==[0,500,1000,2500,5000,10000]
    troops=[[0]*7]+[[int(x) for x in re.findall(rf"VRy1[1-7]&y1={n}:S(\d+);",script)[:7]] for n in range(1,6)]
    assert troops[1]==[2,2,1,1,0,0,0] and troops[5]==[7,6,5,4,3,1,1]
    with vm.profile("difficulty_ai","difficulty_guards","difficulty_neutrals 3"):
        def scheduled(event):
            order=vm.send_one("difficulty_ai","Turn",event)
            assert order.walk==schema.turnWalk.names.split().index("actors")
            assert order.actors.scope==schema.turnScope.names.split().index("computers")
            return order.actors

        def passes(plan):
            return [(row.token,bool(row.towns)) for row in plan.passes[:plan.count]]

        def army(options,token):
            actor=records["TurnActor"](options=options,player=5,token=token)
            for i,troop in enumerate(actor.army):
                troop.count,troop.level=10,i
            return actor

        def visit(actor):
            return vm.send_one("difficulty_ai","TurnActor",actor)

        # Window 45 displays the actual daily grant at each level.
        assert troops[2][3:5]==[2,1]
        pane=Pane(vm,"computer").do("open")
        for n in range(1,6):
            pane.do("press",n)
            e=records["Turn"](phase=1,day=2,player=0)
            e.options.day,e.options.ai=2,n
            plan=scheduled(e)
            assert passes(plan)==[(1,False),(6,False)]
            actor=army(e.options,plan.passes[0].token)
            grant=visit(actor)
            actor.cursor=grant.cursor
            assert actor.cursor==1
            mana=visit(actor)
            assert [int(pane[i,"text"]) for i in (25,26,28,29,30)]==[
                grant.experience,[0,200,300,400,500,700][n],mana.mana,
                [0,2000,3000,4000,5000,7000][n],[0,1,2,3,5,6][n]]
            assert [int(pane[i,"text"]) for i in range(31,38)]==list(grant.troops)==troops[n]

        # A map's level limit and the storage limit suppress only experience.
        actor.cursor=0
        for limit,level,experience,eligible in ((0,73,0,True),(80,74,0,False),(4,4,0,False),
                                                 (4,3,2147483647-xp[5],True),(4,3,2147483648-xp[5],False)):
            actor.levelLimit,actor.hero.level,actor.hero.experience=limit,level,experience
            grant=visit(actor)
            assert grant.experience==(xp[5] if eligible else 0) and list(grant.troops)==troops[5]
        actor.cursor=grant.cursor
        for points,delta in ((998,1),(999,0),(1100,-101)):
            actor.hero.mana=points
            assert visit(actor).mana==delta
        actor.cursor,actor.token=0,6
        actor.hero.raw[:]=[100,101,120,121]
        assert list(visit(actor).primary)==[0,1,20,0]
        actor.token=4
        assert not visit(actor).action
        actor.hero.spells[8]=True
        replacement=visit(actor)
        assert replacement.forget==8 and replacement.count==1 and replacement.spells[0]==6
        # Lines 3909-3910 refunded three for even losses and skipped unit one.
        e=records["ArmyRecovery"](phase=1,attacker=1)
        e.options.ai=8
        for i, left in enumerate((6,6,7,7,0,9,10)):
            e.original[i].unit=e.survivors[i].unit=i%2
            e.original[i].count,e.survivors[i].count=10,left
        e.survivors[5].unit=2
        assert list(vm.send_one("difficulty_ai","ArmyRecovery",e).restore)==[2,2,2,2,0,0,0]
        # The opening visits low tiers under 100, then built dwellings.
        for doubled in (0,1):
            e=records["Turn"](phase=1,day=1,player=0)
            e.options.day,e.options.ai,e.options.doubled=1,16,doubled
            e.options.guards=e.options.neutrals=e.options.reward=-1
            plan=scheduled(e)
            assert passes(plan)==[(2,False),(3,True)]
            actor=army(e.options,2)
            actor.army[0].count,actor.army[1].count=99,100
            assert list(visit(actor).troops)==[60+75*doubled]+[0]*6
            city=records["TurnActor"](subject=1,options=e.options,player=5,token=3)
            city.town.dwelling[:3]=[True]*3
            assert list(visit(city).troops)==[n+50*doubled for n in (80,50,35)]+[0]*4
            city.town.dwelling[0],city.town.population[1]=False,32766
            assert list(visit(city).troops[:3])==[0,1,35+50*doubled]
        for n in range(6):
            for day in (1,8,9,10,30,31,32,35,36):
                for human in (0,1):
                    e=records["Turn"](phase=1,player=0,day=day)
                    e.players[0].human=human
                    e.options.day,e.options.ai=day,n+32+64+256+(9<<11)+(31<<20)
                    e.options.guards=e.options.neutrals=e.options.reward=-1
                    plan=scheduled(e)
                    paid=day>=9
                    k=min(5,n+1) if paid and day==31 else n
                    assert plan.publish==(paid and day==31) and plan.claim
                    assert plan.ai==((e.options.ai&~7)|k if plan.publish else 0)
                    assert plan.doors==(1 if human else 2)
                    assert passes(plan)==([(1,False)] if paid and k else [])+[(4,False)]+([(6,False)] if day>1 else [])
                    e.receipts.assisted=day
                    again=scheduled(e)
                    assert again.doors==plan.doors and not (again.claim or again.publish or again.count)
                    t=records["Turn"](phase=1,player=5,day=day,options=e.options,afterActors=True)
                    if plan.publish: t.options.ai=plan.ai
                    if paid and k:
                        actor=army(t.options,1)
                        supplies=visit(actor)
                        assert supplies.experience==xp[k] and supplies.cursor==1
                        assert list(supplies.troops)==(troops[k] if k==5 or day%2==0 else [0]*7)
                        actor.cursor=supplies.cursor
                        magic=visit(actor)
                        assert magic.mana==5*k and magic.book and list(magic.spells)==[54,37,42,53]
                    t.wallet.player,t.players[5].alive=5,True
                    def grant():
                        return vm.send_one("difficulty_ai","Turn",t)
                    order=grant()
                    earns=bool(paid and k)
                    assert order.walk==(schema.turnWalk.names.split().index("heroesThenSummary") if earns else 0)
                    assert order.memory[0].write!=earns and not any(order.payment.change)
                    t.memory[0]=day
                    assert not grant().walk and not grant().memory[0].write
                    t.memory[0],t.receipts.paid=0,day
                    assert not grant().walk and not grant().memory[0].write
                    t.receipts.paid=0
                    t.subject=schema.turnSubject.names.split().index("hero")
                    assert grant().hero.movement==([0,200,300,400,500,700][k] if paid else 0)
                    t.hero.movement=2147483647
                    assert not grant().hero.movement
                    t.subject=schema.turnSubject.names.split().index("afterHeroes")
                    gain=grant()
                    common=[0,1,2,3,5,6][k] if paid else 0
                    gold=[0,2000,3000,4000,5000,7000][k] if paid else 0
                    assert list(gain.payment.change)==[common]*6+[gold,0]
                    assert gain.memory[0].write==earns and gain.memory[0].value==(day if earns else 0)
                    t.wallet.resources[0]=2147483647
                    assert list(grant().payment.change)==[0]+[common]*5+[gold,0]
                    t.subject,t.players[5].human,t.players[5].localHuman=0,True,True
                    assert not grant().dailyNotice
                    t.interactive=True
                    notice=grant()
                    assert bool(notice.prompt.text)==(day==31) and bool(notice.chat)==(day==9)
                    assert notice.dailyNotice==(day in (9,31)) and not notice.walk
                    t.receipts.notice=day
                    assert not grant().dailyNotice
                for flip in range(2):
                    points=([0,0,1,1,2,2][n]+(flip if n%2 else 0)) if day>=9 and n else 0
                    rolls=[rng.randrange(4) for _ in range(points)]
                    with vm.draws(*([flip]+rolls if day>=9 and n else [])) as ranges:
                        lesson=records["HeroLevel"](phase=1)
                        lesson.rival.active,lesson.rival.options=True,e.options
                        lesson.room[:]=[3]*4
                        gain=vm.send_one("difficulty_ai","HeroLevel",lesson).gains
                    assert ranges==([(0,1)]+[(0,3)]*points if day>=9 and n else [])
                    assert list(gain)==[rolls.count(i) for i in range(4)]
        lesson.rival.options.day,lesson.rival.options.ai=33,5
        for room,expected in ((3,3),(2,0),(0,0)):
            lesson.room[0]=room
            with vm.draws(1,0,0,0):
                result=vm.send_one("difficulty_ai","HeroLevel",lesson)
            assert result.gains[0]==expected and bool(result.action)==bool(expected)
        lesson.rival.active=False
        assert not vm.send_one("difficulty_ai","HeroLevel",lesson).action
        for i in range(cases):
            n=rng.randrange(1,21)
            xp_=rng.choice([1,99,100,2147483647,rng.randrange(1<<31)])
            e=records["BattleResult"](stage=1,computer=i&1,experience=xp_,ceiling=2147483647)
            e.options.guards=n<<21|(i>>1&1)<<26
            actual=vm.send_one("difficulty_guards","BattleResult",e)
            expected=xp_ if i%4==1 else min(2147483647,xp_*n//10)
            assert actual.setExperience and actual.experience==expected
            e.ceiling=i%300
            assert vm.send_one("difficulty_guards","BattleResult",e).experience==min(e.ceiling,expected)
            e.simulated=1
            assert not any(bytes(vm.send_one("difficulty_guards","BattleResult",e)))
            e=records["ArmyRecovery"](phase=1,attacker=1)
            e.options.ai=8
            old=rng.randrange(1,90000)
            left=rng.randrange(old+1)
            e.original[0].unit=e.survivors[0].unit=i%3
            e.original[0].count,e.survivors[0].count=old,left
            gain=vm.send_one("difficulty_ai","ArmyRecovery",e).restore[0]
            assert gain==((old-left+1)//2 if left and old>left else 0)


def single(x):
    return struct.unpack("<f",struct.pack("<f",x))[0]


def guard_growth(vm, ref, rng, cases):
    script=(ref.root/DIFFICULTY).read_bytes().decode("latin1")
    limits=[int(x) for x in re.findall(r"SN:W\^Growth_Limit_Lvl_\d\^/(\d+);",script)[:7]]
    assert limits==[40000,30000,25000,20000,16000,12000,10000]
    def size(tier,weeks,stage):
        n=4000.0
        for _ in range(weeks): n=single(n*single(1.1))
        return int(max(4000,min(n,1000000,limits[tier]*stage//2)))
    with vm.profile("difficulty_guards","difficulty_neutrals 3"):
        for stage in range(1,5):
            for tier in range(7):
                for weeks in (-1,0,1,2,3,7,18,32,115):
                    e=records["Legion"](tier=tier,count=4000,capDay=8,slots=rng.randint(1,7))
                    e.options.guards,e.options.day=4|((stage-1)<<13),max(1,8+weeks*7)
                    e.options.neutrals=e.options.ai=e.options.reward=-1
                    r=vm.send("Legion",e)
                    full=size(tier,weeks,stage) if weeks>0 else 4000
                    assert r.each==(full-4000)//e.slots and r.grown==(r.each>0)
                    e.count=3899
                    r=vm.send("Legion",e)
                    assert not r.each and not r.grown
                    # Dif_Mod_Calc_Stack_Size for the battles and hints of Mixed Neutrals.
                    e.count,e.slots=4000,-1
                    assert vm.send("Legion",e).total==full
                    # The name of the full stack goes by the next lower round number.
                    e.count,e.slots=4000,0
                    name=vm.send("Legion",e).name.decode("latin1")
                    if weeks<0 or full==4000: assert not name
                    else:
                        bound=max(b for b in (4000,6000,10000,16000,20000,40000) if full>b)
                        assert str(bound) in name
        for _ in range(cases):
            e=records["StackGrowth"](count=rng.choice([4000,rng.randrange(1,4001)]),tier=rng.randrange(7),unit=2,
                                     upgrade=rng.choice((-1,3)),monsters=rng.randrange(100),
                                     upgrades=rng.randrange(4),capDay=rng.choice((0,0,7)))
            e.options.guards=rng.randrange(512)
            e.options.day=rng.choice([1,8,15,22])
            weekly=e.options.guards&64 and e.options.day>1
            roll=rng.choice((1,rng.randrange(6)))
            # Diff_Funtion_86 draws for each stack before it looks at anything else.
            with vm.draws(*([roll] if weekly else [])) as ranges:
                r=vm.send("StackGrowth",e)
            assert ranges==([(0,5)] if weekly else [])
            assert r.unit==(3 if weekly and roll==1 and e.upgrades<e.monsters//20+1 and e.upgrade==3 else 2)
            n=e.count
            assert r.capDay==(e.options.day if e.options.guards&4 and n==4000 and not e.capDay else e.capDay)
            if e.options.day>1:
                if e.options.guards&1: n=min(4000,n+n*5//100)
                if e.options.guards&2: n=min(4000,n+n*[10,5,4,3,2,1,1][e.tier]//100)
            if e.options.guards&8: n=min(4000,n*2)
            assert r.count==n
            # The options window and later Mondays use one calculation.
            if e.options.day>1:
                t=records["Turn"](phase=1,first=1,day=e.options.day,weekday=1,options=e.options,
                                  subject=schema.turnSubject.names.split().index("object"))
                t.site.kind,t.site.subtype,t.site.total,t.site.replacements=54,e.unit,e.monsters,e.upgrades
                t.monster.tier,t.monster.count,t.monster.mood=e.tier,e.count,4
                t.monster.capDay,t.monster.upgrade=e.capDay,e.upgrade
                with vm.draws(*([roll] if weekly else [])) as monday_draws:
                    edit=vm.send_one("difficulty_guards","Turn",t).monster
                assert monday_draws==ranges
                assert (edit.count or e.count, edit.upgrade, edit.recordCap)==(n,r.unit!=e.unit,r.capDay!=e.capDay)
                t.monster.noGrowth=True
                blocked=vm.send_one("difficulty_guards","Turn",t).monster
                assert not (blocked.upgrade or blocked.count or blocked.recordCap)
            b=records["BankGrowth"]()
            b.options.guards,b.options.neutrals=512,-1
            for i in range(7): b.tiers[i]=rng.randrange(-1,8)
            answer=vm.send("BankGrowth",b)
            expected=[40,35,30,25,20,15,10,8]
            tiers=[t for t in b.tiers if t>=0]
            assert sum(answer.extra)==sum(expected[t] for t in tiers)//max(1,len(tiers))
            assert all(t>=0 or n==0 for t,n in zip(b.tiers,answer.extra))
            b.options.guards=0
            assert not any(vm.send("BankGrowth",b).extra)
        for day in (1,8,15):
            for flags in (0,1,2,4,8,16,64,256,512,8|256|512|1024):
                e=records["ChallengeWeek"]()
                e.options.day,e.options.guards,e.options.neutrals=day,flags,-1
                r=vm.send("ChallengeWeek",e,guards=-1)
                assert r.promote==(day==1 and bool(flags&256)) and r.banks==(day==1 and bool(flags&512))
                growth=bool(flags&(1|2|4|8|64))
                assert r.armies==(day==1 and growth)
                assert r.doubled==(day==1 and bool(flags&8))
                once=(256|8) if day==1 else 0
                assert r.guards==(flags&~once if flags&once else -1)
                for first,weekday in ((True,1),(False,1),(True,2)):
                    t=records["Turn"](phase=1,day=day,weekday=weekday,first=first,options=e.options)
                    order=vm.send_one("difficulty_guards","Turn",t)
                    scan=day>1 and growth and first and weekday==1
                    assert bool(order.walk)==scan and order.objects.count==int(scan)
                    assert order.objects.consumeDoubled==(scan and bool(flags&8))
                    assert order.objects.upgrades==(scan and bool(flags&64))
                    if scan:
                        row=order.objects.rows[0]
                        assert (row.kind,row.subtype,row.exposedOnly)==(54,-1,True)
    with vm.profile("difficulty_guards","mixed_neutrals"):
        e=records["Legion"](tier=1,count=4000,capDay=0,slots=-1)
        e.options.day,e.options.guards=29,4
        assert vm.send("Legion",e).total==0
        e.capDay=1
        assert vm.send("Legion",e).total==size(1,4,1)
        e.slots=1
        e.options.day,e.options.guards=29,4
        r=vm.send("Legion",e)
        assert not r.each and not r.grown


def difficulty_encounters(vm, ref, rng, cases):
    """The Difficulty Mod's own 21 wog - neutral units.erm."""
    script=ref.script("difficulty_neutrals")
    neutral_module="difficulty_neutrals"
    mood_pass=schema.siteStage.names.split().index("mood")
    def mood_after_setup(mood):
        e=records["MapSite"](stage=mood_pass,object=54)
        e.monster.mood=mood
        r=vm.send_one(neutral_module,"MapSite",e)
        assert r.action in (0,schema.siteAction.names.split().index("mood"))
        return r.mood if r.action else mood

    def options(e,day=1,ai=0,guards=0,neutrals=-1):
        o=e.options
        o.day,o.ai,o.guards,o.neutrals,o.reward=day,ai,guards,neutrals,-1
    # New game difficulty 5095-5136 also sees the spell of a borrowed hero's Commander.
    with vm.profile("difficulty_guards 2048"):
        e=records["GuardForce"](day=1,object=54,side=1,unit=185,leader=1,neutral=1,health=40,stage=1)
        options(e,guards=-1)
        buffs={*range(27,35),36,41,43,44,46,48,49,51,53,55,56,58}
        for spell in range(70):
            r=vm.send("GuardForce",e,spell=spell,casts=1,health=40)
            assert (r.spell,r.casts)==(spell,int(spell not in buffs))
        for side,owned,leader,expected in [(0,0,1,1),(1,1,1,0),(1,1,0,1),(1,0,0,0)]:
            e.side,e.owned,e.leader=side,owned,leader
            assert vm.send("GuardForce",e,spell=27,casts=1,health=40).casts==expected
        for unit in (91,123,125,127,129,13,53,62,132,136,191):
            e.unit=unit
            for stage in (1,3):
                e.stage=stage
                assert vm.send("GuardForce",e,spell=-1,casts=1,health=40).casts==(unit not in (91,123,125,127,129))
        e.unit,e.stage=191,1
        assert vm.send("GuardForce",e,spell=58,casts=1,health=40).casts==0
        options(e,guards=0)
        assert vm.send("GuardForce",e,spell=27,casts=1,health=40).casts==1
        assert vm.send("GuardForce",e,spell=27,casts=0,health=40).casts==0
    # Both versions of script 21 create bank officers. The setting is inert without the guards module.
    for module in ("wog_neutral_units 0","difficulty_neutrals 0"):
        for mods in ((module,),("difficulty_guards",module),(module,"difficulty_guards")):
            with vm.profile(*mods):
                e=records["GuardForce"](day=1,object=16,side=1,unit=184,human=1,neutral=1,attacker=1,health=40)
                options(e,guards=2048)
                r=vm.send("GuardForce",e,spell=-1,health=40)
                assert r.commander and (r.spell,r.casts)==(27,1)
                e.stage=1
                r=vm.send("GuardForce",e,spell=r.spell,casts=r.casts,health=40)
                assert (r.spell,r.casts)==(27,int(len(mods)==1))
                e.stage,e.unit=0,183
                r=vm.send("GuardForce",e,spell=-1,health=40)
                assert r.commander and (r.spell,r.casts)==(37,1)
                e.stage=1
                assert vm.send("GuardForce",e,spell=37,casts=1,health=40).casts==1
                e.stage=0
                # Script 21 calls an owned abandoned mine a bank. The casts check still sees its owner.
                e.unit,e.object,e.subtype,e.owned=184,53,7,1
                r=vm.send("GuardForce",e,spell=-1,health=40)
                assert r.commander and (r.spell,r.casts)==(27,1)
                e.stage=1
                assert vm.send("GuardForce",e,spell=27,casts=1,health=40).casts==1
    intervals,rates=[0,42,28,21,14,7,3,1],[0,7,5,4,3,1,1]
    for wog in (0,15):
        mods=["difficulty_neutrals 0","difficulty_ai 0","difficulty_guards 0"]+(["wog_neutral_units 15"] if wog else [])
        with vm.profile(*mods):
            for _ in range(cases):
                level=dict(size=rng.randrange(7),stats=rng.randrange(8),ranks=rng.randrange(7),
                           banks=rng.randrange(6),boost=rng.randrange(11),flags=rng.choice((0,32,64,96)))
                day=rng.choice((1,8,57,85,169,rng.randint(1,300)))
                unit=rng.choice((rng.randrange(145),146,150,175,186,rng.randrange(197)))
                e=records["GuardForce"](day=day,difficulty=rng.randrange(5),heroLevel=rng.randrange(1,12),
                    object=rng.choice((54,54,16,98,33,8)),side=rng.randrange(2),human=1,neutral=1,attacker=1,
                    unit=unit,tier=rng.randrange(7),health=rng.randint(1,900),owned=rng.randrange(2),
                    stage=rng.randrange(4))
                ai=rng.choice((0,1024))
                options(e,day,ai,0,difficulty_options(**level))
                if e.side==0: e.neutral=e.attacker=0; e.owned=1
                e.ai=e.owned
                r=vm.send("GuardForce",e,health=e.health,extra=-1,spell=-1)
                kind={54:1,98:1,33:1,16:2,8:0}[e.object] if e.neutral else 0
                officer=174<=unit<=191
                rank=0
                setup=e.stage in (0,3)
                if setup and kind and not officer and (wog or level["ranks"]):
                    step=[14,7,5,4,3][e.difficulty] if not level["ranks"] else rates[level["ranks"]]
                    rank=10 if level["ranks"]==6 else min(10,(day-1)//step//(e.tier//2+1),
                                                          max(1,e.heroLevel+e.difficulty))
                assert (r.rank,r.exact)==(rank,rank>0)
                if setup:
                    assert r.commander or not r.attack and not any(r.percent)
                    continue
                placed=e.stage==1
                guard=placed and kind>0 and not e.owned
                step=intervals[level["stats"]]
                grown=1+day//step if step and (guard or not placed and e.ai and level["flags"]&64) else 0
                extra=level["boost"] if guard or placed and e.ai and ai else 0
                assert r.attack==r.defense==grown+extra
                assert list(r.percent)==[5*grown,5*extra]
                fast=bool(grown and level["flags"]&32 and not 145<=unit<=149)
                assert r.speed==fast*((day>=85 and 14<=step<=21)+(day>=57 and step<=7)+(day>=169 and step<=3))
                assert not (r.bless or r.precision or r.mind or r.fire or r.fifteenths)
            for _ in range(cases):
                mood=rng.randrange(11)
                assert mood_after_setup(mood)==mood
    sizes=[[int(x) for x in re.findall(rf"y60={n}:S(\d+)",script)] for n in range(1,7)]
    with vm.profile("difficulty_neutrals 8"):
        for mood in range(11):
            draw=rng.randrange(3)
            with vm.draws(*([draw] if mood else [])) as ranges:
                result=mood_after_setup(mood)
            assert ranges==([(0,2)] if mood else []) and result==(min(10,mood+1+draw) if mood else 0)
        with vm.draws():
            assert mood_after_setup(31)==31
    table=[[20,18,15,12,8,6,5,3],[30,25,20,15,10,8,6,4],[40,35,30,25,20,15,10,8],
           [70,55,50,45,40,30,20,12],[120,80,70,60,50,40,30,20],[180,120,105,90,75,60,45,30]]
    with vm.profile("difficulty_neutrals 0","wog_neutral_units 15"):
        query=records["MapScan"](stage=schema.siteStage.names.split().index("strength"))
        for size in (0,2):
            options(query,neutrals=size)
            with vm.draws():
                assert not vm.send_one("wog_neutral_units","MapScan",query).count
                plan=vm.send_one(neutral_module,"MapScan",query)
                assert plan.count==bool(size)
                e=records["SiteMonster"](count=12,tier=0,comparison=-1,mood=31)
                options(e,neutrals=size)
                assert stack_size(vm,neutral_module,0,e)==12
                e.mood=4
                assert stack_size(vm,neutral_module,0,e)==(42 if size else 12)
    with vm.profile("difficulty_neutrals 17","wog_neutral_units 15"):
        # A low roll must leave a creature, including on an old empty map object.
        for count,draw,want in ((1,-4,1),(2,-4,1),(1,-3,1),(0,-4,1),(0,0,3)):
            e=records["SiteMonster"](tier=6,fight=10000,comparison=-1,count=count,mood=8)
            options(e)
            with vm.draws(draw) as ranges:
                result=stack_size(vm,neutral_module,154,e)
            assert ranges==[(-4,6)] and result==want
    for size in range(7):
        for vary in (0,16):
            with vm.profile(f"difficulty_neutrals {size|vary}","wog_neutral_units 15"):
                for _ in range(max(20,cases//10)):
                    e=records["SiteMonster"](tier=rng.randrange(7),fight=199+rng.randrange(2),comparison=200,
                        locked=rng.random()<.1,count=rng.randint(1,4095),mood=rng.randrange(11))
                    options(e)
                    still=not size or e.locked or not e.mood or e.count>=3800
                    draw=rng.randint(-4,6)
                    with vm.draws(*([draw] if vary and not still else [])) as ranges:
                        result=stack_size(vm,neutral_module,1,e)
                    assert ranges==([(-4,6)] if vary and not still else [])
                    index=7 if e.tier==6 and e.fight>=200 else e.tier
                    assert result==(e.count if still else max(1,e.count+table[size-1][index]+(draw if vary else 0)))


def guard_battles(vm, ref, rng, cases):
    script=(ref.root/DIFFICULTY).read_bytes().decode("latin1")
    def options(e,day=1,ai=0,guards=0,reward=-1):
        o=e.options
        o.day,o.ai,o.guards,o.neutrals,o.reward=day,ai,guards,-1,reward
    with vm.profile("difficulty_ai","difficulty_guards","difficulty_neutrals 2"):
        # Lines 3288-3322: the last of up to five draws counts.
        for level in (9,10,15,16,25,26,35,36,45,46,74):
            for _ in range(20):
                steps=[(0,99)]+[(0,hi) for bound,hi in ((15,85),(25,82),(35,78),(45,75)) if level>bound]
                rolls=[rng.randint(*x) for x in steps]
                if rng.random()<.6: rolls[-1]=rng.randrange(11)
                kind=rng.randrange(9)
                come=rolls[-1]<11
                p=records["Visitor"](level=level,officer=rng.choice((-1,185)))
                options(p,29,0,128)
                with vm.draws(*([] if level<10 else rolls+([kind] if come else []))) as ranges:
                    r=vm.send("Visitor",p)
                assert ranges==([] if level<10 else steps+([(0,8)] if come else []))
                if level<10 or not come: assert r.commander==-1
                else:
                    assert r.commander==(183+kind if p.officer<0 else 185)
                    assert b"strong Commander leads" in r.text
        for level in (10,25,30,35,60):
            p=records["VisitorStats"](level=level,attack=18,defense=14,health=rng.choice((90000,2**31-1)))
            options(p,29,0,128)
            shield=rng.randrange(3)
            rolls=[1,7,40,2]+[3]*(level>=25)+[0]*(level>=35)+[shield]
            with vm.draws(*rolls) as ranges:
                r=vm.send("VisitorStats",p)
            assert ranges==[(0,1),(0,30),(0,55),(0,3)]+[(0,3)]*(level>=25)+[(0,3)]*(level>=35)+[(0,2)]
            hp=(p.health//9+200*level+500+50)//2
            hp=5000000 if hp>5000000 else hp
            assert (r.stats.attack,r.stats.defense,r.stats.hp)==(41,33,hp)
            assert r.stats.speed==level//10+2+sum(hp>=x for x in (500000,1000000,5000000))
            assert (r.stats.low,r.stats.high)==(p.health//275+5*level+12,p.health//200+5*level+71)
            assert list(r.protections)==[32,33*(level>=25),30*(level>=35),28*(level>=25 and shield>=1),
                                         27*(level>=30 and shield<=1)]
        # Lines 2803-2895: a forward shuffle, then picks from the end.
        for _ in range(cases):
            count=rng.randrange(5)
            e=records["GuardTalent"](unit=rng.choice((1,1,1,122,146,161,180)),object=rng.choice((54,8)),
                shots=rng.choice((0,12)),casts=rng.randrange(6),owned=rng.getrandbits(30) if rng.random()<.5 else 0,
                room=rng.choice((14,2,1,0)))
            options(e,5,0,count<<18)
            names=[n for n in range(1,31) if not e.owned>>(n-1)&1 and not (n==17 and e.casts>3)
                   and not (n in (13,16) and not e.shots)]
            skip=not count or e.object==8 or e.unit!=1 or not e.room
            rolls=[] if skip else [rng.randint(i,len(names)) for i in range(1,len(names))]
            with vm.draws(*rolls) as ranges:
                picks=list(vm.send("GuardTalent",e).picks)
            assert ranges==([] if skip else [(i,len(names)) for i in range(1,len(names))])
            for i,k in enumerate(rolls): names[i],names[k-1]=names[k-1],names[i]
            want=[] if skip else names[::-1][:min(count,e.room)]
            assert picks==want+[0]*(4-len(want))
        table=[int(x) for x in re.findall(r"VRy3&y2=\d+:S(\d+);",script[script.index("[:loop300]"):])[:18]]
        assert len(table)==18 and table[0]==27 and table[-1]==58
        e=records["GuardBuffs"](stacks=3)
        options(e,5,0,1<<15)
        e.undead[1]=1
        with vm.draws(8) as ranges:
            r=vm.send("GuardBuffs",e)
        assert ranges==[(0,17)] and [r.buffs[i*4] for i in range(3)]==[41,46,41]
        for count in range(5):
            e=records["GuardBuffs"](stacks=rng.randrange(22))
            options(e,5,0,count<<15)
            for i in range(e.stacks): e.shooter[i],e.undead[i]=rng.random()<.5,rng.random()<.3
            rolls=[rng.randrange(18) for _ in range(count)]
            with vm.draws(*rolls) as ranges:
                r=vm.send("GuardBuffs",e)
            assert ranges==[(0,17)]*count and r.count==count
            for i,roll in enumerate(rolls):
                for stack in range(e.stacks):
                    n=table[roll]
                    if n in (43,44): n=43+e.shooter[stack]
                    if e.undead[stack]: n={41:46,42:28,48:51,49:27}.get(n,n)
                    assert r.buffs[stack*4+i]==n
        e=records["OfficerStats"](ai=True,commander=True)
        e.stats.hp,e.stats.low,e.stats.high,e.stats.attack,e.stats.defense=12,10,30,5,6
        for step in range(1,6):
            for day in (9,10):
                options(e,day,step|10<<11)
                half=1 if day==10 else 2
                r=vm.send("OfficerStats",e)
                assert (r.stats.hp,r.stats.high,r.clear)==(12*((150+50*step)//half)//100,30*((125+25*step)//half)//100,1)
                assert r.stats.attack==5+[8,9,10,14,18][step-1]//half and r.stats.defense==6+(5+5*step)//half
        for officer in (0,1):
            e=records["OfficerStats"](commander=officer)
            for i,name in enumerate(("attack","defense","hp","low","high","speed")):
                setattr(e.stats,name,10+i)
                setattr(e.mirror,name,200+i)
            options(e,9,512)
            steps=[(0,110)]*3+[(0,120),(0,60)] if officer else [(0,70)]*2+[(0,80)]*2+[(0,100)]
            rolls=[rng.randint(*x) for x in steps]
            with vm.draws(*rolls) as ranges:
                r=vm.send("OfficerStats",e)
            assert ranges==steps
            if officer:
                shares=[20+rolls[0],20+rolls[1],30+rolls[2],40+rolls[3],40+rolls[3]]
                want=[(200+i)*x//100 for i,x in enumerate(shares)]+[max(4,205*(30+rolls[4])//100+1)]
            else:
                shares=[30+rolls[0],30+rolls[1],40+rolls[2],50+rolls[3],50+rolls[4]]
                want=[10+i+(200+i)*x//100 for i,x in enumerate(shares)]+[16]
            assert [getattr(r.stats,n) for n in ("attack","defense","hp","low","high","speed")]==want
            e.visited=1
            if officer: assert vm.send("OfficerStats",e).stats.hp==12
        # Lines 3331-3396 and 3408-3498.
        for _ in range(cases):
            q=records["ChallengePrize"](level=rng.randrange(1,75),experience=rng.randrange(2000000000),
                    commander=True,book=True,name=b"Gem",lost=rng.random()<.1)
            options(q,10)
            kind,n=rng.randrange(5),rng.randrange(7)
            steps=[(0,4)]
            rolls=[kind]
            if not q.lost:
                if kind<2:
                    steps+=[(0,6),(1,4) if n<6 else (0,1500)]
                    rolls+=[n,rng.randint(*steps[-1])]
                elif kind==2: steps+=[(0,3)]; rolls+=[n%4]
            with vm.draws(*rolls) as ranges:
                r=vm.send("ChallengePrize",q)
            assert ranges==steps
            if q.lost: assert not r.count and r.primary==r.resource==-1 and not r.experience
            elif kind<2: assert (r.resource,r.count)==(n,q.level//5+1+rolls[2] if n<6 else (q.level//5+1)*750+1000+rolls[2])
            elif kind==2: assert r.primary==n%4 and r.resource==-1
            else:
                xp=min(q.experience,15000000)
                assert r.experience==(xp*120//100-xp)//100*15+3000
            chance=rng.choice((0,30,59,60,75,100,120))
            q.commander=False
            options(q,10,0,4096,chance)
            kinds=7+(chance>=60)+(chance>=75)
            kind,first,coin=rng.randrange(kinds),rng.choice((0,min(100,chance),min(100,chance+1))),rng.randrange(3)
            steps,rolls=[(0,100)],[first]
            won=first<=chance and not q.lost
            if won:
                steps+=[(0,6)]+[(0,7)]*(chance>=60)+[(0,8)]*(chance>=75)
                rolls+=[rng.randrange(7+i) for i in range(kinds-7)]+[kind,coin]
                steps+=[(0,2)]
                if kind<3:
                    steps+=[(0,6),(0,2) if n<6 else (0,1000)]
                    rolls+=[n,rng.randint(*steps[-1])]
                elif kind==3: steps+=[(0,3)]; rolls+=[n%4]
                elif kind==8 and coin!=1: steps+=[(0,2)]; rolls+=[n%3]
            with vm.draws(*rolls) as ranges:
                r=vm.send("ChallengePrize",q)
            assert ranges==steps
            base=q.level//8+1+3*(chance>=100)+2*(chance>=120)
            gain=won and not (kind>=7 and coin==1)
            assert (r.resource,r.count)==((n,base+rolls[-1] if n<6 else base*500+100+rolls[-1]) if won and kind<3 else (-1,0))
            assert r.primary==(n%4 if won and kind==3 else -1)
            assert r.spell==(gain and kind==7) and r.artifact==((4 if n%3==2 else 2) if gain and kind==8 else 0)
            assert bool(r.text)==bool(gain)
            if won and 4<=kind<7:
                xp=q.level*300*(2 if q.level>=30 else 1)*(2 if q.level>=40 else 1)*(4 if q.level>=50 else 1)
                if chance>=100: xp=xp*125//100
                if chance>=120: xp=xp*120//100
                assert r.experience==xp


def gem_controls(vm,ref,rng,cases):
    # BattleSpellsPanel.dll. Each module can supply the controls on its own.
    # A combined profile binds just one owner and retains the 1..9,0 order.
    margin=schema.screen.names.split().index("battleMargin")
    for profile in (("gem_fixes",),("gem_settings 0",),("gem_fixes","gem_settings 511")):
        owner="gem_settings" if len(profile)>1 or profile[0]!="gem_fixes" else "gem_fixes"
        with vm.profile(*profile), vm.draws() as ranges:
            controls=records["ScreenControls"](screen=margin,width=60,height=600)
            assert [name for name,_ in vm.order("ScreenControls")
                    if vm.send_one(name,"ScreenControls",controls).spellBar]==[owner]
            controls.height=599
            assert not vm.send_one(owner,"ScreenControls",controls).spellBar
            for slot in range(10):
                digit=(slot+1)%10
                e=screen_event(screen=margin,role="markedSpell",key="digit",digit=digit,slot=slot,
                               device=0,localSide=1,spell=15,down=1)
                assert requested(issue(vm,owner,e))=="cast"
                e.digit=(digit+1)%10
                assert not issue(vm,owner,e).action
                e.digit=digit
                e.tactics=1
                assert not issue(vm,owner,e).action
                e.tactics,e.cast=0,1
                assert not issue(vm,owner,e).action
                e.unlimited=1
                assert requested(issue(vm,owner,e))=="cast"
                e.key,e.digit,e.device=0,-1,2
                assert requested(issue(vm,owner,e))=="inspect"
                e.spell=-1
                assert not issue(vm,owner,e).action
                e.device=1
                assert not issue(vm,owner,e).action
                e.down=0
                assert requested(issue(vm,owner,e))=="assign"
                e.ctrl=1
                assert requested(issue(vm,owner,e))=="clear"
                hint=records["ScreenHint"](kind=schema.hintKind.names.split().index("markedSpell"),
                                          screen=margin,slot=slot,name=b"Spell")
                assert vm.send("ScreenHint",hint).message==b"{%d:} Spell"%digit
            assert not ranges
    with vm.profile("gem_darkness 2","gem_orders","gem_monoliths","gem_settings 511"):
        for i in range(7):
            e=records["TravelShroud"](width=36,upgrade=191)
            e.units[i]=155 if i%2 else 191
            assert vm.send("TravelShroud",e).radius==2
        for source in range(43,46):
            for target in range(43,46):
                for same in (0,1):
                    for distance in (0,1,2,3,200):
                        e=records["PortalLink"](source=source,target=target,sameFloor=same,count=2,
                                                sameColor=True,distanceSquared=distance)
                        paired=(source==45)==(target==45)
                        duration=1500 if paired and (not same or distance>2) else 0
                        assert vm.send("PortalLink",e).duration==duration
                        # The common one-way pair has one object of each type.
                        if source!=target:
                            e.count=1
                            assert vm.send("PortalLink",e).duration==duration
                        e.count=0
                        assert not vm.send("PortalLink",e).duration
                        e.count,e.sameColor=2,False
                        assert not vm.send("PortalLink",e).duration
        for key, action in (("W", "wait"), ("D", "defend"), ("space", "defend")):
            e = screen_event(screen=1, down=True, alt=True, localSide=True, key=key)
            assert requested(issue(vm, "gem_orders", e)) == action
            e.localSide = False
            assert not issue(vm, "gem_orders", e).action
        # gem_settings.erm: the button of the system options (line 45) and window 505 (77 to 151).
        script=(ref.root/"Mods/Game Enhancement Mod/data/s/gem_settings.erm").read_text("latin1")
        names=re.findall(r"\^(gem_\w+)\^",script[script.index("!!FU(NewStrArray)"):script.index("ExtendArrayLifetime")])
        assert len(names)==9
        for button, down, device in itertools.product((b"", b"gem.settings.dlg"), (0, 1), range(3)):
            e = screen_event(screen=8, down=down, device=device, button=button, key="tilde")
            left = schema.screenDevice.names.split()[device] == "left"
            assert requested(issue(vm, "gem_settings", e)) == ("enhancements" if button and left and not down else "none")
        pane=Pane(vm,"enhancements")
        pane.values[:9]=now=[rng.randrange(2) for _ in names]
        pane.values[9]=1
        pane.do("open")
        assert pane[0,"text"]==advanced.drawn(ref.say("gem.settings.dlg.title").decode("cp1252"))
        # No tenth option: its box and its name are hidden. Enter closes the window, too.
        assert pane[10,"state"]==pane[20,"state"]==0 and pane[30722,"hotkey"]==1
        for i,name in enumerate(names,1):
            say=lambda part: ref.say(f"gem.settings.{name}.{part}")
            title,hint,help_text=(say(part).decode("cp1252") for part in ("name","hint","rmc"))
            if name=="gem_spellResearch":
                title+=" (next map)"
                hint="Spell Research is enabled on this map."
                help_text+="\n\n"+hint
            assert (pane[i,"frame"],pane[i+10,"text"],pane[i,"hint"],pane[i+10,"hint"])==(now[i-1],advanced.drawn(title),advanced.drawn(hint),advanced.drawn(hint))
            for item in (i,i+10):
                shown(pane.do("right",item).box,"popup",advanced.drawn(help_text))
                assert pane.values[:9]==now
                now[i-1]^=1
                pane.do("press",item)
                assert pane.values[:9]==now and pane[i,"frame"]==now[i-1] and pane.sound==b"Button.wav"
                assert pane.do("release",item).close=="stay"
        assert pane.do("press",10).values[:9]==now and pane.do("release",30722).close=="accept"
        # Lines 18 to 43: the file holds the options for all maps, and all are on without one. What the
        # launcher changed since the file was written is newer.
        for _ in range(cases):
            stored,before=rng.randrange(-1,512),rng.randrange(-1,512)
            newer=511^before if before>=0 else 0
            defaults=511 if stored<0 else stored&~newer|511&newer
            for active in (-1,0,1):
                r=vm.send("EnhancementStore",records["EnhancementStore"](stored=stored,launcher=before,research=active))
                assert (r.options,r.launcher,r.defaults)==(defaults if active<0 else defaults&~2|2*active,511,defaults)
        for _ in range(cases):
            e=records["GroupOrder"](options=rng.randrange(512),command=rng.randrange(2),
                    begin=rng.randrange(2),opposing=rng.randrange(2),human=True,controlled=True,
                    phase=rng.randrange(2),waited=rng.randrange(2),siege=rng.randrange(2),versus=rng.randrange(2),unit=1)
            if not e.command and e.phase: expected=0
            elif e.opposing: expected=0 if e.options&4 else 1
            elif not e.command and e.waited: expected=0 if e.begin else 1
            elif not e.begin and e.siege and e.options&8: expected=1
            else: expected=2
            r=vm.send("GroupOrder",e)
            assert r.order==expected and (b"Confirmation required" in r.question)==bool(expected==2 and e.begin and e.versus)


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
            assert r.text==(b"Do you want to use the Mana Vortex to double 's normal spell points?" if use else
                b"The Mana Vortex has already been used this week." if not v.available else
                b" has enough spell points and cannot get more from the Mana Vortex.")
            assert r.action==(2 if use else 1) and r.mana==(2*v.maximum if use else 0)
            # gem_extra_hints.erm 145: the window of a black market. The prices are those of
            # five markets, gem_BlackMarket_CalcArtCost with the numbers of 0x68C4E2 and 0x678384.
            pane=Pane(vm,"market")
            goods=[rng.choice((-1,rng.randrange(7,160))) for _ in range(7)]
            costs=[rng.randrange(1,500)*100 for _ in range(7)]
            pane.values[:14]=goods+costs
            pane.do("open")
            for i,(item,cost) in enumerate(zip(goods,costs)):
                if item<0:
                    assert not pane[i*5+1,"state"]&6 and (i*5+3,"text") not in pane.items
                    continue
                assert pane[i*5+1,"frame"]==item
                for k,ratio in enumerate((125,250,1)):
                    rate=single(ratio*single(0.4))
                    assert pane[i*5+3+k,"text"]==b"%d"%int(single(single(cost/rate)+0.5)),(cost,ratio)
        # Lines 36 to 130 and 191 to 219: what a right click shows, and only of places known to the player.
        kinds=schema.previewKind.names.split()
        for obj,popup,seen,available,hero in itertools.product(range(120),*[(0,1)]*4):
            for quantity in (-1,0,5):
                a=records["AdventureLook"](phase=2 if popup else 1,object=obj,subtype=3,popup=popup,
                                           seen=seen,available=available,hero=0 if hero else -1,
                                           quantity=quantity,options=-1)
                for i in range(quantity): a.items[i].label=b"Example"
                r=vm.send("AdventureLook",a)
                want=("market" if obj==7 else "camp" if obj==78 and quantity>=0 else "school" if obj==104 and hero else
                      "guards" if obj in (16,24,25,84,85) and available else "text") if seen and popup else "text"
                assert kinds[r.show]==want,(obj,popup,seen,available,hero,quantity,kinds[r.show])
                assert r.text==(ref.say("gem.map.7",number=max(quantity,0)) if obj==7 and seen and not popup else b"")


def spell_research(vm,ref,rng,cases):
    module="gem_spell_research"
    # Town screen Shift-click and a book purchase in the guild are distinct.
    with vm.profile(module, "es_study_scrolls"), vm.draws() as draws:
        for device, down, shift, local in itertools.product((1,2), range(2), range(2), range(2)):
            e=screen_event(screen=4, role="guild", device=device, down=down, shift=shift, localSide=local)
            assert requested(issue(vm,"es_study_scrolls",e)) == (
                "study" if device==1 and not down and shift and local else "none")
            assert requested(issue(vm,module,e)) == "none"
        q=records["GuildQuote"](view=schema.guildView.names.split().index("scroll"), hero=-1)
        assert vm.send("GuildQuote",q).message == ref.say("es.880.noHero")
        q.hero=6
        missing=vm.send("GuildQuote",q)
        assert not missing.sale and missing.message == ref.say("es.880.noBook")
        q.hasBook, q.student.guild=True, 4
        assert vm.send("GuildQuote",q).message == ref.say("es.880.noScroll")
        for spell,slot in ((17,1),(15,21)):
            q.student.spells[spell]=records["StudyScroll"](slot=slot,level=2,mana=20)
        for spell in (15,17):
            offer=vm.send("GuildQuote",q)
            assert not offer.sale and offer.lesson.offer and offer.lesson.spell==spell
            assert offer.lesson.price==2000 and offer.lesson.insufficient==ref.say("es.880.cantAfford")
            q.student.spells[spell].asked=True
        done=vm.send("GuildQuote",q)
        assert not done.message and not done.lesson.offer and not draws
    def quote(e):
        return vm.send("GuildQuote",records["GuildQuote"](view=1,shelf=e)).terms
    def commit(e,choice,finish=False):
        event=records["GuildAction"](stage=2,shelf=e,choose=choice,finish=finish,offers=quote(e).offers)
        return vm.send_one(module,"GuildAction",event,spell=-1)

    with vm.profile(module):
        with vm.draws() as ranges:
            for device,covered,down,action in ((1,False,True,"research"), (1,True,True,"inspect"),
                                                (2,False,True,"inspect"), (1,False,False,"none")):
                click=screen_event(screen=9,role="guildSpell",slot=3,device=device,covered=covered,down=down)
                assert requested(issue(vm,module,click))==action
            book=records["GuildQuote"](view=2,hero=45,campaignId=14,gold=500,cost=500)
            assert vm.send("GuildQuote",book).sale==1
            book.campaignId=-1
            sale=vm.send("GuildQuote",book)
            assert sale.sale==3 and sale.bookPrice==500 and b"500" in sale.message
            book.gold=499
            assert vm.send("GuildQuote",book).sale==2
            book.hasBook=True
            assert not vm.send("GuildQuote",book).sale and not ranges
        for town,limit in enumerate((4,5,5,5,5,5,3,3,5)):
            rules=vm.send("GuildQuote",records["GuildQuote"](options=-1,faction=town)).labels
            assert rules.maximum==limit and rules.enabled
            assert not vm.send("GuildQuote",records["GuildQuote"](options=0,faction=town)).labels.enabled
            assert rules.levels[2].title==b"{On level 3:}\n"
        # gem_spell_research.erm 1040-1190: ids ascending, a forward shuffle with
        # the game's numbers, and the hidden Tower spell first.
        for town in (2,4,6):
            for level in range(1,6):
                pool=records["GuildAction"](faction=town,level=level)
                for i in range(6): pool.current[i]=i
                for i in range(13): pool.eligible[i]=True
                pool.eligible[9]=False
                expect=[i for i in range(6-level,13) if i!=9]
                steps=[(i,len(expect)-1) for i in range(len(expect)-1)]
                if town==6 and level>3: expect,steps=[],[]
                rolls=[rng.randint(*x) for x in steps]
                for i,k in enumerate(rolls): expect[i],expect[k]=expect[k],expect[i]
                if town==2: expect.remove(6-level); expect.insert(0,6-level)
                with vm.draws(*rolls) as ranges:
                    result=vm.send_one(module,"GuildAction",pool,spell=-1).deck
                assert ranges==steps and list(result.cards)[:result.count]==expect
                if town!=2: continue
                pool.library=pool.stage=1
                pool.prior=result
                with vm.draws() as ranges:
                    deck=vm.send_one(module,"GuildAction",pool,spell=-1).deck
                    assert list(deck.cards)[:deck.count]==expect[1:]
                    pool.current[6-level]=-1
                    deck=vm.send_one(module,"GuildAction",pool,spell=-1).deck
                    assert list(deck.cards)[:deck.count]==expect
                    pool.current[6-level]=69
                    deck=vm.send_one(module,"GuildAction",pool,spell=-1).deck
                    assert list(deck.cards)[:deck.count]==expect
                    pool.current[6-level]=expect[-1]
                    deck=vm.send_one(module,"GuildAction",pool,spell=-1).deck
                    assert list(deck.cards)[:deck.count]==expect[:-1]
                    pool.prior.count=0
                    assert vm.send_one(module,"GuildAction",pool,spell=-1).deck.count==0
        pool=records["GuildAction"](faction=2,level=1)
        pool.current[:]=range(6)
        pool.required[0]=pool.required[5]=True
        for spell in range(7): pool.eligible[spell]=True
        with vm.draws() as ranges:
            offer=vm.send_one(module,"GuildAction",pool,spell=-1)
            assert not ranges and list(offer.locked)==[1,0,0,0,0,1]
            assert offer.deck.count==1 and offer.deck.cards[0]==6
            pool.library=pool.stage=True
            pool.prior=offer.deck
            added=vm.send_one(module,"GuildAction",pool,spell=-1)
            assert added.deck.count==1 and added.deck.cards[0]==6
        for _ in range(cases):
            level=rng.randrange(1,6)
            queue=rng.sample(list(range(70)),rng.randrange(2,20))
            scroll=queue.pop(0)
            e=records["GuildShelf"](level=level,slot=(level-1)*6,spell=scroll,name=b"Test",active=-1,turn=1,owned=1)
            for i in range(7): e.wallet[i]=10000
            e.deck.count=len(queue)
            for i,n in enumerate(queue): e.deck.cards[i]=n
            cost=2*level
            offer=quote(e)
            count=1 if level==5 or len(queue)==1 else 2
            assert not commit(e,-1).commit and offer.offers==count and list(offer.price)==[0,cost,0,cost,cost,cost,1000]
            assert offer.hint==b"Test (click to commence research)" and offer.notice==b"Research is possible"
            assert offer.pay==b"Pay and commence research" and offer.head==(b"Select a spell" if count==2 else b"New spell")
            e.wallet[:]=[0,cost,0,cost,cost,cost,1000]
            r=quote(e)
            assert r.offers==count and r.notice==offer.notice and r.hint==offer.hint
            # Another player looks at the town while this one waits.
            e.turn=0
            assert quote(e).hint==b"Test"
            e.turn=1
            choice=rng.randrange(count)
            trial=commit(e,choice)
            assert trial.commit and trial.spell==queue[choice] and not trial.permanent
            rotated=queue[count:]+[scroll]+[n for n in queue[:count] if n!=trial.spell]
            assert list(trial.deck.cards)[:trial.deck.count]==rotated
            assert commit(e,choice,True).permanent
            poor=rng.choice([1,3,4,5,6])
            e.wallet[poor]=offer.price[poor]-1
            r=quote(e)
            assert not commit(e,choice).commit and not r.offers and r.hint==b"Test (insufficient resources for research)"
            e.wallet[poor]=10000
            e.owned=0
            r=quote(e)
            assert not commit(e,choice).commit and not r.offers and r.hint==b"Test"
            e.owned=1
            e.active=(e.slot+1)%30
            r=quote(e)
            assert not commit(e,choice).commit and r.notice==b"You can't research two spells at a time"
            e.active=e.slot
            e.spell=trial.spell
            e.deck=trial.deck
            e.spent=1
            free=commit(e,-1,True)
            assert quote(e).open and free.commit and free.permanent and free.spell==trial.spell
            assert quote(e).hint==b"Research is underway (current spell is Test)"
            assert not commit(e,0).commit
            e.permanent=1
            assert not commit(e,-1,True).commit and quote(e).hint==b"Test (permanent)"


def town_commands(vm,ref,rng,cases):
    with vm.profile("gem_town","gem_scripts","gem_settings","advanced_classes","gem_spell_research"):
        town = records["ScreenControls"](screen=schema.screen.names.split().index("town"),room=16,enhancements=-1)
        opener = vm.send_one("gem_town", "ScreenControls", town)
        assert opener.count == 1 and opener.items[0].needsTownMenu
        assert not vm.send_one("gem_scripts", "ScreenControls", town).items[0].needsTownMenu
        e=records["ScreenControls"](screen=schema.screen.names.split().index("townMenu"),room=16)
        e.city.visiting,e.city.options=42,-1
        menu=vm.send_one("advanced_classes","ScreenControls",e)
        assert menu.count==3 and [(item.name,item.sprite) for item in menu.items[:3]]==[
            (b"ac.smith",b"upgrsmth.def"), (b"ac.enchanter",b"enchant.def"), (b"ac.time",b"avxmktt0.def")]
        assert all(item.caption and item.hint and item.help for item in menu.items[:3])
        actions=[]
        for i in range(menu.count):
            item=menu.items[i]
            event=records["TownCommand"](city=e.city,key=item.name)
            event.leader.hero = 42
            result = vm.send_one("advanced_classes","TownCommand",event)
            actions.append((result.action,result.view.values[0]))
            event.city.visiting = 43
            assert not vm.send_one("advanced_classes","TownCommand",event).action
        # The two rows of advanced classes skills.erm 30502 and the one of 35097. GEM itself has none.
        assert actions == [(1,0), (1,1), (2,0)]
        # Workshop eligibility follows the current halls and the demolition
        # rule. The Market of Time is also open from the marketplace.
        for demolition, hall in itertools.product((False, True), repeat=2):
            for building in range(17):
                event = records["TownCommand"](city=e.city, origin=1, building=building, demolition=demolition)
                event.built[10] = hall
                event.leader.hero = 42
                result = vm.send_one("advanced_classes","TownCommand",event)
                panel = (hall or not demolition) and (building <= 4 or building == 16)
                assert result.action == (2 if building == 14 else int(panel))
                assert not result.resumeDemolition
                if panel:
                    assert result.view.values[0] == int(building != 16)
                    event.step = schema.records["TownCommand"]["step"].names.split().index("closed")
                    event.input.values[:] = result.view.values[:]
                    closed = vm.send_one("advanced_classes","TownCommand",event)
                    assert bool(closed.resumeDemolition) == demolition
                    if demolition:
                        for required in (26, *range(30, 37)):
                            event.built[required] = True
                            blocked = vm.send_one("advanced_classes","TownCommand",event)
                            assert bool(blocked.resumeDemolition) == (building == 16)
                            event.built[required] = False
                        event.input.values[4] = 1
                        switched = vm.send_one("advanced_classes","TownCommand",event)
                        assert switched.action == 1 and not switched.resumeDemolition
        e.room=2
        assert not vm.send_one("advanced_classes","ScreenControls",e).count
        e.room=16
        e.city.visiting,e.city.options=-1,0
        assert not vm.send_one("advanced_classes","ScreenControls",e).count
        # GEM_UpgradeTownSelection of the plugin (0x100099A0): the stacks in their order, the garrison first, each
        # as long as the rest of the money pays for it. An order for several stacks leaves out the skeletons.
        def words(key,*values):
            return advanced.drawn(ref.say("gem_plugin.town_upgrade."+key).decode("cp1252") % values)
        for _ in range(cases):
            role, slot = rng.choice([("garrison", -1), ("visitor", -1), ("none", -1)] +
                                    [(r, i) for r in ("garrisonSlot", "visitorSlot") for i in range(7)])
            bulk = rng.randrange(4) == 0
            e = screen_event(screen=4, role=role, slot=slot, heldA=not bulk, device=1, down=not bulk,
                             button=b"gem_town_upgrade_all" if bulk else b"", enhancements=rng.choice((-1, 511)))
            units, wallet = e.upgrades.units, e.upgrades.wallet.resources
            for i in range(7):
                wallet[i] = rng.choice((0, 5, 20, rng.randrange(20000)))
            for i, stack in enumerate(units):
                stack.source, stack.target = rng.choice([0, 56]), rng.choice((-1, 1, 1, 1))
                if rng.randrange(3) and stack.target >= 0:
                    stack.count = rng.randint(1, 100)
                    stack.price[6] = stack.count * rng.randint(0, 100)
                    stack.price[i%6] = rng.randrange(10)
            valid = {"garrison": range(7), "visitor": range(7, 14), "garrisonSlot": [slot],
                     "visitorSlot": [7 + slot], "none": []}
            meant = range(14) if bulk else valid[role]
            left, chosen = list(wallet[:7]), []
            for i in meant:
                stack = units[i]
                if stack.count and not (len(meant)>1 and stack.source==56) and all(a>=b for a,b in zip(left,stack.price)):
                    left = [a-b for a,b in zip(left, stack.price)]
                    chosen.append(i)
            r = issue(vm, "gem_scripts", e)
            assert [i for i in range(14) if r.selected[i]] == chosen, (role, slot, chosen, list(r.selected))
            assert requested(r) == ("upgrade" if chosen else "notice" if bulk else "none")
            # Only the button asks. It also reports an empty selection.
            spent = [a-b for a,b in zip(wallet, left)]
            price = "".join(f"{{{spent[i]}}} {{~>smalres.def:{i}}} " for i in range(6,-1,-1) if spent[i])
            assert schema.promptKind.names.split()[r.prompt.kind] == ("question" if bulk and chosen else "none")
            assert r.prompt.text == (words("confirmation",len(chosen),price or "Free") if bulk and chosen else b"")
            assert r.notice == (words("nothing_to_upgrade") if bulk and not chosen else b"")
            e.enhancements = 0
            r = issue(vm, "gem_scripts", e)
            assert not r.action and not any(r.selected)
        # A hover reports deficits even when this town cannot sell the upgrade.
        e = records["ScreenHint"](kind=schema.hintKind.names.split().index("upgrade"), screen=4,
                                  enhancements=1, before=b"Pikemen", after=b"Halberdiers")
        e.offer.count, e.offer.price[6], e.wallet.resources[6] = 3, 60, 59
        message = vm.send_one("gem_scripts", "ScreenHint", e).message
        assert message.startswith(b"{3} Pikemen --> {3} Halberdiers  \x0e 60 ") and b" /  1  " in message
        e.wallet.resources[6] = 60
        message = vm.send_one("gem_scripts", "ScreenHint", e).message
        assert b"{60}" in message and b"/" not in message and b"\x0e" not in message
        e.enhancements = 0
        assert not vm.send_one("gem_scripts", "ScreenHint", e).message


def gem_shortcuts(vm,ref,rng,cases):
    with vm.profile("gem_scripts"):
        for mon in (45,64,65,94,95,172,195,0):
            sheet=records["CreatureRanksResult"]()
            for row,kind in zip(sheet.rows,"pa"):
                row.kind=ord(kind)
                row.detail=21 if mon in (45,195) else 14 if mon in (94,95) else 24
            vm.send("CreatureRanks",records["CreatureRanks"](unit=mon),sheet)
            for i,kind in enumerate("pa"):
                row=sheet.rows[i]
                if mon in (94,95):
                    assert (row.kind,row.detail)==(ord("f"),ord("E"))
                    assert row.level[:]==[0]*4+[1]*7
                elif mon and i==(mon==195):
                    assert row.kind==ord("K" if i else "J")
                    assert row.detail==(50 if mon in (64,65,172) else 42)
                    assert row.level[:]==[5*rank for rank in range(11)]
                else:
                    assert (row.kind,row.detail)==(ord(kind),21 if mon in (45,195) else 24)
                    assert not any(row.level)
        for wide in (False,True):
            for goal in (3,4):
                e=records["StackWalk"](wide=wide,start=3,goal=goal)
                assert bool(vm.send("StackWalk",e).cancel)==(wide and goal==3)
        for mask in (0,16,32,48):
            for friendly in (False,True):
                e = screen_event(device=2, down=True, screen=1, enhancements=mask, role="general", slot=1,
                                 friendly=friendly)
                assert (requested(issue(vm, "gem_scripts", e)) == "inspect") == bool(mask&32 or friendly and mask&16)
        for alt in (False, True):
            e = screen_event(device=1, down=True, role="map", shift=True, alt=alt, hero=4,
                             mapHero=7, mapName=b"Gier")
            first = issue(vm, "gem_scripts", e)
            assert requested(first) == ("prompt" if alt else "selectHero")
            if alt:
                assert first.prompt.kind == schema.promptKind.names.split().index("question")
                assert first.prompt.text == advanced.drawn(ref.say("gem.map.herokill", hero_name="Gier").decode())
                e.step = 1
                for e.reply in (0, 1):
                    assert requested(issue(vm, "gem_scripts", e)) == ("dismissHero" if e.reply else "consume")
                e.step = 0
            e.down = False
            assert not issue(vm, "gem_scripts", e).action
            e.down = True
            for e.mapHero in (-1, 4):
                assert not issue(vm, "gem_scripts", e).action
        e = screen_event(device=2, down=True, role="map", alt=True, mapHero=4, hero=4)
        assert requested(issue(vm, "gem_scripts", e)) == "inspect"
        e.mapHero = -1
        assert requested(issue(vm, "gem_scripts", e)) == "route"
        for kind in ("status", "help"):
            e=records["ScreenHint"](kind=schema.hintKind.names.split().index(kind),screen=4,
                                    button=b"Bank",module=b"es_leprechaun_bank",original=b"Bank")
            assert not vm.send_one("gem_scripts","ScreenHint",e).message
        e=records["ScreenHint"](hour=2,minute=3,second=5,battery=-1)
        assert vm.send("ScreenHint",e).message==b"{Time:} 02:03:05"
        e.battery=26
        assert vm.send("ScreenHint",e).message==b"{Time:} 02:03:05\n\n{Battery charge:} 26%"
        e=records["ScreenHint"](kind=2,screen=1,available=700,cost=250)
        gold=ref.say("gem.battle.surrendGold",gold=700).decode()
        assert vm.send("ScreenHint",e).message==advanced.drawn(gold+ref.say("gem.battle.surrendPrice",price=250).decode())
        e.cost=-1
        assert vm.send("ScreenHint",e).message==advanced.drawn(gold)
        e.kind,e.available,e.screen=1,1300,0
        for _ in range(cases):
            e.cost=rng.randint(1,2700)
            s=vm.send("ScreenHint",e).message
            assert b"{%d} movement points"%e.cost in s
            assert (b"Remains: {%d} movement points"%(1300-e.cost) in s)==(e.cost<=1300)
            assert (b"Cannot reach this place on this turn" in s)==(e.cost>1300)


def festivals(vm,ref,rng,cases):
    with vm.profile("gem_scripts"):
        for month,day in ((4,1),(4,2),(3,1)):
            e=records["Festival"](month=month,day=day)
            assert bool(vm.send("Festival",e).offer)==(month==4 and day==1)
            if day==1 and month==4: assert vm.send("Festival",e).offer==b"Do you wanna have a bad time?"
        # gem_scripts.erm 499-522: two shuffles per tier, consumed from the end.
        steps=[(i,8) for i in range(8)]*14
        for _ in range(cases):
            rolls=[rng.randint(*x) for x in steps]
            with vm.draws(*rolls) as ranges:
                r=vm.send("FestivalMix",records["FestivalMix"]())
            assert ranges==steps
            assert (r.disarm,r.slow,r.speed,r.undeadDragons,r.reverseDiscount)==(19,56,2,1,1)
            for tier in range(7):
                for k in range(2):
                    towns=list(range(9))
                    for i,j in enumerate(rolls[(2*tier+k)*8:(2*tier+k)*8+8]): towns[i],towns[j]=towns[j],towns[i]
                    for town in range(9):
                        assert r.sources[14*town+7*k+tier]==towns[::-1].index(town)
            e=records["FestivalMix"](mode=1)
            e.sources[:]=r.sources
            with vm.draws():
                assert list(vm.send("FestivalMix",e).sources)==list(r.sources)
                legacy=records["FestivalMix"](mode=2)
                legacy.sources[:14]=r.sources[:14]
                restored=vm.send("FestivalMix",legacy)
                assert list(restored.sources)==[(source+t)%9 for t in range(9) for source in r.sources[:14]]
        # Lines 644 to 768: a shot at anybody of the side, the sound of a hero's spell, one hit point after a sacrifice.
        for kind,rolls,asked,prank in ((0,(0,5),[(0,3),(0,5)],0),(0,(1,),[(0,3)],0),(1,(0,),[(0,14)],1),(1,(1,),[(0,14)],0),
                                       (2,(1,),[(1,10)],1),(2,(2,),[(1,10)],0)):
            with vm.draws(*rolls) as ranges:
                r=vm.send("FestivalAction",records["FestivalAction"](kind=kind,targets=6))
            assert ranges==asked and r.index==(5 if len(rolls)==2 else -1) and r.prank==prank


def classic_rules(vm, **options):
    event = records["Scenario"](campaignId=-1, **options)
    return vm.send("Scenario", event, portrait=-1, maxHeroes=8, maxSkills=8).classic


def artifact_work(vm,ref,rng,cases):
    def auras(r):
        return sorted((a.unit, a.kind, a.amount) for a in r.auras if a.amount)

    with vm.profile():
        for loading in (False, True):
            assert not auras(classic_rules(vm, loading=loading))
            default = classic_rules(vm, expanded=True, loading=loading)
            assert not default.replaceOmens and auras(default) == [(150, 0, 1), (153, 3, 1)]
    with vm.profile("gem_fixes"):
        for generated, expanded in itertools.product((True, False), repeat=2):
            r=classic_rules(vm, generated=generated, expanded=expanded)
            assert r.limit==(74 if generated else 0)
            assert r.archRepairs
            prep = records["BattlePrepare"](stage=2)
            assert vm.send_one("gem_fixes", "BattlePrepare", prep).route == 1
            prep.tutorial = 1
            assert not vm.send_one("gem_fixes", "BattlePrepare", prep).route
            prep.tutorial, prep.rightHuman = 0, 1
            assert not vm.send_one("gem_fixes", "BattlePrepare", prep).route
            assert r.freeBlockedDoor
            assert r.equipment and r.ownerCheck and r.oneNotice and r.warMachinePrice==1
            assert r.cheats and r.speed==9 and r.replay==3 and r.replaceOmens
            assert auras(r) == [(150, 0, 2), (153, 3, 2), (154, 1, 2), (156, 2, 2), (196, 1, 1)]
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
        for scenario in range(1,5):
            for loading in (False,True):
                e=records["Scenario"](campaign=b"good1.H3C",scenario=scenario,campaignId=0,loading=loading)
                r=vm.send("Scenario",e,portrait=-1,maxHeroes=8,maxSkills=8).dwellingGoal
                assert bool(r.personal)==(scenario==3)
                if scenario==3: assert (r.kind,r.subtype)==(17,25)
        for faction in range(9):
            e=records["GuildRestoration"](faction=faction,generated=True)
            assert vm.send("GuildRestoration",e).level==(4,5,5,5,5,5,3,3,5)[faction]
            e.generated=False
            assert not vm.send("GuildRestoration",e).level
        for flags in (0,64,128,192):
            r=vm.send("ArtifactDetails",records["ArtifactDetails"](options=flags))
            assert (bool(r.skills),bool(r.list))==(bool(flags&64),bool(flags&128))
        for spell,known,valid,fire,mana,roll in itertools.product((21,22,23,24,3),range(2),
                range(2),range(4),(16,17,18),range(2)):
            e=records["TacticalSpell"](spell=spell,known=known,valid=valid,fire=fire,price=17,mana=mana)
            able=bool(known and valid and fire>=2 and spell in (21,22,23) and mana>=17)
            with vm.draws(*[roll]*able) as ranges: r=vm.send("TacticalSpell",e)
            assert ranges==[(0,1)]*able and bool(r.berserk)==(able and not roll)
    with vm.profile("gem_fixes","wog_war_machines_3"):
        assert not classic_rules(vm).warMachinePrice
    # The empty DLL in Advanced Classes masks only GEM's AI battle plugin.
    for profile in (("gem_fixes","advanced_classes 0"),("advanced_classes 9","gem_fixes")):
        with vm.profile(*profile):
            rules=classic_rules(vm)
            prep = records["BattlePrepare"](stage=2)
            assert rules.archRepairs and not vm.send_one("gem_fixes", "BattlePrepare", prep).route


def choices(vm, ref, rng, cases):
    # Option 794, lines 18 to 50: a line for each player of the game, and the people are marked. All subsets of the
    # eight players.
    assert "!!VR(defaultChoiceBits:y):+(playerBits);" in ref.script("es_open_map")
    with vm.profile("es_open_map", "wog_extension_heroes", "trainer", "trainer_tile_hint"):
        for generated in (0, 1):
            assert vm.send("MapOptions", records["MapOptions"](randomMap=generated)).extensions
            for loading in (0, 1):
                e = records["WorldReady"](loading=loading, generated=generated, width=72, height=72,
                                          levels=1, day=1, difficulty=2)
                r = vm.send("WorldReady", e)
                # The hints of the squares are off until F6 or the setting of the module.
                assert r.trainer and not r.coordinates
        for mask in range(256):
            e = records["NewGame"]()
            for i, player in enumerate(e.players):
                player.color = i
                player.occupied = (mask >> i) & 1
                player.human = (i + mask) % 3 != 0
                e.names[i].value, e.colors[i].value = b"Name %d" % i, b"color %d" % i
            result = vm.send("NewGame", e)
            assert list(result.reveal) == [p.occupied and p.human for p in e.players]
            assert result.title == advanced.drawn(ref.say("es.794.title").decode("cp1252"))
            assert [row.value for row in result.rows] == [
                ref.say("es.794.opt", player=f"Name {i}", colour=f"color {i}") if p.occupied else b"" for i, p in enumerate(e.players)]
    with vm.profile("trainer_tile_hint 1"):
        assert vm.send("WorldReady", records["WorldReady"](width=72, height=72, levels=1, day=1)).coordinates
    with vm.profile("es_custom_primary", "es_monster_resources", "es_monster_artifacts",
                    "es_economy", "gem_fixes"):
        # 881:79 offered the full balance even at the skill limit.
        for credit in (0, 1, 99, 100, 125, 199, 200, 9800, 9900, 10025, 12000):
            question = records["HeroCommand"](control=1, slot=1, credit=credit, room=249, shift=True,
                                                down=True, held=-1, skill=-1)
            r = vm.send_one("es_custom_primary", "HeroCommand", question)
            amount = credit // 100
            assert r.amount == amount and bool(r.title) == bool(amount)
            assert (str(amount).encode() if amount else b"do not have") in r.prompt
        for room in (0, 1, 2):
            question = records["HeroCommand"](control=1, slot=1, credit=225, room=room, shift=True,
                                                down=True, held=-1, skill=-1)
            r = vm.send_one("es_custom_primary", "HeroCommand", question)
            assert r.amount == room and r.action == (3 if room else 2)
            assert ref.say("es.881.avail", points=room) in r.prompt
            if room:
                question.phase = 1
                reply = vm.send_one("es_custom_primary", "HeroCommand", question)
                assert reply.prompt == ref.say("es.881.ask2") and reply.price == 100
                question.phase, question.amount = 2, 9
                change = vm.send_one("es_custom_primary", "HeroCommand", question)
                assert (change.action, change.amount, change.price) == (5, room, 100)
        for income, rank, specialist in itertools.product((0, 19, 20, 500, 3999), range(4), range(2)):
            power = max(rank, 1) + specialist
            town = records["TownIncome"](hall=1, base=income, estates=power, focused=power)
            bonus = vm.send("TownIncome", town, total=income).contribution
            e = records["HeroCommand"](skill=13, mastery=max(rank, 1), held=-1, down=1, estatesBonus=bonus)
            r = vm.send_one("es_economy", "HeroCommand", e)
            assert r.action == 2 and ("{%d} gold per day" % (income * power // 20)).encode() in r.prompt
        for count, subject in ((1, b"it's"), (2, b"they're")):
            e = records["AdventureQuery"](purpose=schema.queryPurpose.names.split().index("notice"))
            e.offer.visit.object, e.offer.visit.human = 54, 1
            e.band.count, e.band.name, e.band.item = count, b"Guard", b"Golden Bow"
            r = vm.send_one("es_monster_artifacts", "AdventureQuery", e)
            assert r.handled and b"Guard" in r.hint and subject in r.hint and b"{Golden Bow}" in r.hint
        assert b"Monster Resources" in vm.send("LootReminder").enable
        for visited in (0, 1):
            r = vm.send("KeymasterHint", records["KeymasterHint"](visited))
            assert r.text == (b"(Keymaster's Tent visited)" if visited else b"(Keymaster's Tent not visited)")


def computer_draft(vm, ref, rng, cases):
    # AMER_HumanAI_Main.erm 85-87, gem_fixes.erm 458-464 and option 792
    # at 13 and 19 run in distinct phases, regardless of profile order.
    # On load this checks the fallback for older save trailers. The saved
    # UN:J4 value takes precedence in integration.cpp checkHumanAISettings.
    for profile in (("human_ai",), ("human_ai", "gem_fixes"), ("gem_fixes", "human_ai"),
                    ("es_hostile_ai", "gem_fixes", "human_ai"),
                    ("human_ai", "gem_fixes", "es_hostile_ai")):
        with vm.profile(*profile):
            for loading, radius in itertools.product((0, 1), (0, 3000, 4096, 4097, 16200, 64000)):
                game = records["Scenario"](loading=loading)
                game.humanAI.present, game.humanAI.radius = 1, radius
                result = vm.send("Scenario", game, portrait=-1, maxHeroes=8, maxSkills=8,
                                 searchDistance=32000)
                expected = 32000 if "gem_fixes" in profile and radius <= 4096 else radius
                hostile = "es_hostile_ai" in profile
                assert result.searchDistance == (64000 if hostile else expected)
                assert result.searchSlot == (0 if hostile else 3 if "gem_fixes" in profile else 1)
    with vm.profile("human_ai 3"):
        for day, first, generated in itertools.product((1,2), (0,1), (0,1)):
            phase = records["Turn"](phase=schema.turnPhase.names.split().index("starting"), player=0,
                                    first=first, day=day, generated=generated)
            request = vm.send_one("human_ai","Turn",phase)
            assert bool(request.walk) == bool(day == 1 and first and generated)
            if request.walk:
                assert request.actors.count == 1 and not request.actors.passes[0].towns
                assert request.actors.scope == schema.turnScope.names.split().index("computers")
        actor = records["TurnActor"](player=5)
        roster = actor.founders
        roster.active, roster.count = True, 3
        roster.current.ability, roster.current.subject = 0, 5
        for slot, skill in enumerate((5, 1, 2)):
            roster.choices[slot].ability, roster.choices[slot].subject = 0, skill
        for tyrant, skill, replace in ((1,5,False), (0,1,False), (0,2,False), (0,5,True)):
            roster.tyrant, roster.current.subject = tyrant, skill
            reply = vm.send_one("human_ai","TurnActor",actor)
            assert bool(reply.action) == replace
            if replace:
                assert reply.successor == 1  # First eligible, even if a later choice is rated higher.
        roster.count = 1
        assert not vm.send_one("human_ai","TurnActor",actor).action
        for skill, score in ((1, 100), (2, 120), (5, 30)):
            rank = records["Turn"](phase=1,player=5,subject=schema.turnSubject.names.split().index("ranking"))
            rank.wallet.player, rank.players[5].alive = 5, True
            rank.candidates.count = 1
            candidate = rank.candidates.heroes[0]
            candidate.ability, candidate.subject, candidate.level = 0, skill, 10
            candidate.primary[:] = [2,3,4,22]
            result = vm.send_one("human_ai","Turn",rank).ranking
            assert result.write and result.heroes[0].value == 10*(6*score//100)+3+4+4+22-2
    source = ref.script("ai_hiring")
    assert "!!FU&(day)=1:E;" in source and "!!if&(leftHeroWorth)>=(rightHeroWorth):;" in source
    assert "!!if&(hiringWorth)>i^huAI_currentHero_Worth_%i^:;" in source
    assert "!!if&i^huAI_currentHero_Count^<(allowedHeroes):;" in source
    for setting in (0, 1, 4, 8):
        with vm.profile("human_ai", f"ai_hiring {setting}"):
            turn = records["Turn"](phase=1, player=5, day=2)
            turn.wallet.player, turn.players[5].alive = 5, True
            assert not vm.send_one("ai_hiring","Turn",turn).walk
            turn.mapOpen = True
            for day,tyrant in itertools.product((1,2), range(2)):
                turn.day, turn.players[5].tyrant = day, tyrant
                order = vm.send_one("ai_hiring","Turn",turn)
                assert order.walk == (schema.turnWalk.names.split().index("tavern")
                                      if day > 1 and not tyrant and setting else 0)
            for owner,visitor,built in itertools.product((0,5), (-1,0), range(2)):
                gate = records["TavernOrder"](player=5,owner=owner,visitor=visitor,tavern=built)
                assert vm.send_one("ai_hiring","TavernOrder",gate).visit == (owner==5 and visitor<0 and built)
            for count, scores in itertools.product(range(10),
                    ((-1,-1), (-1,10), (9,10), (11,10), (12,12), (5,20))):
                e = records["TavernOrder"](stage=1,player=5,town=0,count=count,capacity=8,limit=8)
                for i in range(count):
                    e.ranked[i].value = 10
                for slot, score in enumerate(scores):
                    e.offers[slot].id = slot if score>=0 else -1
                    e.offers[slot].primary[2] = max(score,0)
                r = vm.send_one("ai_hiring","TavernOrder",e)
                # The absent slot never competes. At the configured limit
                # only a strict improvement displaces an incumbent.
                active = setting > 0 and max(scores)>=0
                admit = active and (count < setting or max(scores)>10)
                assert r.hire == admit
                if admit:
                    assert r.slot == scores.index(max(scores))
                    assert r.value == max(scores) and r.insert == (0 if r.value > 10 else count)
                assert r.release == (active and count + admit > setting)
                if r.release:
                    assert r.drop == count-1 and not r.distribute
            if setting:
                e.count, e.mobile = 8, 8
                e.ranked[7].mobile = False
                refused = vm.send_one("ai_hiring","TavernOrder",e)
                assert refused.stop and not refused.hire and not refused.release
                e.ranked[7].mobile = True
                swap = vm.send_one("ai_hiring","TavernOrder",e)
                assert swap.hire and swap.release and swap.drop == 7
    with vm.profile("ai_hiring 4"):
        turn.players[5].tyrant = False
        assert not vm.send_one("ai_hiring","Turn",turn).walk
    with vm.profile("human_ai 1", "ai_hiring 2", "ai_artifacts"):
        e = records["TavernOrder"](stage=1,player=5,town=0,count=3,limit=8,capacity=8)
        e.ranked[2].value = 10
        e.offers[1].id = -1
        # Departing heroes distribute gear in lite mode. Spare offers
        # surrender their items only when full artifact handling is active.
        leave = vm.send_one("ai_hiring","TavernOrder",e)
        assert not leave.hire and leave.release and leave.distribute
        e.stage = 2
        assert not any(vm.send_one("ai_hiring","TavernOrder",e).strip)
        e.generated = True
        assert list(vm.send_one("ai_hiring","TavernOrder",e).strip) == [1,0]
    ini = (ref.root / "Mods/AMER_HumanAI/AMER_HumanAI.ini").read_text(encoding="latin1")
    # The legacy INI is active at line 46. The separate runtime callback is
    # declared at line 68 for other mods and has no caller in Human AI.
    main = (ref.root / "Mods/AMER_HumanAI/Data/s/AMER_HumanAI_Main.erm").read_text(encoding="latin1")
    assert "!!FU(huAI_LoadConfig_FromLegacyIni):P;" in main and main.count("huAI_LoadConfig_FromRuntime") == 1
    assert "!!VR(amountToRes)&(amountToRes)>(losses):S(losses);" in ref.script("ai_behavior")
    with vm.profile("human_ai", "ai_behavior", "ai_handicaps", "ai_troops", "ai_hiring", "ai_artifacts"):
        game = records["Scenario"]()
        s = game.humanAI
        s.present, s.radius, s.lite, s.hires = 1, 12000, 1, 6
        s.equipment, s.troops, s.visible, s.upgrades = 1, 1, 1, 2
        s.recover, s.replaceSkills, s.demonFarm = 170, 0, 0
        s.gold, s.income, s.experience, s.mana, s.growth = 700, 4, 17, 1, 10
        s.portal, s.fly = 11, 17
        config = vm.send("Scenario", game, portrait=-1, maxHeroes=8, maxSkills=8)
        assert config.searchDistance == 12000
        for generated in (0,1):
            plan = vm.send("AIPlan", records["AIPlan"](player=5,generated=generated))
            assert (plan.equipment, plan.troops, plan.open, plan.upgrades) == (generated, generated, generated, 2*generated)
            assert plan.mana == 1
            offer = records["TavernOrder"](stage=1, player=5, town=1, capacity=8, limit=8)
            for size in (5, 6):
                offer.count, offer.mobile = size, size
                assert vm.send_one("ai_hiring","TavernOrder",offer).hire == (size == 5)
        monday = records["Turn"](phase=1, player=0, weekday=1, week=2, firstHuman=True)
        monday.wallet.player = 0
        monday.players[0].alive = monday.players[0].human = True
        def handicap():
            return vm.send_one("ai_handicaps", "Turn", monday)
        request = handicap()
        assert request.claimWeek and request.walk == schema.turnWalk.names.split().index("objects")
        row = request.objects.rows[0]
        assert (request.objects.count, row.kind, row.subtype, row.exposedOnly) == (1, 54, -1, True)
        for key, value in (("firstHuman", False), ("week", 1), ("weekday", 2), ("handicapWeek", 2)):
            saved = getattr(monday, key)
            setattr(monday, key, value)
            result = handicap()
            assert not result.claimWeek and not result.walk
            setattr(monday, key, saved)
        monday.subject = schema.turnSubject.names.split().index("object")
        monday.site.kind = 54
        for week, tier, growth, count, new in ((2, 0, 19, 51, 52), (2, 6, 20, 51, 0), (3, 6, 20, 51, 53),
                                               (4, 6, 1, 51, 0), (5, 6, 1, 51, 52), (5, 1, 23, 3999, 4000)):
            monday.week, monday.monster.tier = week, tier
            monday.monster.count, monday.monster.growth = count, growth
            result = handicap()
            assert not result.claimWeek and result.monster.count == new
        for level in (10, 11, 16, 17):
            e = records["HeroLevel"](level=level, phase=1)
            e.rival.active, e.rival.rank = True, 1
            promotion = vm.send_one("ai_handicaps", "HeroLevel", e).study
            assert (promotion.portal, promotion.fly) == (level >= 11, level >= 17)
            e.rival.tyrant = True
            assert not vm.send_one("ai_handicaps", "HeroLevel", e).action
            e.rival.tyrant, e.phase = False, 3
            promotion = vm.send_one("ai_handicaps", "HeroLevel", e).study
            assert not promotion.portal and not promotion.fly
            assert not vm.send_one("ai_behavior", "HeroLevel", e).action  # ReplaceSkills=0
        seat = records["Turn"](phase=1, player=5)
        seat.wallet.player, seat.players[5].alive = 5, True
        assert list(vm.send_one("ai_handicaps", "Turn", seat).payment.change) == [8, 4, 8, 4, 4, 4, 700, 0]
        seat.wallet.resources[:2] = [2147483645, -5]
        assert list(vm.send_one("ai_handicaps", "Turn", seat).payment.change[:2]) == [2, 4]
        for field in ("tyrant", "human", "alive"):
            setattr(seat.players[5], field, field != "alive")
            assert not any(vm.send_one("ai_handicaps", "Turn", seat).payment.change)
            setattr(seat.players[5], field, field == "alive")
        # At 17%, the stored single-precision multiplier is just under
        # 1.17. Only heroes below level 70 get this morning's grant.
        assert vm.send_one("human_ai", "Turn", seat).walk == schema.turnWalk.names.split().index("ranking")
        seat.subject = schema.turnSubject.names.split().index("ranking")
        for size in (0, 1, 3, 20):
            seat.candidates.count = size
            expected = []
            for slot in range(size):
                candidate = seat.candidates.heroes[slot]
                candidate.id, candidate.ability, candidate.subject = slot, 0, 1
                candidate.level = 10 + slot % 2
                value = candidate.level * 6
                expected.append((value, slot))
            result = vm.send_one("human_ai", "Turn", seat).ranking
            assert result.write and result.count == size
            assert [(r.value, r.slot) for r in result.heroes[:size]] == sorted(expected, reverse=True)
        seat.subject = 1
        for xp, level, gain in ((100, 1, 16), (101, 69, 17), (100, 70, 0), (2000000000, 68, 0)):
            seat.hero.experience, seat.hero.level = xp, level
            assert vm.send_one("human_ai", "Turn", seat).hero.experience == gain
        seat.hero.experience, seat.hero.level = 100, 1
        seat.players[5].tyrant = True
        assert not vm.send_one("human_ai", "Turn", seat).hero.experience
        seat.subject = 0
        clear = vm.send_one("human_ai", "Turn", seat)
        assert not clear.walk and clear.ranking.write and not clear.ranking.count
        seat.phase, seat.subject = 4, 0
        refill = vm.send_one("ai_handicaps", "Turn", seat)
        assert not any(refill.payment.change) and refill.walk == 1
        seat.subject, seat.hero.maxMana = 1, 100
        for mana, difference in ((0, 100), (55, 45), (100, 0), (200, 0)):
            seat.hero.mana = mana
            assert vm.send_one("ai_handicaps", "Turn", seat).hero.mana == difference
        pit = vm.send("Creature", records["Creature"](id=50), value=765, minDamage=1, maxDamage=1)
        assert pit.value == 765
        losses = records["ArmyRecovery"](attacker=1, beforeMana=25)
        losses.original[0].count, losses.survivors[0].count = 90, 30
        assert vm.send_one("ai_behavior", "ArmyRecovery", losses).restore[0] == 60
        assert vm.send_one("ai_handicaps", "ArmyRecovery", losses).returnMana
        losses.beforeMana = -1
        assert not vm.send_one("ai_handicaps", "ArmyRecovery", losses).returnMana
        losses.phase, losses.beforeMana = 1, 25
        assert not vm.send_one("ai_handicaps", "ArmyRecovery", losses).returnMana
        assert not any(vm.send_one("ai_behavior", "ArmyRecovery", losses).restore)
    # A legacy setting does not activate a module the profile left disabled.
    with vm.profile("human_ai"):
        vm.send("Scenario", game, portrait=-1, maxHeroes=8, maxSkills=8)
        plan = vm.send("AIPlan", records["AIPlan"](player=5,generated=1))
        assert not any((plan.equipment, plan.troops, plan.mana))
        seat.phase, seat.players[5].tyrant = 1, False
        assert not vm.send_one("human_ai", "Turn", seat).hero.experience
    assert "Handicap_TownPortal=-1" in ini and "Handicap_Fly=-1" in ini and "ReplaceSkills=1" in ini
    assert "huAI_badSkillsList^/0/(SKILL_SCOUTING)" in ref.script("ai_behavior")
    assert "huAI_goodSkillsList^/0/(SKILL_OFFENCE)" in ref.script("ai_behavior")
    # Behavior.erm 445-478. With the earlier choices taken, Scouting becomes
    # the matching school or falls through to Pathfinding.
    for mods, school, mask in (((), 15, 1), (("es_remagic",), 16, 4)):
        with vm.profile("human_ai", "ai_behavior", *mods):
            for ability, schools in ((-1, 0), (3, 1), (3, 4), (3, 15)):
                e = records["HeroLevel"](phase=3)
                e.rival.active, e.rival.rank, e.rival.bare = True, 1, True
                e.rival.ability, e.rival.schools = ability, schools
                for skill in (3, 22, 17, 23, 7):
                    e.rival.skills[skill] = 2
                r = vm.send_one("ai_behavior", "HeroLevel", e).study
                target = school if schools & mask else 0
                assert r.steps == 2 and list(r.skill[:2]) == [3, target] and list(r.level[:2]) == [0, 2]
    # Both handicap handlers deliberately leave results unchanged with
    # the shipped INI. A script call alone cannot verify these defaults.
    assert "Handicap_Gold=0" in ini and "Handicap_Resources=0" in ini
    with vm.profile("human_ai 0", "ai_handicaps"):
        for phase in (1, 4):
            e = records["Turn"](phase=phase, player=5)
            e.wallet.player, e.players[5].alive = 5, True
            e.wallet.resources[:7] = [2, 1, 3, 5, 8, 13, 14400]
            assert not any(vm.send_one("ai_handicaps", "Turn", e).payment.change)
    # Loading a companion module by itself never enables Human AI.
    with vm.profile("ai_handicaps", "ai_behavior"):
        game.humanAI.trade = True
        vm.send("Scenario", game, portrait=-1, maxHeroes=8, maxSkills=8)
        e.wallet.resources[0] = 200
        for phase, module in ((1, "ai_handicaps"), (4, "ai_behavior")):
            e.phase = phase
            assert not any(vm.send_one(module, "Turn", e).payment.change)
        inactive = records["HeroLevel"](phase=1, level=30)
        inactive.rival.active, inactive.rival.rank = True, 1
        assert not vm.send_one("ai_handicaps", "HeroLevel", inactive).action
        inactive.phase = 3
        assert not vm.send_one("ai_behavior", "HeroLevel", inactive).action
    with vm.profile("human_ai", "ai_behavior", "ai_handicaps"):
        def learned(skills, town, rank=1, ability=-1, subject=0):
            e = records["HeroLevel"](owner=5, hero=12, profession=town*2, level=75, phase=1)
            e.rival.active, e.rival.rank = True, rank
            e.rival.ability, e.rival.subject = ability, subject
            # Only the later OnAfterHeroGainLevel callback can request
            # a view without equipment and retrain the new skill.
            assert not vm.send_one("ai_behavior", "HeroLevel", e).action
            e.phase = 3
            request = vm.send_one("ai_behavior", "HeroLevel", e)
            assert bool(request.action) == bool(rank) and not request.study.steps
            e.rival.bare = True
            for skill, level in skills.items():
                e.rival.skills[skill] = level
            r = vm.send_one("ai_behavior", "HeroLevel", e).study
            assert not r.portal and not r.fly
            result = dict(skills)
            for skill, level in list(zip(r.skill, r.level))[:r.steps]:
                result[skill] = level
            return {skill: level for skill, level in result.items() if level}
        for unit in (49, 50, 51):
            e = records["Creature"](id=unit)
            r = vm.send("Creature", e, value=765, minDamage=1, maxDamage=1)
            assert r.value == (918 if unit == 50 else 765)
        # Scouting becomes Offence with the same level for the two best heroes.
        assert learned({3: 2}, 0, 0) == {3: 2}
        assert learned({3: 2}, 0, 1) == learned({3: 2}, 0, 2) == {22: 2}
        # Tower and Stronghold prioritize Archery. Only Rampart can
        # replace a weak skill with Resistance.
        full = {22: 3, 17: 3, 23: 3, 7: 3, 15: 3, 0: 3, 2: 3, 6: 3, 4: 3}
        for town in (0, 1, 2, 3, 5, 6, 7, 8):
            target = {1: 26, 2: 1, 6: 1, 7: 19}.get(town, 24)
            for skill in (8, 3, 1):
                assert learned({**full, skill: 2}, town) == {**full, target: 2}
            assert learned({22: 2, 17: 2, 23: 2, 3: 1}, town) == {
                22: 2, 17: 2, 23: 2, (1 if town in (2, 6) else 7): 1}
        # A Necropolis hero gives up Leadership. The best hero keeps Diplomacy
        # with Leadership or from the Inferno.
        assert learned({6: 1}, 0) == {6: 1} and learned({6: 1}, 4) == {22: 1}
        assert learned({4: 1}, 3, 1) == {4: 1} and learned({4: 1}, 3, 2) == {22: 1}
        assert learned({4: 1, 6: 1}, 0, 1) == {4: 1, 6: 1}
        # A specialty stays unless it is one of the five weak ones.
        assert learned({9: 1}, 0, 1, 0, 9) == {9: 1}
        assert learned({11: 1}, 0, 1, 0, 11) == {22: 1}


def studies(vm, ref, rng, cases):
    script = next(p for p in ref.sources("advanced_classes") if p.name == "advanced classes skills.erm")
    source = script.read_bytes().decode("latin1")
    with vm.profile("advanced_classes"):
        advanced.shrines(vm, ref, rng, cases)
        advanced.levels(vm, ref, rng, cases)
        movement = {int(n): int(bonus) for n, bonus in
                    re.findall(r"!!VR\(currMp\)&\(equipped\)>0/y99=(\d):\+(\d+);", source)}
        assert len(movement) == 3
        for n in range(6):
            rules = vm.send("SkillRules", records["SkillRules"](n))
            assert rules.movementSupplies == movement.get(n, 0)
            assert rules.manaSupplies == (0, 2, 5, 20, 0, 0)[n]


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
        items = [63, 92, 93, 103, 104]
        for item in range(171):
            mask = 128 << items.index(item) if item in items else 0
            e = artifact_click(item, view=2, side=1, right=1, slot=9)
            r = vm.send_one("wog_artifact_boost", "HeroCommand", e)
            assert r.mask == mask and bool(r.disable) == bool(mask)
            if mask:
                e.phase = 1
                r = vm.send_one("wog_artifact_boost", "HeroCommand", e)
                assert r.mask == mask and r.disable and r.action == 6 and not r.prompt
                e.phase, e.artifact.packed = 0, 1
                assert not vm.send_one("wog_artifact_boost", "HeroCommand", e).action
        for faction, built in itertools.product(range(9), range(16)):
            buildings = [30, 37, {1:17, 4:17, 5:22}.get(faction, 21), 15]
            e = records["TownCommand"](origin=3, building=10+built%4)
            e.city.faction = faction
            e.works.garrison[:] = [-1]*19
            e.works.visitor[:] = [-1]*19
            for i, building in enumerate(buildings):
                e.built[building] = (built >> i) & 1
                e.works.available[building] = not e.built[building]
            expected = [id for id in buildings if e.works.available[id]]
            def proposal():
                return vm.send_one("wog_artifact_boost","TownCommand",e)
            assert not proposal().action
            e.works.visitor[2] = 66
            for both in (False,True):
                if both: e.works.garrison[2] = 66
                r = proposal()
                cost = r.construction
                assert bool(r.action)==bool(expected) and list(cost.buildings[:cost.count])==expected
                if expected:
                    assert schema.townResponse.names.split()[r.action]=="construct"
                    assert schema.townPayer.names.split()[cost.payer] == ("garrison" if both else "visitor")
                    assert cost.slot==2 and cost.prompt.kind==2 and cost.prompt.count==1
                    assert (cost.prompt.pictures[0].kind,cost.prompt.pictures[0].number)==(8,66)
            e.building=9
            assert not proposal().action
            e.building,e.origin=11,1
            assert not proposal().action
            e.origin,e.step=3,1
            assert not proposal().action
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
        for collar, ring, cape, magi in itertools.product(range(2), repeat=4):
            damage = rng.randrange(1, 1000000)
            e = records["HeroBlast"](damage=damage)
            e.worn[76], e.worn[77], e.worn[78], e.worn[139] = collar, ring, cape, magi
            percent = 50 if magi else 5 * collar + 10 * ring + 15 * cape
            assert vm.send("HeroBlast", e).damage == damage + damage * percent // 100
    assert "!!VR(random:y):R0/0/9;" in ref.script("wog_market_of_time")
    with vm.profile("wog_market_of_time", "wogify"):
        map_scan(vm, "wog_market_of_time", 0, 23, 64, 16)
        for obj, subtype, roll in itertools.product((23, 64, 16, 5), range(5), range(10)):
            eligible = obj in (23, 64) or (obj == 16 and subtype in (2, 3))
            with vm.draws(*[roll] * eligible) as ranges:
                r = vm.send_one("wog_market_of_time", "MapSite", records["MapSite"](object=obj, subtype=subtype, width=72))
            assert ranges == [(0, 9)] * eligible and r.action == 2 * (eligible and roll == 0)
    with vm.profile("wog_market_of_time"):
        assert "!!UN:P(WOG_OPT_OBJECTS_REPLACEMENT)/" in ref.script("wog_market_of_time")
        assert not vm.send_one("wog_market_of_time", "MapSite", records["MapSite"](object=64, width=72)).action

def map_rewards(vm, ref, rng, cases):
    rule = ref.script("wog_map_rules")
    assert "!!VRl:S(gameDifficulty) :2 +5;" in rule and "Si^timerMonthWeek^ &1;" in rule
    with vm.profile("wog_map_rules 2097151"):
        for level, human in itertools.product(range(75), range(2)):
            e = records["HeroLevel"](phase=4 if human else 5, level=level, previous=level-1,
                                     human=human, mapRules=32768, interactive=human, name=b"Rion")
            thresholds = (6, 12, 18) if human else (12, 24, 36)
            assert vm.send_one("wog_map_rules","HeroLevel",e).qualities[0] == 1 + sum(level >= t for t in thresholds)
        batch = records["HeroLevel"](phase=4, level=20, previous=4, human=True,
                                     mapRules=32768, interactive=True, name=b"Rion")
        gifts = vm.send_one("wog_map_rules","HeroLevel",batch)
        assert gifts.qualities[:16] == [min(4,1+level//6) for level in range(5,21)]
        assert not any(gifts.qualities[16:]) and b"Rion" in gifts.single and b"artifacts" in gifts.multiple
        batch.setup = True
        assert not vm.send_one("wog_map_rules","HeroLevel",batch).action
        batch.setup, batch.mapRules = False, 0
        assert not vm.send_one("wog_map_rules","HeroLevel",batch).action
        for town, difficulty, week in itertools.product(range(9), range(5), range(1, 5)):
            e = records["RuleBanner"](town=town, difficulty=difficulty, week=week)
            e.defenders[:] = range(14)
            r = vm.send("RuleBanner", e, unit=-1)
            assert r.unit == (12, 5, 13, 150 + town, 150 + town)[difficulty]
            assert r.grow == (week == 1 or (week == 3 and difficulty in (0, 2, 4)))
    with vm.profile("wog_metamorphs"):
        for unit in (164,165,166):
            sheet = records["CreatureRanksResult"]()
            sheet.rows[4].kind, sheet.rows[4].detail = ord("a"), 10
            sheet.rows[9].kind, sheet.rows[9].detail = ord("p"), 67
            vm.send("CreatureRanks", records["CreatureRanks"](unit=unit), sheet)
            resistance, healing = sheet.rows[4], sheet.rows[9]
            assert not sheet.rows[0].kind
            if unit == 165:
                assert (resistance.kind, resistance.detail) == (ord("W"), ord("+"))
                assert resistance.level[:] == [rank * 5 for rank in range(11)]
                assert (healing.kind, healing.detail) == (ord("r"), 75)
                assert healing.level[:] == [0] + [30 + rank * 5 for rank in range(1,11)]
            else:
                assert (resistance.kind, resistance.detail) == (ord("a"), 10)
                assert (healing.kind, healing.detail) == (ord("p"), 67)
                assert not any(resistance.level) and not any(healing.level)
    # 53 wog:933 precedes the scan at 9000 wog:288. Script 41 writes the
    # Gremlin pair after all PI triggers. Option 820 supersedes both dragon
    # and elf upgrades, independent of the order in the profile.
    modules = ("wog_extended_upgrades", "wog_rebalanced_factions 1", "es_additional_upgrades")
    for profile in (modules, modules[::-1]):
        with vm.profile(*profile):
            for unit, early, later in [(1,-1,7), (19,192,137), (29,173,138), (133,-1,132),
                                       (138,-1,29), (170,171,171)]:
                e = records["HillFort"](creature=unit, elsewhere=1, mapSetup=1)
                assert vm.send("HillFort", e, upgrade=-1).upgrade == early
                e.mapSetup = 0
                assert vm.send("HillFort", e, upgrade=-1).upgrade == later
    with vm.profile("wog_neutral_town"):
        upgrades = {118:119, 112:127, 115:123, 114:129, 113:125, 120:121, 130:131}
        # 11 wog:367-373 explicitly write MA:U even though these are also the new town pairs.
        pairs = re.findall(r"^!!MA:U(\d+)/(\d+);", ref.script("wog_neutral_town"), re.M)
        assert len(pairs) == 7
        upgrades.update((int(base), int(elite)) for base, elite in pairs)
        for expanded in range(2):
            policy = vm.send("FactionSetup", records["FactionSetup"](expanded=expanded)).options
            for unit in range(197):
                e = records["HillFort"](creature=unit, policy=policy)
                expected = upgrades.get(unit, -1) if expanded else -1
                assert vm.send("HillFort", e, upgrade=-1).upgrade == expected
                e.elsewhere, e.mapSetup = 1, 1
                assert vm.send("HillFort", e, upgrade=-1).upgrade == -1
            for hero in range(156):
                e = records["LegacyBonus"](hero=hero, policy=policy)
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
            roles = ("adventureOptions", "systemOptions", "nextHero")
            for device, role, down in itertools.product(range(3), roles, range(2)):
                e = screen_event(device=device, role=role, down=down)
                trigger = down and device == 2 and role == "systemOptions"
                assert requested(issue(vm, mod, e)) == ("difficulty" if trigger else "none")
    with vm.profile("difficulty_guards"):
        options = records["Challenge"](day=1, guards=16 | 32 | 2048)
        for human, roll, count in itertools.product(range(2), range(10), (1, 9, 10, 79, 160)):
            e = _wild_prepare(count, human, options)
            with vm.draws(roll, *[2000000] * bool(human and roll)):
                r = vm.send_one("difficulty_guards", "BattlePrepare", e)
            expected = count + (roll != 0)
            assert r.counter == expected
            e = _wild_board(expected, roll, 2000000, options)
            some = roll > 7 and expected//10 not in (0,1,12,13)
            with vm.draws(*[150 if expected >= 140 else 0] * some):
                r = vm.send_one("difficulty_guards", "BattleDeploy", e).arrivals
            assert sum(group.count for group in r.stacks) == expected * (0,12,12,12,12,12,8,8,4,4)[roll]
            e = _wild_reward(expected, options)
            assert vm.send_one("difficulty_guards", "BattleReward", e).field.amount == 200 * (1 + expected // 10) ** 2
        # Lines 2222 and 2226 only switch options 38 and 72 on. They stay on when the choice is taken back, and a
        # choice made on another map does not wake them here. Bits 25 to 27: Karma, the hero, both are known.
        for guards, karma, hero in itertools.product((0, 48), range(2), range(2)):
            options = records["Challenge"](day=1, guards=guards, neutrals=1 << 27 | karma << 25 | hero << 26)
            with vm.draws(*[5, 2000000] * karma):
                assert vm.send_one("difficulty_guards", "BattlePrepare", _wild_prepare(20, 1, options), counter=7).counter == (21 if karma else 7)
            if karma:
                e = _wild_board(20, 5, 2000000, options)
                assert sum(group.count for group in vm.send_one("difficulty_guards", "BattleDeploy", e).arrivals.stacks) == 20 * 6 * (1 + (guards > 0))
                assert vm.send_one("difficulty_guards", "BattleReward", _wild_reward(20, options)).field.amount == 900 * (1 + (guards > 0))
            for roll in range(4):
                with vm.draws(*[roll] * hero):
                    leader = vm.send("NeutralLeader", records["NeutralLeader"](options=options))
                assert leader.lead == (hero and (guards > 0 or roll == 0))


def interactive_rules(vm, ref, rng, cases):
    with vm.profile("ac_switching_actions"):
        for actor, local in itertools.product((-1, 0, 182, 191, 196), range(2)):
            for digit, action in [(1, "melee"), (2, "ranged"), (3, "magic"), (4, "none")]:
                e = screen_event(screen=1, key="digit", digit=digit, actor=actor, localSide=local, down=1)
                expected = action if local and actor in (0, 196) else "none"
                assert requested(issue(vm, "ac_switching_actions", e)) == expected
    for module, action, fields in [
            ("gem_monoliths", "portals", dict(screen=0, device=2, role="map", ctrl=1)),
            ("gem_town", "townMenu", dict(screen=4, key="tilde", townShortcut=1))]:
        with vm.profile(module):
            for down in range(2):
                e = screen_event(down=down, **fields)
                assert requested(issue(vm, module, e)) == (action if down else "none")
    # A button of ERM works when it is let go. The right button has independent help.
    with vm.profile("gem_town"):
        for down, device in itertools.product(range(2), range(3)):
            e = screen_event(screen=4, device=device, down=down, button=b"gem_town_menu")
            r = issue(vm, "gem_town", e)
            if device == 2 and down:
                assert requested(r) == "notice" and r.notice and r.popup
            else:
                assert requested(r) == ("townMenu" if device == 1 and not down else "none")
    # gem_fixes.erm 1110-1177 checks for the WoG Scripts archive. With it present,
    # only script 244 can act. A setting of zero still counts as a loaded script.
    moves = schema.records["ReorderResult"]["action"].names.split()
    for profile, enabled in [((), True), (("wog_options", "wog_commanders"), True),
                             (("wog_skill_text 0",), False), (("wogify 0",), False),
                             (("wog_skill_text 0", "wog_list_reordering"), True)]:
        with vm.profile("gem_fixes", *profile):
            for kind, selected, shift, alt in itertools.product(range(2), range(8), range(2), range(2)):
                e = records["Reorder"](kind=kind, selected=selected, first=2, shift=shift, alt=alt)
                # The first visible slot is skipped. Alt wins over Shift.
                action = moves[vm.send("Reorder", e).action]
                assert action == ("none" if not enabled or selected <= 2 else
                                  "swap" if alt else "first" if shift else "none"), (profile, kind, selected)
    # The optional example reads "netral". Only "neutral" has a value.
    assert "*i^mix_netralStackScaleForHuman^" in ref.script("mix_view")
    assert "!#VRi^mix_neutralStackScaleForHuman^:S100;" in ref.script("mixed_neutrals")
    for mode in (0, 1, 2):
        with vm.profile(f"mix_view {mode}"):
            e = records["MixView"](count=30, name=b"Archers")
            e.counts[0], e.counts[3] = 12, 4
            e.names[0].value, e.names[3].value = b"Archers", b"Griffins"
            r = vm.send("MixView", e)
            assert r.exact == (mode != 0) and r.single == (mode != 2)
            assert bytes(r.text) == (b"Lots (20-49) of Archers", b"30 Archers",
                                     b"{Archers}\n\n12 Archers\n4 Griffins")[mode]
            e.counts[0] = 12345
            if mode == 2: assert b"12.3K Archers" in bytes(vm.send("MixView", e).text)
            e.hint = 1
            assert not vm.send("MixView", e).text
    with vm.profile("mix_view 1", "mixed_neutrals"):
        e = records["MixView"](count=31, name=b"Archers")
        # The Difficulty Mod's copy at difm - era 3.erm:15 uses the actual scale.
        e.rules.chosen, e.rules.regular, e.rules.exact, e.rules.scale = 1, 1, 1, 150
        assert vm.send("MixView", e).text == b"46 Archers"


# The battle moments of "advanced classes skills.erm": !?BF, OnBattlefieldVisible,
# OnAfterTacticsPhase and the first two OnCombatRound.
STAGES = schema.records["BattleStage"]["stage"].names.split()


def battle_stage(vm, ref, rng, cases):
    fields = "attack defense health low high speed".split()
    kinds = dict(pikeman=(0, 0, 1), archer=(2, 0, 1), zombie=(58, 1, 0), devil=(54, 6, 0), captain=(174, 6, 1),
                 catapult=(145, 0, 0), ballista=(146, 0, 0), tent=(147, 0, 0), cart=(148, 0, 0), tower=(149, 0, 0))

    def build(stage, own=("pikeman",), other=("pikeman",), values=(10, 10, 100, 50, 80, 7), skills=None, side=0, **given):
        e = records["BattleStage"](stage=STAGES.index(stage), **given)
        r = records["BattleStageResult"]()
        for dialog in r.dialogs:
            dialog.picture = -1
        e.officerSlot[:] = e.specialtyUnit[:] = (-1, -1)
        for f in e.stacks:
            f.unit = -1
        for i in range(36):
            e.beside[i] = -1
        for base, names in ((21*side, own), (21-21*side, other)):
            for i, name in enumerate(names):
                f, t = e.stacks[base+i], r.stacks[base+i]
                f.unit, f.tier, f.living = kinds[name]
                f.unit += 9 if name == "captain" and base else 0
                f.undead, f.shooter = name == "zombie", name in ("archer", "ballista")
                f.count, f.hex = 5, 40+base+i
                for key, value in zip(fields, values):
                    setattr(f, key, value)
                    setattr(t, key, value)
        e.present[side] = 1
        h = e.leaders[side]
        h.level, h.specialty, h.hero = 1, -1, 1
        for skill, rank in (skills or {}).items():
            h.career.skills[skill] = rank
        return e, r

    def stats(r, i):
        return tuple(getattr(r.stacks[i], k) for k in fields)

    with vm.profile("advanced_classes"):
        plain = (10, 10, 100, 50, 80, 7)
        # 32305 is unconditional. Only the defending hero gets a presence
        # check before 32331. Neither side needs to have bought a shield.
        for attacker, defender in itertools.product((0, 1), repeat=2):
            e, r = build("last")
            e.present[0], e.present[1] = attacker, defender
            with vm.draws(*[1] * (1 + defender)) as ranges:
                vm.send("BattleStage", e, r)
            assert ranges == [(0, 2)] * (1 + defender) and not any(c.scope for c in r.casts)

        # 31531 checks morale on every order with a human player, before
        # testing whether a single Ballista actually fired a shot.
        for human, unit, rank in itertools.product((0, 1), (0, 146), range(4)):
            e = records["BattleAction"](stage=13, human=human, order=7 if unit == 146 else 2)
            e.actor.unit, e.actor.count, e.actor.generation = unit, 1, 1
            e.army.plan.levels[0] = rank
            for roll in (0, 9, 10, 19, 20, 99):
                with vm.draws(*[roll] * human) as ranges:
                    sure = vm.send_one("advanced_classes", "BattleAction", e).change.morale
                assert ranges == [(0, 99)] * human
                assert sure == (human and unit==146 and roll < (0, 10, 20, 20)[rank])

        for side in (0, 1):
            a, b = 21*side, 21-21*side
            # 6562 First Aid: 2% health per rank, at least one point.
            for rank in range(1, 6):
                e, r = build("field", ("pikeman", "ballista"), values=(1, 1, 200, 1, 1, 1), skills={27: rank}, side=side)
                vm.send("BattleStage", e, r)
                assert r.stacks[a].health == 200+4*rank and r.stacks[a+1].health == r.stacks[b].health == 200
                e, r = build("field", values=(1, 1, 3, 1, 1, 1), skills={27: rank}, side=side)
                assert vm.send("BattleStage", e, r).stacks[a].health == 4
            # The specialist supplies the extra percentage at each level boundary.
            for level, bonus in ((4, 1), (5, 2), (19, 2), (20, 3), (74, 6)):
                e, r = build("field", skills={27: 5}, side=side)
                e.leaders[side].specialty, e.leaders[side].level = 27, level
                assert vm.send("BattleStage", e, r).stacks[a].health == 110+bonus
            # 7864 only the maximum damage grows.
            for path, level, high in ((1, 4, 92), (1, 5, 96), (3, 4, 88), (5, 5, 88), (2, 5, 80), (1, 3, 80)):
                e, r = build("field", side=side)
                e.leaders[side].career.path, e.leaders[side].career.level = path, level
                vm.send("BattleStage", e, r)
                assert stats(r, a) == plain[:4]+(high, 7), (path, level, stats(r, a))
            # 10092 the Ballista itself earns one damage at each eighth level.
            for unit, level in itertools.product((-1, 0, 146), (7, 8, 15, 16)):
                e, r = build("field", ("pikeman", "ballista", "archer"), side=side)
                e.specialtyUnit[side], e.leaders[side].level = unit, level
                vm.send("BattleStage", e, r)
                n = level//8 if unit == 146 else 0
                assert stats(r, a+1)[3:5] == (50+n, 80+n)
                assert stats(r, a) == stats(r, a+2) == stats(r, b) == plain
            # 16252: each of the three slows once, but not below 3.
            for speed in range(1, 9):
                e, r = build("field", values=(1, 1, 1, 1, 1, speed), side=side)
                for item in (164, 168, 169):
                    e.leaders[side].worn[item] = 1
                vm.send("BattleStage", e, r)
                assert r.stacks[b].speed == (speed if speed < 4 else max(3, speed-3)) and r.stacks[a].speed == speed
            # The Horned Ring slows ordinary units only.
            for present in (0, 1):
                e, r = build("field", other=("pikeman", "catapult", "tower"), side=side)
                e.leaders[side].worn[164] = present
                vm.send("BattleStage", e, r)
                assert [r.stacks[b+i].speed for i in range(3)] == [7-present, 7, 7]
            # 16300, 16391, 16754, 16813.
            for item, own, expected in ((162, "pikeman", (10, 10, 100, 50, 81, 7)), (167, "pikeman", (10, 10, 110, 50, 80, 7)),
                                        (103, "pikeman", (10, 10, 102, 50, 80, 7)), (103, "zombie", plain),
                                        (104, "zombie", (11, 11, 100, 50, 80, 8)), (104, "pikeman", plain),
                                        (13, "pikeman", (10, 10, 101, 50, 80, 7)), (13, "zombie", (10, 10, 102, 50, 80, 7)),
                                        (13, "devil", plain), (94, "pikeman", (10, 10, 102, 50, 80, 7)),
                                        (96, "pikeman", (10, 10, 106, 50, 80, 7)), (96, "zombie", plain)):
                e, r = build("field", (own, "ballista"), side=side)
                e.leaders[side].worn[item] = 1
                vm.send("BattleStage", e, r)
                assert stats(r, a) == expected and stats(r, a+1) == stats(r, b) == plain, (item, own, stats(r, a))
            # Each distinct health accessory contributes once.
            for count, health in enumerate((100, 102, 106, 112)):
                e, r = build("field", side=side)
                for item in range(94, 94+count):
                    e.leaders[side].worn[item] = 1
                assert stats(vm.send("BattleStage", e, r), a) == (10, 10, health, 50, 80, 7)
            # "VRy12&y10>0/y11=1/y13=1:S1": skill, mod setting and the toggle.
            for tactics, rank, toggle, turns in ((0, 0, 1, 1), (1, 0, 1, 1), (0, 3, 1, 1), (1, 3, 0, 1), (1, 3, 1, 2)):
                e, r = build("field", skills={19: rank}, side=side, tactics=tactics)
                e.toggle[side] = toggle
                e.leaders[side].worn[15] = 1
                c = vm.send("BattleStage", e, r).casts[0]
                assert (c.spell, c.turns, c.rank, c.side) == (36, turns, 3, side)
            # 14119 and 16098: the Angelic Alliance needs a human battle.
            for pieces, human in itertools.product((4, 5, 6), (0, 1)):
                e, r = build("field", side=side, human=human)
                for item in range(31, 31+pieces):
                    e.leaders[side].worn[item] = 1
                vm.send("BattleStage", e, r)
                health, speed = {4: (100, 7), 5: (105, 8), 6: (120, 9)}[pieces if human else 4]
                assert (r.stacks[a].health, r.stacks[a].speed) == (health, speed)
            # The preparation described at 14082 applies at 4827 of this battle.
            for kind, (low, high) in enumerate(((1, 4), (1, 4), (3, 7), (1, 2)), 1):
                e, r = build("field", ("pikeman", "ballista"), skills={3: 1}, side=side, human=1, shown=1)
                e.names[side].value = b"Gem"
                h = e.leaders[side]
                h.worn[52] = h.worn[53] = 1
                h.level = 30
                n = rng.randint(low, high)
                with vm.draws(kind, n) as ranges:
                    vm.send("BattleStage", e, r)
                assert ranges == [(1, 4), (low, high)]
                value = n + 30//{3: 7, 4: 20}.get(kind, 10)
                expected = list(plain)
                expected[(0, 1, 2, 5)[kind-1]] += value
                assert stats(r, a) == tuple(expected) and stats(r, a+1) == stats(r, b) == plain
                message = r.dialogs[side].text
                assert b"Gem" in message and b"+{%d}" % value in message
                e.stage = STAGES.index("visible")
                with vm.draws():
                    visible = vm.send("BattleStage", e)
                assert not any(d.text for d in visible.dialogs)
            # Each side prepares its own army. Quick combat needs no dialog.
            for shown in (0, 1):
                e, r = build("field", side=side, human=1, shown=shown)
                e.present[1-side] = 1
                for h in e.leaders:
                    h.career.skills[3] = h.level = h.worn[52] = h.worn[53] = 1
                with vm.draws(1, 4, 4, 2):
                    vm.send("BattleStage", e, r)
                assert stats(r, 0) == (14, 10, 100, 50, 80, 7)
                assert stats(r, 21) == (10, 10, 100, 50, 80, 9)
                assert all(bool(d.text) == shown for d in r.dialogs)
            e, r = build("field", side=side, human=1, shown=1)
            with vm.draws():
                vm.send("BattleStage", e, r)
            assert stats(r, a) == stats(r, b) == plain and not any(d.text for d in r.dialogs)
            # 3056, 3315: Pathfinding and Logistics in the first round.
            for logistics, path in itertools.product(range(6), range(3)):
                e, r = build("deployed", ("pikeman", "cart"), skills={0: path, 2: logistics}, side=side)
                fast = (1 if path else 0)+(1 if logistics > 3 else 0)
                assert vm.send("BattleStage", e, r).stacks[a].speed == 7+fast and r.stacks[a+1].speed == 7
                e, r = build("second", skills={0: path, 2: logistics}, side=side)
                slow = (1 if path else 0)+(1 if logistics == 4 else 0)
                assert vm.send("BattleStage", e, r).stacks[a].speed == 7-slow
            # 5705: the Grandmaster and specialist each grant a damage point.
            for hero, level, rank, expected in (
                    (1, 40, 1, (11, 11, 100, 50, 80, 7)), (1, 40, 3, (12, 12, 100, 50, 80, 8)),
                    (1, 40, 5, (14, 14, 100, 50, 81, 9)), (131, 7, 1, (12, 12, 100, 50, 80, 7)),
                    (131, 10, 1, (12, 12, 100, 50, 81, 7)), (131, 10, 5, (15, 15, 100, 50, 82, 9)),
                    (118, 9, 5, (15, 15, 100, 50, 81, 9)), (118, 10, 5, (15, 15, 100, 50, 82, 9)),
                    (131, 20, 2, (13, 13, 100, 50, 81, 9))):
                e, r = build("deployed", ("pikeman", "ballista"), skills={19: rank}, side=side)
                e.leaders[side].hero, e.leaders[side].level = hero, level
                vm.send("BattleStage", e, r)
                assert stats(r, a) == expected and stats(r, a+1) == plain, (hero, level, rank, stats(r, a))
            # 8030 a Grandmaster Warrior's Commander, 8862 the Hunter's shooters.
            e, r = build("deployed", ("captain", "pikeman"), side=side)
            e.leaders[side].career.path, e.leaders[side].career.level = 1, 5
            vm.send("BattleStage", e, r)
            assert stats(r, a) == (12, 12, 120, 60, 96, 8) and stats(r, a+1) == plain
            for stage, extra in (("deployed", 50), ("second", 0)):
                e, r = build(stage, ("archer", "pikeman", "ballista"), side=side)
                e.leaders[side].career.path, e.leaders[side].career.level = 5, 4
                vm.send("BattleStage", e, r)
                assert [r.stacks[a+i].speed for i in range(3)] == [7+extra, 7, 7]
            # 4874: a Fort, Citadel and Castle each qualify.
            for rank, fort in itertools.product(range(1, 6), range(4)):
                e, r = build("opening", ("pikeman", "archer", "ballista", "tent"), skills={10: rank}, side=side, fort=fort)
                vm.send("BattleStage", e, r)
                attack = 10+((2, 3, 4, 6, 8)[rank-1] if fort else 0)
                shot = 80+(1, 1, 2, 2, 3)[rank-1]
                life = (150, 175, 200, 250, 300)[rank-1]
                assert [stats(r, a+i) for i in range(4)] == [
                    (attack, 10, 100, 50, 80, 7), (attack, 10, 100, 50, shot, 7),
                    (attack, 10, life, 50, shot, 7), (attack, 10, life, 50, 80, 7)]
            # 6036 Artillery, 19112 the efficiency on top of it.
            for rank in range(1, 6):
                e, r = build("first", ("ballista",), skills={20: rank}, side=side)
                extra = (50, 100, 150, 250, 500)[rank-1]
                assert vm.send("BattleStage", e, r).stacks[a].health == 100+extra
                e, r = build("last", ("ballista",), skills={20: rank}, side=side)
                assert vm.send("BattleStage", e, r).stacks[a].health == 100-5*(1, 2, 2, 3, 4)[rank-1]
            # 6936 the capacity of the tent.
            for rank, upgrade in itertools.product(range(6), range(4)):
                e, r = build("first", ("pikeman", "tent", "ballista"), skills={27: rank}, side=side)
                e.plans[side].levels[7] = upgrade
                e.plans[side].levels[9] = 0
                n = 501//50+(0, 100, 250, 400, 600, 1000)[rank]
                n = (n+(0, 300, 600, 1000)[upgrade])*(100, 110, 115, 125)[upgrade]//100
                assert vm.send("BattleStage", e, r).budget[side] == n
            e, r = build("first", ("pikeman",), skills={27: 5}, side=side)
            assert not vm.send("BattleStage", e, r).budget[side]
            # 7073 what the tent taught: health by tier 1,1,2,3,4,5,7, damage 1,1,1,2,2,2,3.
            e, r = build("first", ("devil", "pikeman"), side=side)
            e.plans[side].levels[8] = 3
            for i in range(2):
                e.stacks[a+i].treated[:] = (1, 2, 3, 4, 5)
            vm.send("BattleStage", e, r)
            assert stats(r, a) == (11, 12, 121, 62, 92, 12) and stats(r, a+1) == (11, 12, 103, 54, 84, 12)
            # 8806 the war cry spares the machines.
            e, r = build("first", other=("pikeman", "tent"), side=side)
            e.names[side].value = b"Gem"
            e.leaders[side].career.path, e.leaders[side].career.level = 3, 4
            vm.send("BattleStage", e, r)
            assert r.stacks[b].health == 90 and r.stacks[b+1].health == 100 and r.stacks[a].health == 100
            assert b"10%" in r.notes[0].value
            # 8834 skips a zero result before either complete set adds five HP.
            for hp, equipped in itertools.product((1, 2, 10, 21), (False, True)):
                e, r = build("first", values=(10, 10, hp, 50, 80, 7), side=side, human=1)
                e.leaders[side].career.path, e.leaders[side].career.level = 3, 4
                e.present[1-side] = 1
                e.stacks[b].unit = 139  # Peasants
                if equipped:
                    for item in (7, 16, 100, 28, 21):
                        e.leaders[1-side].worn[item] = 1
                vm.send("BattleStage", e, r)
                assert r.stacks[b].health == max(1, hp*90//100)+5*equipped
                assert r.stacks[a].health == hp
            # 10485 Hierophant and Ogre Leader, 11993 Astral Spirit.
            for faction, unit, level, expected in ((1, "tent", 20, (10, 10, 100+300, 50, 80, 7)),
                                                   (6, "ballista", 20, (10, 10, 100+300, 53, 83, 7))):
                e, r = build("first", (unit,), side=side)
                o = e.officers[side]
                e.officerSlot[side], o.faction, o.level, o.second = 1, faction, level, 511
                o.traits[6] = 100
                vm.send("BattleStage", e, r)
                assert stats(r, a) == expected, (faction, stats(r, a))
            # 11135 replaces the half already granted by SetMonInitAfter.
            e, r = build("field", ("captain",), values=(12, 12, 100, 50, 80, 7), side=side)
            e.stacks[a].unit += 7
            e.leaders[side].primary[0], e.leaders[side].primary[1] = 5, 5
            o = e.officers[side]
            e.officerSlot[side], o.faction, o.traits[6] = 0, 7, 100
            vm.send("BattleStage", e, r)
            assert stats(r, a) == (11, 11, 100, 50, 80, 7)
            # A second passive on an Arcanist grants only that commander a quarter.
            for slot, learned in itertools.product((10, 11, 20), (0, 128)):
                e, r = build("field", ("pikeman", "ballista")+("archer",)*(slot-2)+("captain",), side=side)
                e.leaders[side].primary[:2] = 8, 12
                o = e.officers[side]
                e.officerSlot[side], o.second, o.traits[6] = slot, learned, 100
                vm.send("BattleStage", e, r)
                assert stats(r, a+slot)[:2] == ((12, 13) if learned else (10, 10))
                assert all(stats(r, i) == plain for i in range(a, a+slot)) and stats(r, b) == plain
            # 12032 tests the two original damage endpoints independently.
            for low, high, expected in ((50, 80, (45, 72)), (2, 4, (2, 3)), (4, 8, (3, 7)),
                                        (5, 8, (4, 7)), (4, 4, (3, 3)), (3, 3, (2, 3))):
                e, r = build("first", values=(10, 10, 100, low, high, 7), side=side)
                o = e.officers[side]
                e.officerSlot[side], o.faction, o.level, o.second = 1, 8, 20, 511
                o.traits[6] = 100
                vm.send("BattleStage", e, r)
                assert stats(r, b) == (10, 10, 90, *expected, 7)
            # 14592. The same complete sets bless allies and curse or poison enemies on either side.
            for items, cast in (((103, 13, 22, 25, 9, 98), (side, 41, 50)),
                                ((104, 14, 20, 26, 8, 56), (1-side, 42, 50)),
                                ((10, 15, 19, 27), (1-side, 71, 2))):
                for human, complete in itertools.product((0, 1), repeat=2):
                    e, r = build("first", side=side, human=human)
                    for item in (items if complete else items[:-1]):
                        e.leaders[side].worn[item] = 1
                    vm.send("BattleStage", e, r)
                    active = human and complete
                    assert r.sound == (b"POISON" if active and items[0] == 10 else b"")
                    spells = [(c.side, c.spell, c.turns, c.rank) for c in r.casts if c.scope]
                    assert spells == ([(*cast, 1)] if active else []), (items, human, complete)
            e, r = build("first", ("pikeman", "ballista", "catapult"), side=side, human=1)
            for item in (7, 16, 100, 28, 21):
                e.leaders[side].worn[item] = 1
            vm.send("BattleStage", e, r)
            assert stats(r, a) == (10, 10, 105, 51, 81, 7)
            assert stats(r, a+1) == stats(r, a+2) == plain
            # 14652. Select the slowest eligible ally by current speed, then slot order.
            for _ in range(cases):
                names = [rng.choice(("pikeman", "zombie", "ballista", "tent", "cart", "catapult", "tower"))
                         for _ in range(rng.randint(1, 11))]
                e, r = build("first", names, side=side, human=1)
                for item in (97, 69, 99):
                    e.leaders[side].worn[item] = 1
                speeds = {i: rng.randrange(1, 9) for i in range(a, a+len(names))}
                for i, n in speeds.items():
                    e.stacks[i].speed = r.stacks[i].speed = n
                    if rng.randrange(5) == 0:
                        e.stacks[i].count = 0
                eligible = [i for i in speeds if names[i-a] in ("pikeman", "zombie") and
                            e.stacks[i].count and speeds[i] > 1]
                chosen = min(eligible, key=lambda i: (speeds[i], i), default=None)
                vm.send("BattleStage", e, r)
                assert stats(r, b) == plain
                assert all(r.stacks[i].speed == speed+(5 if i == chosen else 0) for i, speed in speeds.items())
            for names, speeds, expected in ((("pikeman", "tent", "archer", "zombie"), (7, 2, 4, 4), (7, 2, 9, 4)),
                                            (("catapult", "tent", "archer"), (2, 3, 1), (2, 3, 1))):
                e, r = build("first", names, side=side, human=1)
                for item in (97, 69, 99):
                    e.leaders[side].worn[item] = 1
                for i, speed in enumerate(speeds, a):
                    e.stacks[i].speed = r.stacks[i].speed = speed
                vm.send("BattleStage", e, r)
                assert tuple(r.stacks[a+i].speed for i in range(len(names))) == expected
                assert stats(r, b) == plain
            # 19629: the Crest of Valor lifts the henchman.
            for present in (0, 1):
                e, r = build("last", side=side)
                e.leaders[side].worn[50] = present
                e.stacks[a].hex = 20+10*side
                assert stats(vm.send("BattleStage", e, r), a) == ((11, 11, 115, 57, 92, 8) if present else plain)
            # 31477 Fortification, 32085 Enhanced Arrows, 32178 the Life Aura.
            for rank in (1, 2, 3):
                machines = ("catapult", "ballista", "tent", "cart")
                names = ["pikeman"]*21
                names[1] = "tower"
                slots = (0, 10, 11, 20)
                for slot, unit in zip(slots, machines):
                    names[slot] = unit
                e, r = build("last", names, side=side)
                e.plans[side].levels[9] = rank
                power = 95+(0, 10, 0)[rank-1]
                vm.send("BattleStage", e, r)
                expected = (10, 10+(5, 10, 20)[rank-1], power+(250, 500, 1000)[rank-1])
                for i in range(21):
                    assert stats(r, a+i)[:3] == (expected if i in slots else plain[:3])
                for cart in (0, 1):
                    e, r = build("last", ("pikeman", "archer", "ballista", "tent", "catapult", "cart", "tower"), side=side)
                    e.plans[side].levels[5] = rank
                    e.leaders[side].worn[5] = cart
                    vm.send("BattleStage", e, r)
                    low = 53 if rank == 3 and cart else 50
                    assert [stats(r, a+i)[3:5] for i in range(7)] == [(low, 80+rank*cart)]*3+[(50, 80)]*4
                e, r = build("last", ("pikeman", "zombie"), side=side)
                e.plans[side].levels[20] = rank
                e.leaders[side].worn[6] = 1
                vm.send("BattleStage", e, r)
                assert (r.stacks[a].health, r.stacks[a+1].health) == ((105, 110, 115)[rank-1], 100)
                for pick in range(3):
                    e, r = build("last", ("pikeman", "ballista"), side=side)
                    e.plans[side].levels[21] = rank
                    picks = [(pick + 1) % 3, pick] if side else [pick]
                    with vm.draws(*picks) as ranges:
                        vm.send("BattleStage", e, r)
                    assert ranges == [(0, 2)] * len(picks)
                    got = [(c.scope, c.side, c.spell, c.turns, c.effect) for c in r.casts if c.scope]
                    full = [(1, side, i, 99, 33 if i == 29 else 66) for i in (27, 28, 29)]
                    pair = full[:pick]+full[pick+1:]
                    assert got == ([full[pick]] if rank == 1 else pair if rank == 2 else
                                   full+[(2, *row[1:3], 1, row[4]) for row in full])
            # 32489: one point for each 25% efficiency, for each hex it touches.
            e, r = build("last", ("ballista", "pikeman"), side=side)
            e.plans[side].levels[23] = 3
            e.beside[18*side+6] = e.beside[18*side+8] = a+1
            vm.send("BattleStage", e, r)
            assert stats(r, a+1)[:2] == (10, 10)
            assert [(i, aura.bonus, aura.glow) for i, aura in enumerate(r.auras) if aura.bonus or aura.glow] == [
                (18*side+6, 4, 20), (18*side+8, 4, 20)]


def battle_luck(vm, ref, rng, cases):
    # ACM_Calc_Luck_Damage_Chance in "advanced classes skills.erm".
    with vm.profile("advanced_classes"):
        for luck, rank, pieces, special in itertools.product(range(-8, 31), range(6), (0, 3, 4), (0, 1)):
            e = records["BattleEstimate"](luck=luck)
            e.hit.step = 8
            side = special
            source = e.hit.impact.source
            source.stack.side, source.name = side, b"Angels"
            h = e.hit.teams[side]
            h.leader.level = level = rng.randrange(1, 80)
            h.leader.specialty = 9 if special else -1
            h.career.skills[9] = rank
            for slot, item in enumerate((45, 46, 47, 48)[:pieces]):
                h.leader.worn[slot] = item
            r = vm.send("BattleEstimate", e)
            key = "AC_Misc.Goodluck" if luck > 0 else "AC_Misc.Badluck"
            assert r.help == (ref.say(key, name="Angels") if luck else b"")
            chance = (0, 4, 7, 10, 12, 15)[min(5, abs(luck))]
            if pieces == 4 and luck > 5:
                chance = min(luck, 15) + 10
            damage = 150 + max(0, luck - 5) * 10 + (0, 10, 15, 20, 25, 30)[rank] + special * (10 + level)
            assert (r.chance, r.damage) == (chance, damage), (luck, rank, pieces, r.chance, r.damage)
        view = records["HeroSheet"](view=6, hero=b"Gem")
        for topic in (1, 2, 3, 4):
            view.detail = records["HeroDetail"](topic=topic, name=b"Gem", amount=3)
            h = view.detail.leader
            h.career.skills[4] = 1
            h.career.path, h.career.level = 4, 5
            assert vm.send("HeroSheet", view, pages=1).detail.text
        view.detail.topic = 1
        for amount, picture in ((-3, 13), (0, 12), (3, 11)):
            view.detail.amount = amount
            assert vm.send("HeroSheet", view, pages=1).detail.picture == picture
        # The hero window counts every worn copy, the set threshold once.
        view.detail.amount, view.detail.grail = 0, True
        h.career.skills[9], h.level, h.specialty = 3, 20, 9
        h.worn[108] = True
        for item, copies in zip((45, 46, 47, 48), (2, 1, 1, 1)):
            view.career.equipped[item] = copies
            h.worn[item] = True
        note = vm.send("HeroSheet", view, pages=1).detail
        assert note.picture == 11 and b"Luck +13" in note.text and b"23%" in note.text and b"280%" in note.text
        for side in range(2):
            e = records["BattleEstimate"]()
            e.hit.step, e.hit.base = 9, 49
            e.hit.teams[side].name, e.hit.teams[1-side].name = b"Gem", b"Adela"
            e.hit.teams[side].efficiency = 125
            e.artillery.side, e.artillery.bonus, e.artillery.multiplier = side, 6, 3
            for hp, expected in ((1, 0), (12, 11), (1000, 206)):
                e.hit.impact.target.hp = hp
                r = vm.send("BattleEstimate", e)
                assert r.damage == expected and b"Gem" in r.help and str(expected).encode() in r.help
            e.artillery.blocked = 1
            r = vm.send("BattleEstimate", e)
            assert not r.damage and b"Emblem of Cognizance" in r.help and b"Adela" in r.help


def battle_spoils(vm, ref, rng, cases):
    def award(e, step, gems=0, gold=0):
        battle = records["BattleReward"](stage=1, step=step, human=True, recipient=e)
        battle.wallet.resources[5:7] = gems, gold
        return vm.send_one("advanced_classes", "BattleReward", battle).field

    script, = [p for p in ref.sources("advanced_classes") if p.name == "advanced classes skills.erm"]
    source = script.read_bytes().decode("latin1")
    # Read the active Tent_Capacity_Upgrade modifiers, not the displayed
    # percentages from war_machines_upgrades.json.
    line, = [s for s in source.splitlines() if s.startswith("!!SN:W^Tent_Capacity_Upgrade_%X1^")
             and "!!VRx2" in s]
    effects = [0] + [int(n) for n in re.findall(r"!!VRx2&y10=\d:\+(\d+);", line)]
    assert len(effects) == 4
    with vm.profile("advanced_classes"):
        # A Basic award of two or three is a result, never a new skill rank.
        for level in (10, 20):
            e = records["BattleRecipient"](atTurn=True, retained=True, name=b"Gem")
            e.leader.level, e.leader.career.skills[13] = level, 1
            with vm.draws(1, 100) as drawings:
                r = award(e, 1)
            assert drawings == [(0, 9), (0, 100)] and (r.item, r.amount) == (1, 1 + level//10)
        for rank, draw, mithril in itertools.product(range(1, 6), range(10), (0, 1)):
            e = records["BattleRecipient"](atTurn=True, retained=True, mithril=mithril, name=b"Gem")
            e.leader.level = rng.randrange(1, 100)
            e.leader.career.skills[13] = rank
            for _ in range(8):
                ore = rng.choice((0, 3, 4, 100))
                more = {(6, 1): 300, (6, 2): 400, (6, 3): 250, (0, 2): 1, (0, 3): 2}
                kind = 7 if draw < 8 and mithril and ore < 4 else 6 if draw == 7 else draw
                values, ranges, step = [draw], [(0, 9)], min(rank, 3)
                bonus = e.leader.level // 10 + (0, 0, 1, 2, 3)[rank - 1]
                if draw < 8:
                    values.append(ore)
                    ranges.append((0, 100))
                amount = 1
                if kind < 7:
                    span = more.get((6 if kind == 6 else 0, step))
                    if span:
                        values.append(rng.randint(0, span))
                        ranges.append((0, span))
                    if kind == 6:
                        amount = 250 * bonus + values[-1]
                    else:
                        amount = (1, 1 + values[-1], values[-1])[step-1] + bonus
                with vm.draws(*values, above=True) as drawings:
                    result = award(e, 1)
                assert [(0, high-low) for low, high in drawings] == ranges, (rank, draw, drawings, ranges)
                if draw >= 8:
                    assert result.item == -1 and not result.text
                    continue
                assert (result.item, result.amount) == (kind, amount)
                assert b"Gem finds" in result.text

        # Each pass rounds on its own and looks from its own random slot.
        for _ in range(cases):
            e = records["BattleRecipient"](atTurn=True, retained=True, name=b"Gem")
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
            tents = len(passes)
            if h.career.path == 6:
                passes.append(3 + max(0, rank - 3))
            rolls = [n for _ in passes for n in (rng.randrange(36), rng.randrange(7))]
            with vm.draws(*rolls, above=True) as drawings:
                r = award(e, 2)
            assert [(0, high-low) for low, high in drawings] == [(0, 35), (0, 6)]*len(passes)
            left = e.lost[slot]
            for index, skill in enumerate(passes):
                factor = 1 + h.worn[5] + skill + (h.specialty == 27)
                pool = (5 + rolls[2 * index] + h.level * 2) * factor * rate // 100
                n = min(left, (pool * (2 if capacity == 3 else 1)) // hp)
                left -= n
                assert r.healed[index] == n and r.slot[index] == (slot if n else -1)
                note = r.notes[index].value
                if not n:
                    assert not note
                elif index >= tents:
                    assert b"Natural Healer" in note and b"Druid-ability" in note
                else:
                    assert (b"revive a creature" if n == 1 else b"revive %d creatures" % n) in note
            assert not any(r.healed[len(passes):])
        e = records["BattleRecipient"](atTurn=True, retained=True)
        e.leader.career.path = 6
        e.leader.level = 5
        for slot, hp, survivors in ((6, 300, 1), (0, 5, 0), (1, 10, 4), (2, 10, 5)):
            e.troops[slot].count = survivors
            e.lost[slot] = 4
            e.vitality[slot] = hp
        with vm.draws(5, 6):
            r = award(e, 2)
        assert (list(r.slot), list(r.healed)) == ([1, -1, -1], [4, 0, 0])

    # Diplomacy: OnAfterBattleUniversal at line 3940.
    for mode in (0, 256):
        with vm.profile(f"advanced_classes {mode}"):
            # The full set adds one ring bonus.
            e = records["BattleRecipient"](atTurn=True, retained=True)
            e.leader.career.skills[4] = 1
            e.leader.worn[66:69] = [1, 1, 1]
            e.troops[0].unit, e.troops[0].count, e.troops[0].price = 13, 100, 100
            e.crowd[0] = 20
            e.names[0].value = b"Angels"
            chance, extra, factor = 40, 8, 70
            with vm.draws(chance + 1):
                assert award(e, 0).recruit == -1
            with vm.draws(chance, 0, extra):
                r = award(e, 0)
            assert (r.recruit, r.count) == (0, 2 + extra)
            assert r.cost[6] == r.count * (250 if mode else 200) * factor // 100
            notice = records["HeroSheet"](view=6, detail=records["HeroDetail"](topic=3, leader=e.leader))
            shown = 175 if mode else 140
            assert b"{%d%%}" % shown in vm.send("HeroSheet", notice, pages=1).detail.text
            assert r.cost[6] == shown * r.count

            e.troops[0].level, e.troops[0].count = 4, 2
            e.materials[0].units[2], e.materials[0].units[5] = 9, 2
            with vm.draws(0, 0, 0, 4) as drawings:
                r = award(e, 0)
            assert drawings == [(0, 100), (0, 6), (0, 8), (2, 4)]
            assert (r.count, r.cost[5], r.cost[6]) == (4, 5, 700 if mode else 560)
            for gems, gold in ((5, r.cost[6]+1), (6, r.cost[6]), (6, r.cost[6]+1)):
                with vm.draws(0, 0, 0, 4):
                    offer = award(e, 0, gems, gold)
                denied = gems == 5 or gold == r.cost[6]
                assert (offer.denied, offer.compensation) == (denied, 1500 if denied else 0)

            for _ in range(cases * 4):
                e = records["BattleRecipient"](atTurn=True, retained=True)
                h = e.leader
                rank = h.career.skills[4] = rng.randrange(1, 6)
                h.level = rng.randint(1, 70)
                h.specialty = rng.choice((-1, 4))
                h.worn[66:69] = [rng.randrange(2) for _ in range(3)]
                full = all(h.worn[66:69])
                chance = (20, 24, 28, 32, 35)[rank - 1] + 10 * (h.worn[67] + full)
                factor = 100 - 15 * (h.worn[66] + full)
                extra = 4 + 2 * h.worn[68] + 2 * full
                if h.specialty == 4:
                    chance += 1 + h.level // 4
                    factor -= 1 + h.level // 2
                    extra += 1 + h.level // 10
                for i, t in enumerate(e.troops):
                    t.unit, t.count, t.price = rng.choice((-1, 13)), rng.choice((0, 1, 2, 100, 90000)), rng.randint(1, 8000)
                    t.level = rng.randrange(7)
                    e.crowd[i] = rng.choice((0, 20))
                    e.materials[i].units[5] = rng.randrange(5)
                    e.names[i].value = b"Angels"
                fits = [t.unit >= 0 and t.count >= 2 and crowd > 0 for t, crowd in zip(e.troops, e.crowd)]
                rolls = [(rng.choice((0, chance, chance + 1)), 0, 100)]
                slot = None
                if rolls[0][0] <= chance:
                    # Line 3967: the hundredth draw ends the search, also when it hits.
                    while slot is None and len(rolls) < 101:
                        rolls.append((rng.randrange(7), 0, 6))
                        if fits[rolls[-1][0]] and len(rolls) < 101:
                            slot = rolls[-1][0]
                if slot is not None:
                    t = e.troops[slot]
                    rolls.append((rng.randint(0, extra), 0, extra))
                    count = max(1, min(1000, t.count * (2 + rolls[-1][0]) // 100))
                    for tier, least, low, high in ((4, 1, 2, 4), (3, 2, 3, 6), (1, 5, 5, 10)):
                        if t.level <= tier and count <= least:
                            count = rng.randint(low, high)
                            rolls.append((count, low, high))
                with vm.draws(*[one[0] for one in rolls]) as drawings:
                    r = award(e, 0)
                assert drawings == [one[1:] for one in rolls], (drawings, rolls)
                if slot is None:
                    assert r.recruit == -1 and not any(r.cost)
                    continue
                assert r.recruit == slot and r.compensation == 1500
                assert b"Angels" in r.offer and b"Angels" in r.insult
                gold = t.price * count * (250 if mode else 200) // 100 * factor // 100
                gems = e.materials[slot].units[5] * count * factor // 100
                assert r.count == count
                assert list(r.cost) == [0] * 5 + [gems, max(1, gold)], (list(r.cost), gems, gold)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("package", type=Path)
    parser.add_argument("release", type=Path)
    parser.add_argument("--seed", type=int, default=2306)
    parser.add_argument("--cases", type=int, default=256)
    parser.add_argument("--only", nargs="+", metavar="GROUP", help="Run these groups of rules")
    parser.add_argument("--jobs", type=int, default=int(os.environ.get("ERA_JOBS", os.cpu_count())))
    parser.add_argument("--verbose", action="store_true", help="Events and time of every group")
    parser.add_argument("--coverage", type=Path, help="Write per-handler evidence to this TSV")
    parser.add_argument("--engine-log", type=Path, help="Include the native integration trace")
    parser.add_argument("--play-dir", type=Path, help="Include traces from a run of play.py")
    parser.add_argument("--oracle-dir", type=Path, help="Include matching ERA_ORACLE_TRACE_DIR replay traces")
    args = parser.parse_args()
    if (args.engine_log or args.play_dir or args.oracle_dir) and not args.coverage:
        parser.error("--engine-log, --play-dir and --oracle-dir require --coverage")
    if not __debug__ or args.cases < 1:
        parser.error("run with assertions enabled and a positive case count")
    exercise(args)


# Every group of checks. Its arguments are the names among: vm, ref, rng, cases, records.
GROUPS = [
    standalone_windows, screen_controls, landmark_labels, option_interactions,
    scenarios, awards, saving, limits, creature_rules, combat, alliances, hero_windows, map_rules,
    interactions, strikes, magic, training, movement, equipment, economy, cities, monsters, hero_meetings,
    stack_actions, sites, new_factions, random_rules, dragon_towns, bank, stack_experience, remagic,
    third_class, rebirth, bounties, achievements, night, input_rules, map_hints, framework, tobyn,
    training_and_magic, landmarks, commerce, preparation, shooting, mapped_spells, calendar, diplomacy,
    curses, chests.chests, party, actions, commanders, gear, henchmen, guarded_sites, surveys, workshops,
    caves, scroll_texts, mithril, neutral_city, faction_balance, monster_perks, hero_specialization,
    war_machines, guilds_and_cards, garrisons, investments, espionage, sorcery, practice, skill_week,
    field_skills, skill_text, charter, map_options, neutral_units, conversions, world_changes,
    cheat_controls, trainer_controls, formations, advanced.officers, advanced.engineering, advanced.ensembles, exploration,
    spell_practice, specialists, magic_weeks, school_effects, blows, career_visits, difficulty.difficulty_windows, difficulty_turns, guard_growth,
    difficulty_encounters, guard_battles, gem_controls, gem_objects, spell_research, town_commands,
    gem_shortcuts, festivals, artifact_work, gem_repairs, choices, computer_draft, studies,
    equipment_visits, map_rewards, dragon_cliffs, guard_options, interactive_rules,
    battle_luck, battle_stage, battle_spoils, event_cases.descriptions, event_cases.landmarks_and_factions,
    event_cases.creature_tables, event_cases.initial_options, event_cases.mixed_rosters,
    event_cases.stack_abilities, event_cases.weekly_and_map_rules, event_cases.ai_economy,
    event_cases.class_progression,
    officer_dialogs, option_dialogs, mastery_reactions, visit_messages,
    fix_economy,
    fix_mastery,
    fix_workshop,
    fix_skills,
    fix_strikes,
    fix_casting,
    fix_neutral,
    fix_espionage,
    fix_visits,
    fix_commanders,
    pregame,
    fix_ranks,
]
# These run with the profile of the first tests, the others open their own.
CORE = (scenarios, awards, saving)


def exercise(args, before_event=None):
    ref = Reference(args.release)
    if args.only:
        unknown = set(args.only) - {test.__name__ for test in GROUPS}
        if unknown:
            sys.exit(f"no such group: {' '.join(sorted(unknown))}")
    tests = [test for test in GROUPS if not args.only or test.__name__ in args.only]
    observed = args.coverage is not None

    def run(index):
        test = tests[index]
        name = test.__name__
        observations = set() if observed else None
        started = time.monotonic()
        with tempfile.TemporaryDirectory() as work:
            vm = Engine(args.runtime, args.package, Path(work), observations, before_event)
            values = dict(vm=vm, ref=ref, records=records, every=records, cases=args.cases,
                          rng=random.Random(f"{args.seed} {name}"))
            failure = None
            try:
                inputs = [values[key] for key, one in inspect.signature(test).parameters.items()
                          if one.default is one.empty]
                if test in CORE:
                    with vm.profile(*(ROOT / "tests/core.cfg").read_text().splitlines()):
                        test(*inputs)
                else:
                    test(*inputs)
            except Exception:
                failure = traceback.format_exc()
        return name, vm.calls, observations, failure, time.monotonic() - started

    print(f"Reference verified for {len(ref.files)} files, seed {args.seed}")
    # A process for each group: they share nothing, and one that crashes the
    # runtime takes no other with it. What watches the events needs them here.
    jobs = 1 if before_event else args.jobs
    calls, observations, failed = 0, set(), []
    for result in map(run, range(len(tests))) if jobs == 1 else side_by_side(run, len(tests), jobs):
        name, count, seen, failure, seconds = result
        calls += count
        observations |= seen or set()
        if failure:
            failed.append(name)
            print(f"FAIL {name}\n{failure}")
        if args.verbose:
            print(f"{'FAIL' if failure else 'ok':4} {name:24} {count:8} events {seconds:6.1f} s")
    if failed:
        sys.exit(f"{len(failed)} of {len(tests)} groups failed: {' '.join(failed)}")
    print(f"{calls} event comparisons in {len(tests)} groups passed")
    if observed:
        with tempfile.TemporaryDirectory() as work:
            handlers.report(Engine(args.runtime, args.package, Path(work)), args.coverage, observations,
                            args.engine_log, args.play_dir, args.oracle_dir)


def side_by_side(run, count, jobs):
    """The results of run(0) to run(count - 1) in this order, each from a process of its own."""
    waiting, running, done, given = list(range(count)), {}, {}, 0
    while given < count:
        while waiting and len(running) < jobs:
            index = waiting.pop(0)
            reader, writer = os.pipe()
            child = os.fork()
            if not child:
                os.close(reader)
                with os.fdopen(writer, "wb") as pipe:
                    pickle.dump(run(index), pipe)
                os._exit(0)
            os.close(writer)
            running[reader] = index, child, bytearray()
        for reader in select.select(list(running), [], [])[0]:
            index, child, data = running[reader]
            part = os.read(reader, 1 << 20)
            if part:
                data += part
                continue
            os.close(reader)
            del running[reader]
            _, status = os.waitpid(child, 0)
            done[index] = pickle.loads(data) if not status else (
                GROUPS[index].__name__, 0, None, f"the process ended with {os.waitstatus_to_exitcode(status)}\n", 0)
        while given in done:
            yield done.pop(given)
            given += 1


if __name__ == "__main__":
    main()
