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
from properties import Engine, decision, exercise, new_visit, records, schema
from reference.suite import ERA, read
from replay import LANDMARKS, PROFILES, observe, wanted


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
    by_module = defaultdict(set)
    with vm.profile():
        for module, event in vm.listeners():
            assert module in schema.builtin_modules, f"unexpected implicit listener {module}"
            by_module[module].add(event[2:])
    for module, value in MODULES.items():
        with vm.profile(f"{module} {value}"):
            # A shared event with an implicit listener does not prove that
            # this particular selectable rule has subscribed.
            by_module[module] = {event[2:] for owner, event in vm.listeners() if owner == module}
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
            group = [row for row in group[profile[module]] if LANDMARKS[row[0][3]] in profile]
            if not group:
                continue
            args, want = rng.choice(group)
        else:
            args, want = rng.choice(group[None])
        if name == "week" and not profile[module] & 10:
            # Neither stationary nor wandering stacks are allowed.
            want = (*want[:-1], 0)
        same(f"ERM {name}{args}", observe(vm, name, args), wanted(name, args, want))
        counts["ERM"] += 1


def profile_rules(vm, p):
    s = vm.send("FactionSetup").options
    same("skill flags", (s.eagle, s.resistance, s.resistanceII, s.learning),
         ("wog_eagle_eye_i" in p or "wog_eagle_eye_ii" in p,
          # Script 41 asks for Learning II (line 27).
          "wog_resistance_i" in p, "wog_resistance_ii" in p, "wog_learning_ii" in p))
    c = vm.send("CommanderRules", limit=4)
    same("commander setup", (c.starts, c.choose, c.enhanced, c.limit),
         (p.get("wog_commanders", 0) != 0, "wog_commander_class" in p,
          "wog_enhanced_commanders" in p,
          6 if 6 in (p.get("wog_commanders"), p.get("wog_enhanced_commanders")) else 4))
    t = vm.send("Coffers")
    same("chest types", (t.traps, t.scrolls), ("wog_chest" in p, "wog_chest_ii" in p))
    for site, module in SITES.items():
        r = vm.send("Landmark", records["Landmark"](site))
        same(f"registered site {site}", (bool(r.name), bool(r.hint) <= bool(r.name)), (module in p, True))
    return c, t


def hero_and_battle(vm, p, rng):
    def bits():
        return rng.getrandbits(1)

    rank = rng.randrange(4)
    other = rng.randrange(4)
    e = records["Turn"](phase=1, subject=1, day=rng.choice((1, 2, 8, 365)))
    e.weekday = (e.day - 1) % 7 + 1
    ai, spyglass, speculum, paused = bits(), bits(), bits(), bits()
    e.players[0].human = not ai
    e.memory[0] = paused
    e.hero.skills[3] = rank
    e.hero.inventory.body[9] = 53 if spyglass else -1
    e.hero.inventory.body[10] = 52 if speculum else -1
    module = "wog_scouting_i"
    enabled = module in p
    same("rogue recruitment listener", (module, 3000) in vm.order("Turn"), enabled)
    if enabled:
        r = vm.send_one(module, "Turn", e)
        scouts = rank and e.day > 1 and (ai or not paused)
        same("morning", r.join.amounts[0], rank*2-1+spyglass+speculum if scouts else 0)
    players = rng.randrange(9)
    same("daily lesson", vm.send("LearningDay", records["LearningDay"](rank, players)).experience,
         100*rank if "wog_learning_ii" in p and players > 1 else 0)
    week = records["EstateWeekResult"]()
    e = records["EstateWeek"](rank)
    e.goods[:] = week.goods[:] = [-1] * 3
    r = vm.send("EstateWeek", e, week)
    pays = rank if "wog_estates_i" in p else 0
    same("weekly estates", ([n > 0 for n in r.amount], [n >= 0 for n in r.goods]),
         ([i < pays for i in range(3)],) * 2)

    r = vm.send("SkillRules", records["SkillRules"](rank))
    resists = "wog_resistance_ii" in p
    magic = (0, 1036831949, 1045220556, 1050253721)[rank]
    same("skill factors", (r.factor[23], r.factor[25], r.factor[26], r.setBonus, r.speed[7],
                           r.speed[8], r.seaAttack, r.seaDefense),
         ((0, 1036831949, 1041865112, 1045220556)[rank] if "wog_armorer" in p else 0,
          magic if "wog_sorcery_ii" in p else 0,
          magic if resists else 0, 20 if resists else 0,
          5+rank if rank and "wog_pathfinding" in p else 0, 0,
          rank if "wog_navigation" in p else 0, rank if "wog_navigation" in p else 0))
    x = records["Research"](rank, rng.randrange(4), bits())
    for spell in rng.sample(range(70), rng.choice((0, 1, 2, 12, 70))):
        x.level[spell] = rng.randrange(1, 6)
    spell = vm.send("Research", x, spell=-1).spell
    valid = [i for i, level in enumerate(x.level) if 0 < level <= min(2 + x.wisdom, 1 + rank)]
    same("research", spell < 0 or ("wog_scholar" in p and x.book and spell in valid), True)
    # Script 75, lines 193-276: two spells to choose from, or the skill leaves.
    rank_eye, wisdom = rng.randrange(1, 4), rng.randrange(4)
    e = records["HeroLevel"](phase=5, vacant=bits(), book=bits(), interactive=bits())
    e.ranks[11], e.ranks[7] = rank_eye, wisdom
    e.spells[:] = [-1]*70
    for spell in rng.sample(range(70), rng.choice((0, 1, 2, 12, 70))):
        e.spells[spell] = rng.randrange(1, 6)
    r = records["HeroLevelResult"](first=-1, second=-1)
    if "wog_eagle_eye_i" in p:
        r = vm.send_one("wog_eagle_eye_i", "HeroLevel", e, r)
    ceiling = min(2 + wisdom, 1 + rank_eye, 4)
    valid = [i for i, level in enumerate(e.spells) if 0 < level <= ceiling]
    eagle = "wog_eagle_eye_i" in p and e.book
    if eagle and valid:
        same("eagle eye", (r.first in valid, r.second in valid, r.first == r.second, r.retire),
             (True, True, len(valid) == 1, False))
    else:
        keeps = {"wog_eagle_eye_ii", "advanced_classes", "es_elemental_suppression"} & set(p)
        same("no eagle eye", (r.first, r.second, r.retire),
             (-1, -1, bool(eagle and not keeps and (wisdom >= 2 or not (wisdom or e.vacant)))))

    e = records["LuckyRanks"](rank)
    e.unit[:] = [rng.choice((-1, 0, 13)) for _ in e.unit]
    r = vm.send("LuckyRanks", e)
    chosen = [i for i, value in enumerate(r.fortune) if value]
    same("luck", (len(chosen) <= rank, all(e.unit[i] > 0 for i in chosen), not chosen or "wog_luck" in p),
         (True, True, True))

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
    active = ("wog_rename_town" if kind else "wog_rename_hero") in p
    show = active and owner == player
    same("rename", (bool(r.prompt), e.name in r.title, bool(r.hint)), (show, show, active and bool(kind)))


