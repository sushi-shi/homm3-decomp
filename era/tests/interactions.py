"""Exercise WoG scripts together in the compiled runtime, without the game UI."""
import argparse
from collections import Counter, defaultdict
from itertools import combinations, product
from pathlib import Path
import random
import re
import tempfile
import time

import handlers
from properties import Engine, decision, exercise, new_visit, records
from reference.suite import ERA, read
from replay import PROFILES, observe


PRESET = {name: int(setting) for name, setting in
          map(str.split, (ERA / "tests/wog.cfg").read_text(encoding="ascii").splitlines())}
# These two additional launcher options share events with the preset.
MODULES = {**PRESET, "wog_enhanced_commanders": 4, "wog_chest_ii": 1}
REQUIRES = {
    "wog_ai_experience": "es_battle_experience",
    "wog_banner_orders": "es_battle_experience",
    "wog_commander_class": "wog_commanders",
    "wog_enhanced_commanders": "wog_commanders",
}
SETTINGS = {
    "wog_commanders": (0, 1, 6), "wog_enhanced_commanders": (4, 6),
    "wog_ai_experience": range(1, 7), "wog_espionage": range(2),
    "wog_world": range(1024), "wog_week_of_monsters": range(32),
    "wog_garrisons": range(4), "wog_neutral_units": range(16), "wog_skill_text": range(2),
    "wogify": (0, 1, 7, 25, 33, 50, 67, 99, 100, 101, 150, 1000),
}
SITES = {9: "wog_arcane_tower", 22: "wog_forgotten_shrine",
         51: "wog_market_of_time", 57: "wog_adventure_cave"}


def pair_states():
    """Every allowed on/off combination of two WoG preset scripts."""
    for a, b in combinations(PRESET, 2):
        for x, y in product((False, True), repeat=2):
            if (x and not y and REQUIRES.get(a) == b) or (y and not x and REQUIRES.get(b) == a):
                continue
            yield a, b, x, y


def configurations(rng, count, pending):
    for index in range(count):
        if index == 0:
            profile = PRESET.copy()
        elif index == 1:
            profile = {}
        elif index in (2, 3):
            profile = {**MODULES, "wogify": 25 if index == 2 else 1000}
        else:
            # Exercise a missing pair first. Fill the rest randomly and close
            # dependencies without enabling a deliberately absent parent.
            fixed = {}
            if pending:
                a, b, x, y = rng.choice(sorted(pending))
                fixed = {a: x, b: y}
            chosen = {name for name in MODULES if fixed.get(name, rng.getrandbits(1))}
            for child, parent in REQUIRES.items():
                if child in chosen:
                    if fixed.get(parent, True):
                        chosen.add(parent)
                    else:
                        chosen.remove(child)
            profile = {name: rng.choice(SETTINGS[name]) if name in SETTINGS else default
                       for name, default in MODULES.items() if name in chosen}
        pending.difference_update((a, b, a in profile, b in profile)
                                  for a, b in combinations(PRESET, 2))
        yield profile


def config(profile, reverse=False):
    # Both orders keep parents before dependents, as the launcher does.
    names = list(reversed(profile)) if reverse else list(profile)
    if reverse:
        names.sort(key=lambda name: name in REQUIRES)
    return [f"{name} {profile[name]}" for name in names]


class Samples:
    """Collect valid inputs and initial outputs before the property suite dispatches."""
    def __init__(self, names, seed):
        self.events = {name: [] for name in sorted(names)}
        self.seen = Counter()
        self.rng = random.Random(seed)

    def __call__(self, name, event, result):
        pool = self.events.get(name)
        if pool is None:
            return
        self.seen[name] += 1
        # Reservoir sampling keeps large arrays and frequent events bounded.
        if len(pool) < 64:
            pool.append((event, bytes(result)))
        else:
            index = self.rng.randrange(self.seen[name])
            if index < len(pool):
                pool[index] = (event, bytes(result))


def registered(vm, engine_log):
    by_module = {}
    for module, value in MODULES.items():
        with vm.profile(f"{module} {value}"):
            by_module[module] = {event[2:] for event in vm.handlers()}
    pairs = {(module, "on"+name) for module in PRESET for name in by_module[module]}
    if engine_log:
        log = engine_log.read_text(errors="replace")
        versions = set(re.findall(r"H3ERA-SCHEMA:(\d+)", log))
        if versions != {str(vm.version)}:
            raise ValueError(f"{engine_log}: expected a trace from schema {vm.version}, found {versions}")
        activity = handlers.activity(log.splitlines())
        missing = [pair for pair in sorted(pairs) if activity.get(pair) != "changed"]
        if missing:
            raise AssertionError(f"WoG handlers without native result changes: {missing}")
        print(f"Native game trace changed results in all {len(pairs)} WoG preset handlers")
    return by_module


