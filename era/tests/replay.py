"""Replay stored ERM results against a compiled Luau pack, with no game or VM installation."""
import argparse
from collections import Counter
import itertools
from pathlib import Path
import tempfile
import time

from properties import Engine, records
from reference.suite import ERA, FIXTURE, GROUPS, read


def observe(vm, name, args):
    if name == "start":
        player, = args
        e = records["NewGame"]()
        e.players[player].occupied = 1
        e.players[player].human = 1
        bonus = vm.send("NewGame", e).bonuses[player]
        return tuple(getattr(bonus, key) for key in GROUPS[name].outputs.split())
    if name == "rank":
        fight, = args
        e = records["Achievement"](kind=6, human=1, progress=fight)
        return vm.send("Achievement", e).rank,
    if name == "effect":
        kind, rank = args
        # The ERM helper receives a rank, Luau receives a hero's progress.
        # Set the progress to a rank boundary and check the rank we set.
        interval = (3, 5, 1, 3, 3, 2, 20000, 20000, 20000, 1, 1, 1, 2, 2, 3)[kind]
        progress = interval * (2**(rank-1) if interval == 20000 and rank else rank)
        e = records["Achievement"](kind=kind, human=1, progress=progress)
        r = vm.send("Achievement", e)
        if r.rank != rank:
            raise ValueError(f"could not select rank {rank} for achievement {kind}, got {r.rank}")
        return r.effect,
    if name == "specialty":
        skill, = args
        e = records["Specialist"](ability=0, subject=skill, level=1)
        r = vm.send("Specialist", e, opening=-1, spell=-1)
        return r.opening, (-1 if r.opening < 0 else 1 - r.hostile)
    if name == "resource":
        level, mastery, resource = args
        unit = 100 if resource == 6 else 1  # a map gold pile stores hundreds
        e = records["EnrichPickup"](level, mastery, resource, 5 * unit)
        extra = vm.send("EnrichPickup", e).extra
        if extra % unit:
            raise ValueError(f"bonus {extra} cannot be represented in map units")
        return extra // unit,
    if name == "mysticism":
        mastery, mana = args
        r = vm.send("SkillClash", records["SkillClash"](mastery, mana))
        return mana - r.sealed,
    if name == "creature":
        unit, level, tier, attack, defense = args
        # 100 hit points makes the HP delta directly comparable to a percent.
        e = records["CreatureSpecialty"](level, unit, False, tier, attack, defense, 100)
        r = vm.send("CreatureSpecialty", e)
        if not r.replace:
            raise ValueError("creature specialty was skipped")
        return r.attack, r.defense, r.damage, r.health
    if name == "movement":
        cost, = args
        e = records["Plunder"](object=5, cost=cost, month=1, treasure=1)
        e.career.path, e.career.level = 4, 4
        outcomes = set()
        for e.chance in range(101):
            r = vm.send("Plunder", e, cost=cost)
            if r.extra or r.gold:
                raise ValueError("unexpected extra reward for artifact")
            outcomes.add(r.cost)
        return tuple(sorted(outcomes))
    if name == "magic":
        eagle, power, ballistics = args
        e = records["BattleTraining"]()
        h = e.leader
        h.level, h.primary[2] = 1, power
        h.career.skills[11], h.career.skills[10] = eagle, ballistics
        low = vm.send("BattleTraining", e).bolt
        e.roll[3] = 49
        return low, vm.send("BattleTraining", e).bolt
    if name == "artillery":
        hero, level, artillery, ballistics, upgrade, attack, ability, subject = args
        e = records["BattleTraining"]()
        h = e.leader
        h.hero, h.level, h.primary[0] = hero, level, attack
        h.worn[4] = 1
        h.specialty = subject if ability == 0 else -1
        h.spellSpecialty = subject if ability == 3 else -1
        h.career.skills[20], h.career.skills[10] = artillery, ballistics
        e.plan.levels[1] = upgrade
        e.specialtyKind, e.specialtySubject = ability, subject
        r = vm.send("BattleTraining", e)
        return r.machines.efficiency, r.shots, r.volleyMin, r.volleyMax
    if name == "eagle":
        wisdom, eagle = args
        # Probe each level in isolation. The choices must form a prefix.
        allowed = []
        for level in range(1, 6):
            e = records["Lesson"](eagle=eagle, wisdom=wisdom, book=1, vacant=1)
            e.level[15] = level
            r = vm.send("Lesson", e, first=-1, second=-1)
            if (r.first, r.second) == (15, 15):
                allowed.append(level)
            elif (r.first, r.second) != (-1, -1):
                raise ValueError("unexpected Eagle Eye choice")
        if allowed != list(range(1, len(allowed)+1)):
            raise ValueError(f"non-contiguous Eagle Eye levels: {allowed}")
        return len(allowed),
    if name == "scroll":
        spell, flags, karma = args
        r = vm.send("Scroll", records["Scroll"](spell, flags, karma))
        if bool(r.target) != bool(r.description):
            raise ValueError("scroll target disagrees with its description")
        # ERA returns -1 for spells with special targeting (e.g. Teleport).
        return int(bool(r.target)), {1: 1, 2: 0}.get(r.target, -1)
    if name == "investment":
        town, mithril, *costs = args
        e = records["TownExpansion"](town=town, slot=-1, built=1, mithril=mithril)
        for index, cost in zip((1, 3, 4, 5), costs):
            e.price[index] = cost
        r = vm.send("TownExpansion", e)
        resource, = (i for i in (1, 3, 4, 5, 7) if r.cost[i])
        return resource,
    if name == "companion":
        unit, level, day, earned, fight, ai, attack, defense, low, high, health, speed = args
        npc = records["Henchman"](unit=unit, status=2, experience=earned, banner=-1)
        settings = vm.send("HenchRules").settings
        e = records["HenchStats"](settings=settings, npc=npc, day=day, level=level,
                                 fight=fight, ai=ai, attack=attack, defense=defense, speed=speed,
                                 low=low, high=high, health=health, human=1)
        r = vm.send("HenchStats", e, guard=-1)
        return r.requirement, r.experience, r.level, r.attack, r.defense, r.low, r.high, r.health, r.speed
    if name == "eligibility":
        count, other, reserve = args
        npc = records["Henchman"](unit=-1, banner=-1)
        e = records["HenchSelect"](settings=vm.send("HenchRules").settings, npc=npc, human=1, slot=-1)
        for troop in e.troops:
            troop.unit = -1
        if count:
            e.troops[0].unit, e.troops[0].count = 0, count
        if reserve:
            e.troops[6].unit, e.troops[6].count = other, reserve
        r = vm.send("HenchSelect", e, npc=npc, remove=-1, give=-1)
        return int(any(r.slots)),
    if name == "living":
        seed, x, y, z, turn, actor, hero, scrolls = args
        e = records["LivingScrolls"](seed=seed, x=x, y=y, z=z, round=turn, actor=actor,
                                     hero=hero, scrolls=scrolls, roll=1)
        chance = vm.send("LivingScrolls", e).chance
        # The second observation isolates an action that passed its roll.
        e.phase, e.chance, e.stacks = 1, 100, 2
        action = vm.send("LivingScrolls", e)
        if not action.cast:
            raise ValueError("living scroll failed its guaranteed cast")
        return chance, action.index
    if name == "hex":
        seed, x, y, z, turn, hero, chance, size = args
        e = records["LivingScrolls"](seed=seed, x=x, y=y, z=z, round=turn, hero=hero,
                                     scrolls=1, chance=chance, phase=2, roll=1, targets=size)
        return vm.send("LivingScrolls", e, target=-1).target,
    if name == "earthquake":
        actor, hero, turn, *spells = args
        e = records["LivingScrolls"](seed=23, x=6, y=6, z=0, round=turn, actor=actor, hero=hero,
                                     scrolls=5, chance=100, phase=1, roll=1, stacks=2)
        e.spells[:] = spells
        action = vm.send("LivingScrolls", e)
        if not action.cast:
            raise ValueError("missing scroll selection")
        return spells[action.index],
    if name == "placement":
        _, obj, subtype, site, _ = args
        e = records["Placement"](object=obj, subtype=subtype, traps=1)
        if site:
            e.available[site] = 1
        passed = 0
        for e.roll in range(100):
            r = vm.send("Placement", e)
            if r.landmark or r.chest:
                if passed != e.roll or (r.landmark, r.chest) != (site, int(not site)):
                    raise ValueError(f"wrong placement at {e.roll}")
                passed += 1
        return passed,
    if name == "troop":
        unit, level, tier, health = args
        e = records["Specialist"](ability=1, subject=unit, level=level, tier=tier, hp=health)
        r = vm.send("Specialist", e, opening=-1, spell=-1)
        return r.damage, r.hp
    if name == "automatic":
        original, level, flags, cast_level, cast_flags = args
        e = records["Specialist"](ability=3, subject=original, level=1, spellLevel=level,
                                  damage=bool(flags & 512), anyHex=bool(flags & 128))
        cast = vm.send("Specialist", e, opening=-1, spell=-1).spell
        if cast < 0:
            return cast, 0
        # The second step uses the spell traits read from the reference table.
        event = records["AutomaticSpell"](original, cast, cast_level, bool(cast_flags & 512))
        return cast, vm.send("AutomaticSpell", event).interval
    if name == "counter":
        rank, items = args
        e = records["CounterSpell"](rank, bool(items & 1), bool(items & 2), bool(items & 4))
        chance = 0
        for roll in range(100):
            e.roll = roll
            if vm.send("CounterSpell", e).cancel:
                if e.roll != chance:
                    raise ValueError(f"non-contiguous counterspell chance at {e.roll}")
                chance += 1
        return chance,
    if name == "study":
        spell, wisdom, scholar, known, level, banned = args
        # The engine filters known and disabled spells before calling the script.
        e = records["Lesson"](weekly=True, wisdom=wisdom, scholar=scholar, book=True)
        if not (known or banned):
            e.level[spell] = level
        e.draw[0] = 99
        r = vm.send("Lesson", e, first=-1, second=-1)
        if (r.first, r.second) not in ((-1, -1), (spell, spell)) or r.retire:
            raise ValueError("unexpected weekly Scholar choice")
        return int(r.first == spell),
    if name == "aid":
        unit, level, rank, ammo, roll, losses, health = args
        e = records["FieldRescue"](rank, level, ammo, roll=roll, first=6)
        slot = unit % 7
        e.losses[slot], e.health[slot] = losses, health
        r = vm.send("FieldRescue", e, slot=-1)
        if r.slot != (slot if r.count else -1):
            raise ValueError(f"unexpected revival in slot {r.slot}")
        return r.count,
    if name == "week":
        unit, *stats, fight, danger = args
        e = records["WeekEffect"](kind=1, subtype=unit, width=36, week=1, danger=fight>=danger)
        e.stats[:] = stats
        r = vm.send("WeekEffect", e)
        return (*[value + bonus for value, bonus in zip(stats, r.extra)], int(bool(r.placements)))
    raise ValueError(name)