def map_objects(vm, p, rng, rules, step):
    commanders, coffers = rules
    flags = p.get("wog_world", 0)
    scale = p.get("wogify", 100)
    passes = []
    while (r := vm.send("ConversionPass", records["ConversionPass"](len(passes), commanders.enhanced))).run:
        passes.append(({(s.object, s.subtype): s.chance for s in r.sources if s.object},
                       [(s.object, s.subtype) for s in r.sites if s.object]))
    same("number of tables", len(passes), 16 if "wogify" in p or "wog_world" in p else 0)
    placed = {site for _, sites in passes for site in sites}
    on = "wogify" in p
    for site, module in SITES.items():
        if site != 51:
            same(f"places landmark {site}", (63, site) in placed, on and module in p)
    same("places dwellings, elite dwellings and banks", ((17, 91) in placed, (17, 80) in placed, (16, 20) in placed),
         (on and flags & 1 > 0, on and flags & 2 > 0, on and flags & 4 > 0))
    same("places chests", ((101, 1) in placed, (101, 5) in placed), (on and coffers.traps, on and coffers.scrolls))
    # Hives have their own option. Their chance and the one of Power Stones are fixed.
    same("places mills", (112, 0) in placed, flags & 8 > 0)
    same("places Power Stones", (101, 7) in placed, on and commanders.enhanced)
    for sources, sites in passes:
        same("a table without entries", bool(sources), bool(sites))
        if (112, 0) in sites:
            same("hive chance", sources, {(16, 6): 80})
        if (101, 7) in sites:
            same("stone chances", sources, {(79, 1): 10, (79, 3): 10, (79, 4): 10, (79, 5): 10, (93, -1): 20})
        if (101, 1) in sites:
            same("chest chance", sources, {(101, 0): 50*scale//100})

    plan = vm.send("WorldPlan", records["WorldPlan"](trained=1))
    same("map options", (plan.monsters, plan.artifacts, plan.banners, plan.terrain, plan.scrolls, bool(plan.before.text)),
         (flags & 48 > 0, flags & 64 > 0, flags & 64 > 0, flags & 128 > 0, flags & 256 > 0, flags & 512 > 0))
    for site, chance in (((64, 0), 10), ((23, 0), 10), ((16, 2), 10), ((16, 4), 0)):
        roll = rng.choice((0, 1, 9))
        asked = [roll] if chance and on and "wog_market_of_time" in p else []
        with vm.draws(*asked):
            got = 0
            if "wog_market_of_time" in p:
                e = records["MapSite"](*site, width=72)
                got = vm.send_one("wog_market_of_time", "MapSite", e).action
        same(f"Market of Time for {site}", got, 2 if asked == [0] else 0)

    site = (9, 22, 51, 57, 99)[step%5]
    e = new_visit(site, movement=rng.choice((0, 200, 201, 499, 500, 1400)), mana=12, maxMana=20)
    e.mastery[rng.randrange(28)] = 2
    e.wallet.resources[6] = rng.choice((0, 1999, 2000, 5000))
    r = decision(vm, e)
    same(f"landmark claim {site}", bool(r.reply), SITES.get(site) in p)
    if SITES.get(site) not in p:
        same(f"inactive visit {site}", (r.action, r.prompt, r.movement, r.mana), (0, b"", e.movement, 12))
    else:
        same(f"active visit {site}", bool(r.prompt or r.box.text), True)


def subscriptions(vm, expected):
    same("active subscriptions", set(vm.listeners()), expected)
    names = {event[2:] for _, event in expected}
    same("enabled handlers", set(vm.handlers()), {"on"+name for name in names})
    orders = {}
    for name in names:
        order = vm.order(name)
        same(f"listener names for {name}", sorted(module for module, _ in order),
             sorted(module for module, event in expected if event == "on"+name))
        ranks = [priority for _, priority in order]
        same(f"priorities for {name}", ranks, sorted(ranks, reverse=True))
        orders[name] = order
    return orders


def sample_outputs(vm, name, event, start, order):
    def fresh():
        return records[name].from_buffer_copy(event), records[name+"Result"].from_buffer_copy(start)

    if name in schema.action_events:
        return {module: bytes(vm.send_one(module, name, *fresh())) for module, _ in order}
    return {None: bytes(vm.send(name, *fresh()))}


def order_checks(vm, profile, expected, modules, samples, rng, counts):
    # Reversing the profile may reverse ties. Verify each proposal against
    # the same initial result, independently of any preceding subscriber.
    seq = []
    with vm.profile(*config(profile)):
        forward = subscriptions(vm, expected)
        for name, pool in samples.events.items():
            order = forward.get(name, [])
            if name in schema.action_events:
                absent = next((module for module, events in modules.items()
                               if name in events and (module, "on"+name) not in expected), None)
                if absent:
                    event, start = pool[0]
                    e = records[name].from_buffer_copy(event)
                    r = records[name+"Result"].from_buffer_copy(start)
                    try:
                        vm.send_one(absent, name, e, r)
                    except AssertionError as error:
                        assert "not subscribed" in str(error) and bytes(e) == event and bytes(r) == start
                        counts["refused"] += 1
                    else:
                        raise AssertionError(f"disabled {absent} received {name}")
                if not order:
                    continue
            for event, start in rng.sample(pool, min(len(pool), 4)):
                actual = sample_outputs(vm, name, event, start, order)
                if not order:
                    same(f"disabled {name}", actual[None], start)
                    counts["disabled"] += 1
                else:
                    seq.append((name, event, start, actual))
    with vm.profile(*config(profile, reverse=True)):
        reverse = subscriptions(vm, expected)
        for name, order in reverse.items():
            same(f"priorities after reversal for {name}", dict(order), dict(forward[name]))
        for name, event, start, before in reversed(seq):
            after = sample_outputs(vm, name, event, start, reverse[name])
            for owner, want in before.items():
                actual = after[owner]
                if actual != want:
                    offset = next(i for i, (a, b) in enumerate(zip(want, actual)) if a != b)
                    raise AssertionError(f"order changed {owner or 'aggregate'} {name} at output byte {offset}")
                counts["reordered"] += 1


def run(vm, args):
    modules = registered(vm, args.engine_log)
    samples = Samples(set().union(*modules.values()), args.seed)
    if args.release:
        # Keep the release and its source checks optional for offline replay.
        exercise(argparse.Namespace(only=None, runtime=args.runtime, package=args.pack, release=args.release,
                                    seed=args.seed, cases=64, coverage=None, verbose=False), samples)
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
        expected = {(owner, "on"+event) for owner, events in modules.items()
                    if owner in profile or owner in schema.builtin_modules for event in events}
        step = "registration"
        try:
            with vm.profile(*config(profile)):
                subscriptions(vm, expected)
                rules = profile_rules(vm, profile)
                for step in range(args.rounds):
                    original_cases(vm, profile, rng, cases, counts)
                    hero_and_battle(vm, profile, rng)
                    map_objects(vm, profile, rng, rules, step)
            if args.release:
                step = "order"
                order_checks(vm, profile, expected, modules, samples, rng, counts)
        except (AssertionError, ValueError, RuntimeError) as error:
            raise AssertionError(f"seed {args.seed} profile {index} step {step}: {error}\n"
                                 + "\n".join(config(profile))) from error
    print(f"{args.cases} profiles, {total-len(pending)}/{total} permitted WoG pair settings, "
          f"{args.cases*args.rounds} hero, battle and map scenarios")
    if args.release:
        print(f"{counts['reordered']} identical outputs after reordering, "
              f"{counts['disabled']} unchanged aggregates with all listeners disabled, "
              f"{counts['refused']} disabled action requests refused")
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