def same(label, actual, expected):
    if actual != expected:
        raise AssertionError(f"{label}: expected {expected!r}, got {actual!r}")


def original_cases(vm, profile, rng, cases, counts):
    for name, group in cases.items():
        module = PROFILES[name]
        if module not in profile:
            continue
        if name == "placement":
            args, want = rng.choice(group[profile[module]])
        else:
            args, want = rng.choice(group[None])
        if name == "week" and not profile[module] & 10:
            # Neither stationary nor wandering stacks are allowed.
            want = (*want[:-1], 0)
        same(f"ERM {name}{args}", observe(vm, name, args), want)
        counts["ERM"] += 1


def profile_rules(vm, p):
    s = vm.send("FactionSetup").options
    same("skill flags", (s.rogues, s.eagle, s.resistance, s.resistanceII, s.learning),
         ("wog_scouting_i" in p, "wog_eagle_eye_i" in p or "wog_eagle_eye_ii" in p,
          "wog_resistance_i" in p, "wog_resistance_ii" in p, "wog_learning_i" in p))
    c = vm.send("CommanderRules", limit=4)
    same("commander setup", (c.starts, c.choose, c.enhanced, c.limit),
         (p.get("wog_commanders", 0) != 0, "wog_commander_class" in p,
          "wog_enhanced_commanders" in p,
          6 if 6 in (p.get("wog_commanders"), p.get("wog_enhanced_commanders")) else 4))
    t = vm.send("Coffers")
    same("chest types", (t.traps, t.scrolls), ("wog_chest" in p, "wog_chest_ii" in p))
    for site, module in SITES.items():
        r = vm.send("Landmark", records["Landmark"](site))
        same(f"registered site {site}", (bool(r.name), bool(r.hint)), (module in p, module in p))
    return c, t


def hero_and_battle(vm, p, rng):
    def bits():
        return rng.getrandbits(1)

    rank = rng.randrange(4)
    other = rng.randrange(4)
    e = records["SkillMorning"](day=rng.choice((1, 2, 8, 365)), weekday=1, ai=bits(),
                               rivals=bits(), spyglass=bits(), speculum=bits(), disabled=bits())
    e.weekday = (e.day - 1) % 7 + 1
    e.skills[3], e.skills[21] = rank, other
    r = vm.send("SkillMorning", e)
    scouts = "wog_scouting_i" in p and rank and e.day > 1 and (e.ai or not e.disabled)
    learns = "wog_learning_ii" in p and e.day > 1 and e.rivals
    same("morning", (r.rogues, r.experience),
         (rank*2-1+e.spyglass+e.speculum if scouts else 0, 100*other if learns else 0))

    r = vm.send("SkillFactors", records["SkillFactors"](rank))
    resists = "wog_resistance_ii" in p
    same("skill factors", (r.defense, r.sorcery, r.resistance, r.setBonus, r.minimumSpeed),
         ((0, 10, 15, 20)[rank] if "wog_armorer" in p else 0,
          10*rank if "wog_sorcery_ii" in p else 0,
          10*rank if resists else 0, 20 if resists else 0,
          5+rank if rank and "wog_pathfinding" in p else 0))
    e = records["Lesson"](bits(), rank, rng.randrange(4), other, bits(), bits())
    e.draw[:] = [rng.randrange(65536) for _ in e.draw]
    for spell in rng.sample(range(70), rng.choice((0, 1, 2, 12, 70))):
        e.level[spell] = rng.randrange(1, 6)
    r = vm.send("Lesson", e, first=-1, second=-1)
    eagle = "wog_eagle_eye_i" in p and not e.weekly and e.eagle and e.book
    scholar = "wog_scholar" in p and e.weekly and e.scholar and e.book and e.draw[0]%100 >= 70-10*e.scholar
    ceiling = min(2 + e.wisdom, 1 + (e.scholar if e.weekly else e.eagle))
    valid = [i for i, level in enumerate(e.level) if 0 < level <= ceiling]
    if valid and (eagle or scholar):
        same("lesson", (r.first in valid, r.second in valid, r.first == r.second, r.retire),
             (True, True, bool(e.weekly or len(valid) == 1), False))
    else:
        retire = bool(eagle and (e.wisdom >= 2 or not (e.wisdom or e.vacant)))
        same("no lesson", (r.first, r.second, r.retire), (-1, -1, retire))

    e = records["LuckyRanks"](rank, other, bits())
    e.live[:] = [bits() for _ in e.live]
    e.roll[:] = [rng.randrange(1, 101) for _ in e.roll]
    e.pick[:] = [rng.randrange(65536) for _ in e.pick]
    r = vm.send("LuckyRanks", e)
    pool = [i for i, alive in enumerate(e.live) if alive]
    selected = set()
    if "wog_luck" in p:
        for i in range(min(rank, len(pool))):
            slot = pool.pop(e.pick[i]%len(pool))
            if e.roll[i] <= 10*rank:
                selected.add(slot)
    same("sea and luck", (r.bonus, {i for i, value in enumerate(r.fortune) if value}),
         (other if e.aboard and "wog_navigation" in p else 0, selected))

    e = records["OpeningShot"](rank)
    for i in rng.sample(range(21), rng.randrange(22)):
        e.targets[i] = rng.choice((0, 1, 10, 10, rng.randrange(1, 1000000)))
    shot = vm.send("OpeningShot", e, target=-1)
    target = max(range(21), key=e.targets.__getitem__)
    fire = "wog_artillery" in p and rank and e.targets[target]
    same("opening shot", (shot.target, shot.factor), (target, rank) if fire else (-1, 0))

    owner = rng.randrange(8)
    kind = bits()
    player = rng.choice((owner, rng.randrange(8)))
    e = records["Rename"](kind, b"A"*rng.choice((1, 13, 63)), owner, player)
    r = vm.send("Rename", e)
    show = ("wog_rename_town" if kind else "wog_rename_hero") in p and owner == player
    same("rename", (bool(r.prompt), e.name in r.title, bool(r.hint)), (show, show, show and bool(kind)))


