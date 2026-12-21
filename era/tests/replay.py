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
}


def replay(vm, rows, focus):
    failed = Counter()
    tested = Counter()
    for name, group in itertools.groupby(rows, key=lambda row: row[0]):
        if focus and name not in focus:
            continue
        with vm.profile(PROFILES[name]):
            for _, args, want in group:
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
    args = parser.parse_args()
    start = time.monotonic()
    rows = read(args.fixture)
    with tempfile.TemporaryDirectory() as tmp:
        vm = Engine(args.runtime, args.pack, Path(tmp))
        total, failed = replay(vm, rows, args.group)
    print(f"{total-failed}/{total} reference comparisons passed in {time.monotonic()-start:.3f}s")
    return int(bool(failed))


if __name__ == "__main__":
    raise SystemExit(main())