PROFILES = {
    "start": "wog_first_money",
    "rank": "es_achievements",
    "effect": "es_achievements",
    "specialty": "wog_specialization",
    "resource": "wog_sorcery",
    "mysticism": "wog_mysticism_ii",
    "creature": "advanced_classes",
    "movement": "advanced_classes",
    "magic": "advanced_classes",
    "artillery": "advanced_classes",
    "eagle": "wog_eagle_eye_i",
    "scroll": "wog_living_scrolls",
    "investment": "wog_castle_upgrading",
    "companion": "wog_henchmen",
    "eligibility": "wog_henchmen",
    "living": "wog_living_scrolls",
    "troop": "wog_specialization",
    "automatic": "wog_specialization",
    "counter": "wog_eagle_eye_ii",
    "study": "wog_scholar",
    "aid": "wog_first_aid",
    "week": "wog_week_of_monsters",
    "hex": "wog_living_scrolls",
    "earthquake": "wog_living_scrolls",
    "placement": "wogify",
}


def replay(vm, rows, focus, wog=False):
    failed = Counter()
    tested = Counter()
    preset = (ERA / "tests/wog.cfg").read_text(encoding="ascii").splitlines() if wog else []
    settings = {name: int(setting) for name, setting in map(str.split, preset)}

    def profile(row):
        name, args, _ = row
        module = PROFILES[name]
        if focus and name not in focus:
            return ()
        if wog:
            if module not in settings or (name == "placement" and args[0] != settings[module]):
                return ()
            return tuple(preset)
        return (f"{module} {args[0]}" if name == "placement" else module,)

    for modules, group in itertools.groupby(rows, key=profile):
        if not modules:
            continue
        with vm.profile(*modules):
            for name, args, want in group:
                tested[name] += 1
                try:
                    actual = observe(vm, name, args)
                except (AssertionError, ValueError) as error:
                    actual = str(error)
                if actual != want:
                    failed[name] += 1
                    if failed[name] <= 3:
                        fields = GROUPS[name].inputs.split() + GROUPS[name].state.split()
                        context = " ".join(f"{key}={value}" for key, value in zip(fields, args))
                        print(f"{name} {context}  ERM {want}  port {actual}")
    for name, total in tested.items():
        print(f"  {name:<12} {total-failed[name]:4d}/{total}")
    missing = set(focus or ()) - tested.keys()
    if missing:
        raise ValueError(f"no applicable cases for {', '.join(sorted(missing))}")
    if not tested:
        raise RuntimeError("empty reference suite")
    return sum(tested.values()), sum(failed.values())


def main():
    build = ERA.parent / "build"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runtime", type=Path, default=build / "runtime/libEraLuau.so")
    parser.add_argument("--pack", type=Path, default=build / "src/Game/era.pack")
    parser.add_argument("--fixture", type=Path, default=FIXTURE)
    parser.add_argument("--group", choices=GROUPS, action="append")
    parser.add_argument("--wog", action="store_true",
                        help="run matching cases with all 45 launcher preset scripts enabled")
    args = parser.parse_args()
    start = time.monotonic()
    rows = read(args.fixture)
    with tempfile.TemporaryDirectory() as tmp:
        vm = Engine(args.runtime, args.pack, Path(tmp))
        try:
            total, failed = replay(vm, rows, args.group, args.wog)
        except ValueError as error:
            parser.error(str(error))
    print(f"{total-failed}/{total} reference comparisons passed in {time.monotonic()-start:.3f}s")
    return int(bool(failed))


if __name__ == "__main__":
    raise SystemExit(main())