def map_objects(vm, p, rng, rules, placements, step):
    commanders, coffers = rules
    # Only give the engine a destination that registered its own landmark.
    scale = p.get("wogify", 100)
    (_, obj, sub, site, _), (threshold,) = rng.choice(placements[scale])
    e = records["Placement"](object=obj, subtype=sub, terrain=rng.randrange(10),
                             traps=coffers.traps, scrolls=coffers.scrolls, stones=commanders.enhanced)
    e.roll = rng.choice((0, 9, 10, 99, max(0, threshold-1), min(threshold, 99), rng.randrange(100)))
    e.pick = rng.randrange(65536)
    for code, module in SITES.items():
        e.available[code] = module in p and rng.getrandbits(1)
    r = vm.send("Placement", e)
    accepted = "wogify" in p and e.roll < threshold
    landmark = site if accepted and e.available[site] and e.terrain < 8 else 0
    if site == 62 and e.available[51] and e.roll < 10:
        landmark = 51
    chest = 0
    if accepted and obj == 101:
        if e.traps and (not e.scrolls or not e.pick%2):
            chest = 1
        elif e.scrolls:
            chest = 5
    same(f"placement {obj}/{sub} roll={e.roll}", (r.landmark, r.chest), (landmark, chest))

    # Power Stones use fixed rates in FU671 even at a custom building rate.
    e.object, e.subtype = rng.choice((79, 93)), rng.randrange(7)
    e.roll = rng.choice((0, 9, 10, 19, 20, 99))
    stone = e.roll < 20 if e.object == 93 else e.subtype in (1, 3, 4, 5) and e.roll < 10
    expected = 7+e.pick%4 if e.stones and stone and "wogify" in p else 0
    same(f"stone {e.object}/{e.subtype} roll={e.roll}", vm.send("Placement", e).chest, expected)

    flags = p.get("wog_world", 0)
    expanded = rng.getrandbits(1)
    plan = vm.send("WorldPlan", records["WorldPlan"](expanded))
    same("map options", tuple(getattr(plan, key) for key, _ in plan._fields_),
         tuple(bool((1 << bit) & flags and (expanded or bit in (3, 7, 8, 9))) for bit in range(10)))
    e = records["WorldChange"](object=16, subtype=rng.choice((1, 6)), width=36)
    e.draw[:] = [rng.randrange(65536) for _ in e.draw]
    r = vm.send("WorldChange", e)
    roll, pick = e.draw[0]%100, e.draw[1]
    action, target = 0, 0
    if e.subtype == 6 and flags & 8 and roll < 80:
        action = (4, 5, 3)[pick%3]
    if e.subtype == 1 and roll < 80*scale//100:
        choices = ([(1, 91), (1, 99)] if flags & 1 else []) + ([(2, 20)] if flags & 4 else [])
        if choices:
            action, target = choices[pick%len(choices)]
    same("world conversion", (r.action, r.target), (action, target))

    site = (9, 22, 51, 57, 99)[step%5]
    e = new_visit(site, movement=rng.choice((0, 200, 201, 499, 500, 1400)), mana=12, maxMana=20)
    e.mastery[rng.randrange(28)] = 2
    e.funds[6] = rng.choice((0, 1999, 2000, 5000))
    e.roll[:] = [rng.randrange(65536) for _ in e.roll]
    r = decision(vm, e)
    if SITES.get(site) not in p:
        same(f"inactive visit {site}", (r.action, r.prompt, r.movement, r.mana), (0, b"", e.movement, 12))
    elif site == 57:
        same("cave entrances", r.state[0], e.roll[0]%4+1)
        e.state[:] = r.state[:]
        same("cave after generation", bool(decision(vm, e).prompt), True)
    else:
        same(f"active visit {site}", bool(r.prompt), True)


