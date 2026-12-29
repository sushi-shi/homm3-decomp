"""Open the new chests in the original scripts and in the port, side by side."""
from erm import Ref
from visits import Original, World, compare, dice, play, put, same, start, twin

records = {}
FIRST, SECOND = "49 wog - chest.erm", "47 wog - treasure chest 2.erm"
SKILLS = [f"Skill{i}" for i in range(28)]
SPELLS = [f"Spell{i}" for i in range(70)]
MINES = [f"Mine{i}" for i in range(8)]
OUTPUT = (2, 1, 2, 1, 1, 1, 1000)
CATALOGUE = range(150)


class Chest(Original):
    """The commands the two scripts use, over one chest and a few mines."""
    def UN(self, erm, params, op, args):
        v = [erm.value(a) for a in args]
        if op == "P":
            args[1].set(int(self.options.get(v[0], True)))
        elif op == "U" and v[0] == 101:
            for i, coordinate in enumerate(self.at):
                erm.v[v[3] + i] = coordinate
        elif op == "U":
            assert v[0] == 53
            places = [m["at"] for m in self.mines]
            if len(args) == 3:
                args[2].set(len(places))
            elif len(args) == 6:
                # The next mine after x, y and z, or -1.
                after = [p for p in places if v[3] < 0 or p[::-1] > tuple(v[3:6])[::-1]]
                for item, coordinate in zip(args[3:], after[0] if after else (-1, -1, -1)):
                    item.set(coordinate)
            else:
                if v[2] < 0:
                    now = self.place(erm, v[3])
                    found = next(p for p in places if now[0] < 0 or p[::-1] > now[::-1])
                else:
                    found = places[v[2] - 1]
                for i, coordinate in enumerate(found):
                    erm.v[v[3] + i] = coordinate
        elif op == "J":
            assert v[0] == 6
            args[2].set(self.relic({2: "treasure", 4: "minor"}[v[1]]))
        elif op == "N":
            assert v[0] == 1
            erm.zs[v[1]] = SPELLS[v[2]]
        elif op == "S":
            self.log.append(("reveal", *v))
        elif op == "L":
            self.log.append(("look", *v))
        elif op == "C":
            assert v[0] == 6781304
            args[3].set(OUTPUT[v[1] // 4])
        else:
            raise NotImplementedError(f"UN:{op}")

    def HE(self, erm, params, op, args):
        who, v = self.me, [erm.value(a) for a in args]
        if op == "E":
            who["experience"] = put(args[0], who["experience"])
            if len(args) > 1:
                args[1].set(who["level"])
        elif op == "F":
            who["power"] = [put(a, now) for a, now in zip(args, who["power"])]
        elif op == "C" and not isinstance(args[2], Ref):
            assert v[0] == 0 and v[4:] == [0, 5]
            who["army"][v[1]] = (v[2], v[3])
        elif op == "A":
            assert v[0] == 4
            who["pack"].append(v[1])
        else:
            super().HE(erm, params, op, args)

    def MA(self, erm, params, op, args):
        assert op == "C" and erm.value(args[1]) == 6
        args[2].set(self.costs[erm.value(args[0])])

    def PO(self, erm, params, op, args):
        key = op
        if op in "VB":
            key, args = (op, erm.value(args[0])), args[1:]
        self.bits[key] = put(args[0], self.bits.get(key, 0))

    def MN(self, erm, params, op, args):
        mine = next(m for m in self.mines if m["at"] == tuple(erm.value(p) for p in params))
        if op == "O":
            mine["owner"] = put(args[0], mine["owner"])
        elif op == "R":
            args[0].set(mine["kind"])
        else:
            assert op == "M"
            unit, count = mine["guards"][erm.value(args[0])]
            args[1].set(unit)
            args[2].set(count)

    def SN(self, erm, params, op, args):
        if op == "M":
            args[1].set(len(self.arrays[erm.value(args[0])]))
        else:
            assert op == "H" and args[0] == "secskill" and erm.value(args[2]) == 0
            args[3].set(SKILLS[erm.value(args[1])])

    def function(self, erm, name, params):
        """The library, from the text of 9999 era - stdlib and 78 wog - wogify."""
        v = [erm.value(p) for p in params]
        if name == "NewIntArray":
            self.arrays.append([])
            params[0].set(len(self.arrays) - 1)
        elif name == "Array_Push":
            self.arrays[v[0]].append(v[1])
        elif name == "Array_Shuffle":
            self.shuffle(erm, self.arrays[v[0]])
        elif name == "Array_Pop":
            for item in params[1:]:
                item.set(self.arrays[v[0]].pop())
        elif name == "GetUpgradedMonster":
            params[1].set(self.upgrades[v[0]])
        elif name == "GetTextFileString":
            assert v[0] == "minename"
            params[2].set(MINES[v[1]])
        elif name == "WOG_GENERATE_SPELL":
            low, high, kind, school, banned, exclusions = v
            assert low == high and (kind, school, banned, exclusions) == (0, 0, 1, 0)
            every = list(range(70))
            self.shuffle(erm, every)
            erm.shared[-99] = next((s for s in every if s != 57 and self.levels[s] == low), -1)
        else:
            raise NotImplementedError(name)

    @staticmethod
    def shuffle(erm, items):
        for i in range(len(items) if len(items) > 1 else 0):
            j = erm.random(i, len(items) - 1)
            items[i], items[j] = items[j], items[i]


def chest_world(rng, erm, kind):
    world = Chest(rng)
    world.human, world.hero = rng.random() < 0.7, rng.randrange(156)
    world.at = (rng.randrange(8), rng.randrange(8), rng.randrange(2))
    army = [(2 * rng.randrange(60), rng.randrange(1, 40)) if rng.random() < 0.6 else (-1, 0) for _ in range(7)]
    skills = [rng.choice((0, 0, 0, 1, 2, 3)) if rng.random() < rng.choice((0.1, 0.9)) else 0 for _ in range(28)]
    world.add_hero(world.hero, owner=rng.randrange(4), level=rng.randrange(1, 60), army=army, skills=skills)
    world.funds = {p: [5] * 7 for p in range(8)}
    world.costs = [rng.randrange(20, 400) for _ in range(200)]
    world.upgrades = {i: i + 1 if rng.random() < 0.8 else -1 for i in range(-1, 200)}
    world.levels = [rng.randrange(1, 6) if rng.random() < rng.choice((0.05, 0.9)) else 0 for _ in range(70)]
    world.options, world.arrays, world.wealth = {n: rng.random() < 0.5 for n in (33, 193)}, [], rng.random() < 0.3
    spots = sorted(rng.sample([(x, y, z) for x in range(20) for y in range(9, 14) for z in range(2)],
                              rng.randrange(1, 7)), key=lambda p: p[::-1])
    world.mines = [dict(at=at, owner=rng.choice((-1, -1, 0, 1, world.me["owner"])), kind=rng.randrange(7),
                        guards=[(1, 5) if rng.random() < 0.04 else (-1, 0) for _ in range(7)]) for at in spots]
    relics = {"treasure": rng.randrange(7, 60), "minor": rng.randrange(60, 120)}
    world.relic = relics.get
    for i, coordinate in enumerate(world.at):
        erm.v[998 + i] = coordinate
    # The table of bits that line 36 of the first script fills at the start.
    for i in range(10):
        erm.v[550 + i] = 1 << i
    erm.flags[999] = world.human
    if world.wealth:
        # The second script reads w64 without choosing a hero first.
        erm.hero = world.hero
        erm.w[world.hero, 64] = 3
    erm.hero = world.hero
    erm.world = world
    return world


def fill(vm, world, port, kind, drawn):
    e = records["ChestFill"](kind, len(world.mines))
    e.level[:] = world.levels
    out = []
    play(vm, port, drawn, lambda: out.append(vm.send("ChestFill", e)))
    rolls = list(out[0].rolls)
    assert out[0].artifacts == (kind == 1)
    if kind == 1:
        rolls[6:8] = world.relic("treasure"), world.relic("minor")
    b = world.bits
    wanted = ([b["N"], b["H"], b["S"], b["T"], b["V", 1], b["V", 2], b["V", 3], b["V", 0]] if kind == 1 else
              [b["N"], b["H"], b["V", 0], b["V", 1], b["V", 2], b["S"], b["T"], b["V", 3], b["O"]])
    same(wanted, rolls[:len(wanted)], "contents")
    return rolls


def deed(port, start):
    """findMine in era_chests.cpp."""
    if sum(m["owner"] != port.me["owner"] for m in port.mines) < 2:
        return -1
    n = len(port.mines)
    order = [(i + max(min(start, n), 1) - 1) % n for i in range(n)]
    return next((i for i in order if port.mines[i]["owner"] == -1 and
                 all(unit < 0 for unit, _ in port.mines[i]["guards"])), -1)


def grant(port, cache, change):
    """Apply the one selected action to the recorded game's twin."""
    me, funds = port.me, port.funds[port.me["owner"]]
    for i, amount in enumerate(change.payment.change):
        if amount:
            funds[i] += amount
    for i, amount in enumerate(change.primary):
        me["power"][i] += amount
    me["mana"] += change.mana
    me["experience"] += change.experience
    prize, target = change.prize, change.prizeId
    if prize == 1:
        me["army"][target] = (cache.upgrades[target], me["army"][target][1])
    elif prize == 2:
        me["pack"] += cache.rolls[6:8]
    elif prize == 3:
        me["skills"][target] += 1
    elif prize == 4:
        port.mines[target]["owner"] = me["owner"]
        port.log.append(("reveal", *port.mines[target]["at"], me["owner"], 3))
    elif prize == 5:
        me["pack"].append(1001 + target)


def visit(vm, port, kind, rolls):
    me = port.me
    event = records["AdventureUse"]()
    site, cache = event.offer.visit, event.cache
    site.object, site.subtype = 101, kind
    site.x, site.y, site.human, site.level = port.at[0], port.at[1], port.human, me["level"]
    cache.available, cache.wealthy = 64 - len(me["pack"]), port.wealth
    cache.mastery[:], cache.rolls[:], event.name = me["skills"], rolls, me["name"].encode()
    for i, (unit, count) in enumerate(me["army"]):
        site.army[i].unit, site.army[i].count = unit, count
        upgrade = port.upgrades[unit] if unit >= 0 else -1
        cache.upgrades[i] = upgrade
        cache.prices[i] = port.costs[upgrade] - port.costs[unit] if upgrade >= 0 else 0
    cache.warfare = 20 if port.options[193] else 0
    cache.mine = -1
    for i, name in enumerate(SKILLS):
        cache.skillNames[i].value = name.encode()
    if kind == 5:
        for i in range(5):
            cache.spellNames[i].value = SPELLS[rolls[2 + i]].encode()
        if rolls[0] == 1:
            cache.mine = deed(port, rolls[7])
            if cache.mine >= 0:
                cache.mineKind = port.mines[cache.mine]["kind"]
                cache.mineIncome = OUTPUT[cache.mineKind]
                cache.mineName = MINES[cache.mineKind].encode()
    r = records["AdventureUseResult"]()
    r.pictures[0].kind = r.pictures[1].kind = -1
    module = "wog_chest" if kind == 1 else "wog_chest_ii"
    vm.send_one(module, "AdventureUse", event, r)
    icons = tuple((pic.kind, pic.id) for pic in r.pictures if pic.kind >= 0)
    prompt = r.text.decode("latin1")
    if r.mode == 3:
        index = 0
    else:
        assert r.mode == 6 and [option.id for option in r.options] == [1, 2]
        index = int(not port.choose(prompt, icons)) if port.human else r.pick - 1
        assert index in (0, 1)
    item = r.options[index]
    assert not item.denied and item.change.mark == 4
    grant(port, cache, item.change)
    if port.human and r.mode == 3:
        port.log.append(("say", prompt, icons))
        if item.change.prize == 4:
            port.log.append(("look", *port.mines[item.change.prizeId]["at"], 1000))
    elif port.human and item.after:
        port.log.append(("say", item.after.decode("latin1"), (icons[index],)))
    return item.change.curses


def chests(vm, ref, rng, cases, every):
    records.update(every)
    seen = set()
    for case in range(cases):
        kind = (1, 5)[case % 2]
        erm = start(ref, FIRST if kind == 1 else SECOND)
        world = chest_world(rng, erm, kind)
        port = twin(world)
        for name in ("costs", "upgrades", "wealth", "options"):
            setattr(port, name, getattr(world, name))
        modules = ["wog_chest" if kind == 1 else "wog_chest_ii"] + ["wog_living_scrolls"] * bool(world.options[33])
        with vm.profile(*modules):
            drawn = dice(erm, rng)
            erm.call(5211, [kind])
            rolls = fill(vm, world, port, kind, drawn)
            drawn = dice(erm, rng)
            erm.trigger("OB", 101, kind)
            port.script = list(world.script)
            penalty = []
            play(vm, port, drawn, lambda: penalty.append(visit(vm, port, kind, rolls)))
        compare(world, port)
        same(erm.w.get((world.hero, 80), 0), penalty[0], "curse")
        assert not port.script, "the original asked more"
        seen |= {(entry[0], entry[1][:40]) for entry in world.log if entry[0] in ("say", "choose")}
    print(f"New chests: {len(seen)} different messages, all as the original shows them")