def order_checks(vm, profile, names, samples, rng, counts):
    # The WoG preset's shared listeners own separate fields or different
    # sites and phases. Vary their order without violating prerequisites.
    seq = []
    with vm.profile(*config(profile)):
        same("enabled handlers", set(vm.handlers()), {"on"+name for name in names})
        for name, pool in samples.events.items():
            for event, start in rng.sample(pool, min(len(pool), 4)):
                e = records[name].from_buffer_copy(event)
                r = records[name+"Result"].from_buffer_copy(start)
                actual = bytes(vm.send(name, e, r))
                if name not in names:
                    same(f"disabled {name}", actual == start, True)
                    counts["disabled"] += 1
                else:
                    seq.append((name, e, start, actual))
    with vm.profile(*config(profile, reverse=True)):
        for name, e, start, expected in reversed(seq):
            r = records[name+"Result"].from_buffer_copy(start)
            actual = bytes(vm.send(name, e, r))
            if actual != expected:
                offset = next(i for i, (a, b) in enumerate(zip(expected, actual)) if a != b)
                raise AssertionError(f"order changed {name} at output byte {offset}")
            counts["reordered"] += 1


def run(vm, args):
    modules = registered(vm, args.engine_log)
    samples = Samples(set().union(*modules.values()), args.seed)
    if args.release:
        # Keep the release and its source checks optional for offline replay.
        exercise(argparse.Namespace(runtime=args.runtime, package=args.pack, release=args.release,
                                    seed=args.seed, cases=64, coverage=None), samples)
        missing = [key for key, group in samples.events.items() if not group]
        if missing:
            raise AssertionError(f"no generated events for {missing}")
        print(f"Collected inputs for {len(samples.events)} event types from source-based checks")
    cases = defaultdict(lambda: defaultdict(list))
    for name, inputs, outputs in read():
        if PROFILES[name] in PRESET:
            key = inputs[0] if name == "placement" else None
            cases[name][key].append((inputs, outputs))
    pending = set(pair_states())
    total = len(pending)
    counts = Counter()
    for index, profile in enumerate(configurations(random.Random(args.seed), args.cases, pending)):
        rng = random.Random(f"{args.seed}/{index}")
        names = set().union(*(modules[m] for m in profile))
        step = "registration"
        try:
            with vm.profile(*config(profile)):
                same("enabled handlers", set(vm.handlers()), {"on"+name for name in names})
                rules = profile_rules(vm, profile)
                for step in range(args.rounds):
                    original_cases(vm, profile, rng, cases, counts)
                    hero_and_battle(vm, profile, rng)
                    map_objects(vm, profile, rng, rules, cases["placement"], step)
            if args.release:
                step = "order"
                order_checks(vm, profile, names, samples, rng, counts)
        except (AssertionError, ValueError, RuntimeError) as error:
            raise AssertionError(f"seed {args.seed} profile {index} step {step}: {error}\n"
                                 + "\n".join(config(profile))) from error
    print(f"{args.cases} profiles, {total-len(pending)}/{total} permitted WoG pair settings, "
          f"{args.cases*args.rounds} hero, battle and map scenarios")
    if args.release:
        print(f"{counts['reordered']} identical outputs after reordering, "
              f"{counts['disabled']} unchanged outputs with all listeners disabled")
    print(f"{counts['ERM']} sampled ERM comparisons, {vm.calls} total interaction event calls")
    if args.cases >= 64 and pending:
        raise AssertionError(f"untested WoG pairs: {sorted(pending)}")


def main():
    build = ERA.parent / "build"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runtime", type=Path, default=build / "runtime/libEraLuau.so")
    parser.add_argument("--pack", type=Path, default=build / "src/Game/era.pack")
    parser.add_argument("--cases", type=int, default=64, help="number of profiles")
    parser.add_argument("--rounds", type=int, default=12, help="scenarios per profile")
    parser.add_argument("--seed", type=int, default=2306)
    parser.add_argument("--release", type=Path, help="sample the source-based event suite and vary listener order")
    parser.add_argument("--engine-log", type=Path, help="require native result changes for the entire preset")
    args = parser.parse_args()
    if not __debug__ or min(args.cases, args.rounds) < 1:
        parser.error("run with assertions enabled and positive counts")
    start = time.monotonic()
    with tempfile.TemporaryDirectory() as work:
        run(Engine(args.runtime, args.pack, Path(work)), args)
    print(f"Interaction checks passed for seed {args.seed} in {time.monotonic()-start:.3f}s")


if __name__ == "__main__":
    main()
