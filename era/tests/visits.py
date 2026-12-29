"""Visit a landmark in the original script and in the port, side by side.

Both start from the same world, get the same answers, battle results and
random numbers, and must show the same messages in the same order, draw from
the same ranges and leave the same world behind.
"""
import copy
import itertools

from erm import Delta, Erm, Ref

SPELL_NAMES = {41: "Bless", 53: "Haste", 27: "Shield", 43: "Bloodlust"}


class World:
    """What the two sides share: heroes, players and the objects of the map."""
    def __init__(self, rng):
        self.rng = rng
        self.human, self.hero, self.at, self.day = True, 0, (0, 0, 0), 1
        self.heroes, self.funds = {}, {}
        self.bits, self.objects, self.mines, self.towns = {}, {}, [], []
        self.names, self.notes = {}, {}
        self.script, self.log = [], []
        # Crusaders came to help in the fight.
        self.markets = self.helped = True

    def add_hero(self, number, **facts):
        self.heroes[number] = self.blank(number, **facts)

    @staticmethod
    def blank(number, **facts):
        return {**dict(name=f"Hero{number}", owner=0, sex=0, morale=0, luck=0, mana=10, moves=1500,
                                      level=1, experience=0, army=[(-1, 0)] * 7, worn=[-1] * 19, pack=[],
                                      skills=[0] * 28, power=[1, 1, 1, 1], spells=set(), at=(1, 1, 0)), **facts}

    @property
    def me(self):
        return self.heroes[self.hero]

    # The player ---------------------------------------------------------------

    def answer(self, kind):
        """The next answer of the player. Both sides must ask in the same order."""
        want, value = self.script.pop(0) if self.script else (None, None)
        assert want == kind, f"asked for {kind}, the original asked for {want}"
        return value

    def choose(self, text, icons):
        names = tuple(self.names.get(id, "") for _, id in icons)
        answer = self.answer("choose")
        self.log.append(("choose", text, icons, names, answer))
        return answer == 0

    def ask(self, text, icons):
        answer = self.answer("ask")
        self.log.append(("ask", text, icons, answer))
        return answer

    def fight(self, unit, count, who=None):
        won = self.answer("fight")
        self.log.append(("fight", unit, count, won))
        if not won:
            (who or self.me)["owner"] = -1
        return won


class Player(World):
    """Records random answers. The other side repeats them."""
    def answer(self, kind):
        value = {"choose": self.rng.random() < 0.25, "ask": self.rng.random() < 0.6,
                 "fight": self.rng.random() < 0.8}[kind]
        self.script.append((kind, int(value)))
        return int(value)


def put(arg, now):
    """Read into a variable, add to the value or replace it."""
    if isinstance(arg, Ref):
        arg.set(now)
        return now
    return now + arg if isinstance(arg, Delta) else arg


class Original(Player):
    """The commands of the original over the world."""
    HP = {}

    def place(self, erm, index):
        return tuple(erm.v.get(index + i, 0) for i in range(3))

    def UN(self, erm, params, op, args):
        v = [erm.value(a) for a in args]
        if op == "P":
            args[1].set(1)
        elif op == "U":
            objects = sorted(self.objects.get((v[0], -1), []) if v[1] == -1 else self.objects.get((v[0], v[1]), []),
                             key=lambda p: p[::-1])
            if len(args) == 3:
                args[2].set(len(objects))
            else:
                for i, coordinate in enumerate(objects[v[2] - 1]):
                    erm.v[v[3] + i] = coordinate
        elif op == "A":
            if isinstance(args[2], Ref):
                args[2].set(0)
            elif v[2]:
                self.names[v[0]] = erm.fill(erm.zs[v[2]], None)
        elif op == "N":
            erm.zs[v[1]] = f"artifact {v[2]}" if v[0] == 0 else SPELL_NAMES[v[2]]
        elif op in "SH":
            self.log.append(({"S": "reveal", "H": "hide"}[op], *v[:3], v[4]))
        elif op == "L":
            self.log.append(("look", *v))
        elif op not in "RC":
            raise NotImplementedError(f"UN:{op}")

    def HE(self, erm, params, op, args):
        number = params[0]
        number = self.hero if number == -1 else number
        who = self.heroes.get(number) or self.blank(number, owner=-1)
        v = [erm.value(a) for a in args]
        if op == "N":
            args[0].set(self.hero)
        elif op == "B":
            args[1].set(who["name"])
        elif op == "O":
            args[0].set(who["owner"])
        elif op == "P":
            for item, value in zip(args, who["at"]):
                item.set(value)
        elif op == "R":
            key = {0: "morale", 1: "luck", 2: "sex"}[v[0]]
            who[key] = put(args[1], who[key])
        elif op == "I":
            who["mana"] = put(args[0], who["mana"])
        elif op == "W":
            who["moves"] = put(args[0], who["moves"])
        elif op == "S":
            who["skills"][v[0]] = put(args[1], who["skills"][v[0]])
        elif op == "T":
            self.fight(v[3], v[4], who)
            erm.flags[603] = self.helped
        elif op == "C":
            if v[0] == 0:
                unit, count = who["army"][v[1]]
                args[2].set(unit)
                args[3].set(count)
            else:
                join(who, v[1], v[2], self.log)
        elif op == "A":
            if len(args) == 1:
                who["pack"].append(v[0])
            elif v[0] == 1:
                args[1].set((who["worn"] + who["pack"] + [-1] * 64)[v[2]])
            elif v[0] == 2:
                worn = who["worn"].count(v[1])
                args[2].set(worn + who["pack"].count(v[1]))
                args[3].set(worn)
            else:
                who["worn"][who["worn"].index(v[1])] = -1
        else:
            raise NotImplementedError(f"HE:{op}")

    def OW(self, erm, params, op, args):
        if op == "C":
            args[0].set(self.me["owner"])
            return
        assert op == "R"
        owner = erm.value(args[0])
        funds = self.funds[self.me["owner"] if owner == -1 else owner]
        kind = erm.value(args[1])
        funds[kind] = put(args[2], funds[kind])

    def PO(self, erm, params, op, args):
        key = (self.place(erm, params[0]), op)
        self.bits[key] = put(args[0], self.bits.get(key, 0))

    def MA(self, erm, params, op, args):
        assert op == "P"
        args[1].set(self.HP[erm.value(args[0])])

    def MN(self, erm, params, op, args):
        mine = next(m for m in self.mines if m["at"] == self.place(erm, params[0]))
        if op == "O":
            mine["owner"] = put(args[0], mine["owner"])
        else:
            assert op == "M"
            mine["guards"][erm.value(args[0])] = (args[1], args[2])

    def CA(self, erm, params, op, args):
        town = next((t for t in self.towns if t["at"] == self.place(erm, params[0])), None)
        if op == "O":
            args[0].set(town["owner"])
        else:
            assert op == "B" and erm.value(args[0]) == 3
            erm.flags[1] = self.markets

    def QW(self, erm, params, op, args):
        number, text = erm.value(args[0]), args[3]
        if isinstance(text, str):
            self.notes[number] = text
        elif erm.value(text) == -1:
            self.notes.pop(number, None)
        else:
            self.notes[number] = erm.fill(erm.zs[erm.value(text)], None)

    def ignore(self, *_):
        pass
    PM = OB = SN = HT = ignore


def join(who, unit, count, log):
    for i, (kind, number) in enumerate(who["army"]):
        if kind == unit:
            who["army"][i] = (unit, number + count)
            return
    for i, (kind, _) in enumerate(who["army"]):
        if kind < 0:
            who["army"][i] = (unit, count)
            return
    log.append(("exchange", unit, count))


def same(left, right, what=""):
    if left != right:
        raise AssertionError(f"{what}\n original {left!r}\n port     {right!r}")


def compare(original, port):
    """The conversations first: they say where the two part."""
    for i, (a, b) in enumerate(itertools.zip_longest(original.log, port.log)):
        same(a, b, f"step {i} after {original.log[max(0, i - 2):i]!r}")
    for name in ("heroes", "funds", "mines"):
        same(getattr(original, name), getattr(port, name), name)


def twin(original):
    """The same world for the port, before the original changes it."""
    port = World(original.rng)
    for name in ("human", "hero", "at", "day", "markets", "helped", "heroes", "funds", "objects", "mines", "towns"):
        setattr(port, name, copy.deepcopy(getattr(original, name)))
    return port


def start(ref, name, seen={}):
    """The interpreter with one original script, loaded once."""
    if name not in seen:
        seen[name] = Erm(ref.root)
        seen[name].load(name)
    erm = seen[name]
    erm.reset()
    return erm


def dice(erm, rng):
    """Draws for the original. The port gets the same numbers."""
    drawn = []
    def roll(low, high):
        drawn.append((low, high, rng.randint(low, high)))
        return drawn[-1][2]
    erm.random = roll
    return drawn


def play(vm, port, drawn, run, lost=False):
    """Run the port with the draws of the original."""
    with vm.draws(*(value for _, _, value in drawn)) as ranges:
        run()
        if lost:
            # The original also rolls for the hero who fell. Nothing comes of it.
            vm.queue.clear()
    ranges = [tuple(r) for r in ranges]
    wanted = [(low, high) for low, high, _ in drawn]
    same(wanted[:len(ranges)] if lost else wanted, ranges, "draws")


# Adventure cave ----------------------------------------------------------------

CAVE = "48 wog - adventure cave.erm"
LESSONS, CARGO = (64, 65, 66, 67), (69, 70, 71, 72, 75, 76, 77, 78)


def cave_bits(split, chambers, beaten):
    """The bytes a cave of the original packs its chambers into."""
    a, b, c, d = chambers
    return dict(H=a | (d >> 6 & 1) << 7, T=b | (d >> 5 & 1) << 7, S=c | (d >> 4 & 1) << 7, N=d & 15, O=split | beaten << 2)


def cave_state(bits):
    high = [bits[k] >> 7 for k in "HTS"]
    d = bits["N"] | high[2] << 4 | high[1] << 5 | high[0] << 6
    return [(bits["O"] & 3) + 1, *(bits[k] & 127 for k in "HTS"), d, bits["O"] >> 2 & 1]


def pick(rng, chance, items):
    return rng.choice(items) if rng.random() < chance else -1


def cave_world(rng, erm, code):
    world = Original(rng)
    world.HP = {unit: rng.randrange(1, 40) for unit in range(200)}
    world.human, world.hero = True, rng.randrange(156)
    world.helped = rng.random() < 0.5
    world.day = erm.day = rng.randrange(1, 60)
    world.at = (rng.randrange(1, 30), rng.randrange(1, 30), rng.randrange(2))
    # Few heroes, so that the rogues sometimes find no one.
    for number in {world.hero, *(rng.randrange(156) for _ in range(rng.randrange(6)))}:
        army = [(rng.randrange(150), rng.randrange(1, 60)) if rng.random() < 0.4 else (-1, 0) for _ in range(7)]
        if rng.random() < 0.2:
            army[rng.randrange(7)] = (143, rng.randrange(1, 9))
        worn = [pick(rng, 0.25, (52, 65, 117, 6, 94, 95, 96, 87, 89, 20)) for _ in range(19)] if rng.random() < 0.7 else [-1] * 19
        pack = [rng.choice((7, 8, 95))] if rng.random() < 0.3 else []
        world.add_hero(number, owner=rng.randrange(-1, 4), pack=pack, sex=rng.randrange(2), army=army, worn=worn,
                       morale=rng.randrange(-3, 4), mana=rng.randrange(40))
    me = world.me
    me["owner"] = rng.randrange(4)
    me["skills"][27] = rng.randrange(4)
    world.funds = {p: [rng.choice((0, 3000, 100000)) if k == 6 else 5 for k in range(7)] for p in range(8)}
    spots = rng.sample([(x, y, z) for x in range(30, 60) for y in range(6) for z in range(2)], 12)
    world.objects[57, -1] = spots[:rng.randrange(6)]
    mines = sorted(spots[6:6 + rng.randrange(4)], key=lambda p: p[::-1])
    world.objects[53, 6] = mines
    world.mines = [dict(at=at, owner=rng.randrange(-1, 4), guards=[(1, 1)] * 7) for at in mines]
    world.robbed = [int(rng.random() < 0.2) for _ in range(8)]
    world.plans = {n: [int(rng.random() < 0.2), int(rng.random() < 0.2)] for n in world.heroes}
    world.leads = [rng.randrange(16) for _ in range(8)]
    world.lessons = [rng.randrange(4) for _ in range(4)]
    world.learned, world.deals = int(rng.random() < 0.2), rng.randrange(16) if rng.random() < 0.2 else 0
    world.cargo = [rng.randrange(3) for _ in range(8)]
    world.pools, world.altars = (rng.randrange(16) if rng.random() < 0.4 else 0 for _ in range(2))
    chambers = [rng.randrange(64) | 64 * (rng.random() < 0.15) for _ in range(4)]
    chambers[0] = code
    world.cave = [rng.randrange(1, 5), *chambers, rng.randrange(2)]
    return world


def cave_in(erm, world):
    """The variables the original keeps for the same world."""
    for i, value in enumerate(world.at):
        erm.v[998 + i] = value
    split, *chambers, beaten = world.cave
    for key, value in cave_bits(split - 1, chambers, beaten).items():
        world.bits[world.at, key] = value
    for i in range(8):
        erm.v[510 + i], erm.v[524 + i] = world.leads[i], world.robbed[i]
    for i in range(10):
        erm.v[550 + i] = 1 << i
    for number, (attack, theft) in world.plans.items():
        erm.w[number, 62], erm.w[number, 63] = (0 if attack else -1), (7 if theft else -1)
    me = world.hero
    for at, value in [*zip(LESSONS, world.lessons), *zip(CARGO, world.cargo), (61, world.deals), (68, world.learned),
                      (73, world.pools), (74, world.altars)]:
        erm.w[me, at] = value
    erm.hero = me


def cave_out(erm, world):
    """What the original changed, in the terms of the port."""
    me = world.hero
    world.cave = cave_state({k: world.bits[world.at, k] for k in "HTSNO"})
    world.leads = [erm.v[510 + i] for i in range(8)]
    world.robbed = [int(erm.v[524 + i] > 0) for i in range(8)]
    world.plans = {n: [int(erm.w[n, 62] >= 0), int(erm.w[n, 63] >= 0)] for n in world.plans}
    world.lessons = [erm.w[me, at] for at in LESSONS]
    world.cargo = [erm.w[me, at] for at in CARGO]
    world.deals, world.learned = erm.w[me, 61], erm.w[me, 68]
    world.pools, world.altars = erm.w[me, 73], erm.w[me, 74]


CAVE_FACTS = "cave leads robbed plans lessons cargo deals learned pools altars"
JOBS = {5: ("reveal", 3), 6: ("reveal", 4), 7: ("hide", 9), 8: ("hide", 16)}


def cave_port(vm, records, world, new_visit, decision):
    """The engine's part of a visit over the world: era_landmarks.cpp and era_cave.cpp."""
    me, player = world.me, world.me["owner"]
    e = new_visit(57, x=world.at[0], y=world.at[1], z=world.at[2], hero=world.hero, player=player, day=world.day,
                  expanded=1, mine=-1, victim=-1, thief=-1, loot=-1, victimStrength=32767)
    for i, mine in enumerate(world.mines):
        if mine["owner"] > 0 and mine["owner"] != player and not world.robbed[mine["owner"]]:
            e.mine, e.mineOwner = i, mine["owner"]
    priority = 0
    for number in sorted(world.heroes):
        other = world.heroes[number]
        if other["owner"] in (-1, player):
            continue
        power = sum(world.HP[unit] * count // 10 for unit, count in other["army"] if unit >= 0)
        if not world.plans[number][0] and power < e.victimStrength:
            e.victim, e.victimStrength, e.victimOwner, e.victimSex = number, power, other["owner"], other["sex"]
            e.victimName = other["name"].encode()
        if not world.plans[number][1]:
            look = records["RogueTarget"]()
            look.items[:] = other["worn"]
            found = vm.send("RogueTarget", look, slot=-1)
            if found.slot >= 0 and found.priority > priority:
                priority = found.priority
                e.thief, e.loot, e.thiefName = number, other["worn"][found.slot], other["name"].encode()
                e.lootName = f"artifact {e.loot}".encode()
    known = (e.mine, e.victim, e.thief, e.loot)
    for step in range(40):
        e.mana, e.movement, e.victory = me["mana"], me["moves"], 0
        e.wallet.resources[:7] = world.funds[player]
        e.mastery[:] = me["skills"]
        e.worn[:] = me["worn"]
        for i, item in enumerate((me["pack"] + [-1] * 64)[:64]):
            e.items[i].id = item
        for i, (unit, count) in enumerate(me["army"]):
            row = e.troops[i]
            row.unit, row.count = unit, count
            if unit >= 0:
                e.health[unit] = world.HP.get(unit, 0)
        e.state[:] = [*world.cave, 0, 0]
        for i in range(4):
            e.personal[i] = world.lessons[i]
        e.personal[4] = world.day if world.learned else 0
        e.personal[5], e.personal[6] = (world.day, world.deals) if world.deals else (world.day - 1, 15)
        e.journal.cargo[:], e.journal.pools, e.journal.altars = world.cargo, world.pools, world.altars
        e.victory = step > 0 and e.victory
        r = decision(vm, e)
        e.phase, e.memo[:] = r.phase, r.memo[:]
        if r.action == 5:
            if not world.fight(r.enemy, r.quantity):
                return True
            e.helped = world.helped and r.severity == 14
            continue
        if r.action == 8:
            assert r.search == 4 and not r.target
            objects = sorted(world.objects[57, -1], key=lambda p: p[::-1])
            e.found, e.search = bool(objects), 4
            if objects:
                e.targetX, e.targetY, e.targetZ = objects[r.pick % len(objects)]
            continue
        assert r.action in (0, 4, 12), r.action
        # What a step gives and takes.
        world.cave = list(r.state[:6])
        world.lessons, world.learned = list(r.personal[:4]), int(r.personal[4] == world.day)
        world.deals = r.personal[6] if r.personal[5] == world.day else 0
        world.cargo, world.pools, world.altars = list(r.journal.cargo), r.journal.pools, r.journal.altars
        me["morale"] = min(3, max(-3, me["morale"] + r.morale)) if r.morale else me["morale"]
        me["mana"] = r.mana
        for slot in range(19):
            if r.consume[slot]:
                me["worn"][slot] = -1
        for kind in range(7):
            world.funds[player][kind] += r.payment.change[kind]
        if r.artifact >= 0:
            assert r.stow  # line 878: HE:A#
            me["pack"].append(r.artifact)
        shown = (e.targetX, e.targetY, e.targetZ)
        after = []
        if r.job == 1:
            mine = world.mines[e.mine]
            world.robbed[mine["owner"]], mine["owner"], mine["guards"] = 1, player, [(-1, 0)] * 7
            after.append(("reveal", *mine["at"], 3))
        elif r.job == 2:
            world.plans[e.victim][0] = 1
        elif r.job == 3:
            victim = world.heroes[e.thief]
            victim["worn"][victim["worn"].index(e.loot)] = -1
            me["pack"].append(e.loot)
            world.plans[e.thief][1] = 1
        elif r.job == 4:
            world.leads[player] |= 1 << r.memo[0]
            world.log += [("reveal", *shown, 3), ("look", *shown, r.look), ("look", *world.at, 0)]
        elif r.job:
            kind, radius = JOBS[r.job]
            things = world.towns if r.job % 2 == 0 else [world.heroes[n] for n in sorted(world.heroes)]
            world.log += [(kind, *t["at"], radius) for t in things
                          if (t["owner"] == player) == (kind == "hide") and (t["owner"] >= 0 or things is world.towns)]
        text = r.prompt.decode("cp1252")
        icons = tuple((p.kind, p.id) for p in r.pictures if p.kind >= 0)
        if r.action == 12:
            world.names = {p.id: r.choices[i].value.decode("cp1252") for i, p in enumerate(r.pictures) if p.kind >= 0}
            e.choice = int(not world.choose(text, icons))
        elif text:
            world.log.append(("say", text, icons))
        world.log += after
        if r.joining:
            join(me, r.joiner, r.joining, world.log)
        if not r.action:
            assert known == (e.mine, e.victim, e.thief, e.loot)
            return False
    raise AssertionError("the visit does not end")


def adventure_cave(vm, ref, rng, cases, records, new_visit, decision):
    kinds = set()
    with vm.profile("wog_adventure_cave"):
        vm.titles["spell"] = {spell: title.encode("cp1252") for spell, title in SPELL_NAMES.items()}
        for case in range(max(cases, 64) * 8):
            erm = start(ref, CAVE)
            original = cave_world(rng, erm, case % 128)
            port = twin(original)
            for name in CAVE_FACTS.split():
                setattr(port, name, copy.deepcopy(getattr(original, name)))
            port.HP = original.HP
            erm.world = original
            erm.call("WOG_30_Initialization")
            cave_in(erm, original)
            drawn = dice(erm, rng)
            erm.trigger("OB", 63, 57)
            cave_out(erm, original)
            port.script = list(original.script)
            lost = original.me["owner"] < 0
            try:
                play(vm, port, drawn, lambda: cave_port(vm, records, port, new_visit, decision), lost)
                compare(original, port)
                for name in CAVE_FACTS.split():
                    same(getattr(original, name), getattr(port, name), name)
                notes = records["HeroNotes"]()
                notes.lessons[:], notes.cargo[:] = port.lessons, port.cargo
                lines = [line.value.decode("cp1252") for line in vm.send("HeroNotes", notes).lines]
                assert set(original.notes.values()) <= set(lines), (original.notes, lines)
            except AssertionError as error:
                error.add_note(f"case {case}, cave {original.cave}, original log {original.log}")
                raise
            kinds.update(entry[1] for entry in original.log if entry[0] == "say")
            cave_goods(vm, rng, start(ref, CAVE), records)
            cave_mornings(vm, rng, start(ref, CAVE), records)
    print(f"Adventure cave: {len(kinds)} different messages, all as the original shows them")


def cave_goods(vm, rng, erm, records):
    """Sell the finds of the caves, and dig at the obelisks the rogues named."""
    original = Original(rng)
    original.hero, original.markets = rng.randrange(156), rng.random() < 0.7
    original.human = rng.random() < 0.7
    original.add_hero(original.hero, owner=rng.randrange(8))
    owner = original.me["owner"]
    original.funds = {owner: [0] * 7}
    cargo = [rng.randrange(3) for _ in range(8)]
    leads = rng.randrange(16)
    spots = sorted(rng.sample([(x, y, z) for x in range(9) for y in range(3) for z in range(2)], rng.randrange(1, 7)),
                   key=lambda p: p[::-1])
    original.objects[57, -1] = spots
    site = rng.choice((57, 88, 89, 90, 112, 113, 98, 95, 23, 51, 47))
    here = rng.randrange(len(spots))
    for i, value in enumerate(spots[here]):
        erm.v[998 + i] = value
    erm.world = original
    erm.call("WOG_30_Initialization")
    for i, at in enumerate(CARGO):
        erm.w[original.hero, at] = cargo[i]
    erm.v[510 + owner] = leads
    drawn = dice(erm, rng)
    if site != 57:
        erm.hero = -1
        erm.trigger("OB", site)
        sale = records["AdventureEnter"](market=original.markets)
        sale.visit.object, sale.visit.human = site, original.human
        sale.cargo[:] = cargo
        r = vm.send_one("wog_adventure_cave", "AdventureEnter", sale, enemy=-1)
        log, gold = [], 0
        text = lambda name: getattr(r, name).decode("cp1252")
        if r.cargo:
            assert r.cargo == cargo[r.item] and r.ask == original.human
            sold = not r.ask or original.log[0][-1]
            if r.ask:
                log.append(("ask", text("text"), (), original.log[0][-1]))
                log.append(("say", text("found"), ((6, r.payment.change[6]),)) if sold else ("say", text("declined"), ()))
            if sold:
                gold = r.payment.change[6]
                cargo[r.item] -= r.cargo
        same(original.log, log, f"sale at {site}")
        same(original.funds[owner][6], gold, "gold")
        same([erm.w[original.hero, at] for at in CARGO], cargo, "cargo")
    elif original.human:
        erm.trigger("OB", 57, -1)
        with vm.draws(*(value for _, _, value in drawn)) as ranges:
            r = vm.send("CaveTrail", records["CaveTrail"](obelisks=len(spots), here=here + 1, leads=leads),
                        leads=leads, prizes=(-1, -1))
        same([(low, high) for low, high, _ in drawn], [tuple(x) for x in ranges], "draws")
        icons = ((6, r.gold), (8, r.prizes[0]), (8, r.prizes[1])) if r.gold else ()
        same(original.log, [("say", r.prompt.decode("cp1252"), icons)] if r.prompt else [], "obelisk")
        same(original.me["pack"], [i for i in r.prizes if i >= 0], "treasure")
        same((erm.v[510 + owner], original.funds[owner][6]), (r.leads, r.gold), "leads and gold")


def cave_mornings(vm, rng, erm, records):
    """The first day, and what the owner of an attacked or robbed hero reads."""
    original = Original(rng)
    original.human = rng.random() < 0.8
    victim, buyer = rng.sample(range(156), 2)
    original.add_hero(victim, owner=rng.randrange(3))
    original.add_hero(buyer, owner=3)
    owner = original.heroes[victim]["owner"]
    attacked, lost, player = rng.random() < 0.5, rng.choice((-1, 7, 87)), rng.randrange(3)
    pools = rng.randrange(1, 16)
    erm.world, erm.day = original, rng.randrange(1, 30)
    original.objects[63, 57] = [(4, 5, 1)]
    erm.v[600] = 1
    drawn = dice(erm, rng)
    erm.call("WOG_30_Initialization")
    erm.call("WOG_30_InitializeACave", loop=1)
    with vm.draws(*(value for _, _, value in drawn)) as ranges:
        made = vm.send("SiteStart", records["SiteStart"](site=57))
    same([(low, high) for low, high, _ in drawn], [tuple(x) for x in ranges], "draws of the first day")
    same(cave_state({k: original.bits[(4, 5, 1), k] for k in "HTSNO"}), list(made.state[:6]), "new cave")

    for at, value in ((62, buyer if attacked else -1), (63, lost), (73, pools), (74, pools)):
        erm.w[victim, at] = value
    erm.call(752, [player], victim)
    # Follow the same private turn and prompt steps the host dispatches.
    morning = records["Turn"](phase=1, player=player, interactive=original.human, weekday=(erm.day-1) % 7 + 1)
    morning.contracts.active = True
    def advance():
        reply = vm.send_one("wog_adventure_cave", "Turn", morning)
        morning.step = reply.step
        return reply
    if erm.day % 7 == 1:
        assert advance().resolve == 1
    assert advance().walk == 8
    news = []
    if owner == player:
        morning.subject, morning.step = 1, 0
        morning.hero.id, morning.hero.placed = victim, True
        morning.hero.name = original.heroes[victim]["name"].encode()
        morning.army[0].unit, morning.army[0].count = 0, 3
        morning.contracts.buyer = buyer + 1 if attacked else 0
        morning.contracts.customer = original.heroes[buyer]["name"].encode()
        morning.contracts.stolen = max(lost, 0)
        for _ in range(5):
            request = advance()
            if request.prompt.kind:
                icons = tuple((p.kind, p.number) for p in request.prompt.pictures[:request.prompt.count])
                news.append(("say", request.prompt.text.decode("cp1252"), icons))
            elif request.resolve == 2:
                p = request.hero.prize
                assert p.kind == 6 and morning.contracts.buyer
                news.append(("fight", p.id, p.amount, original.script[0][1]))
                morning.contracts.buyer = 0
            elif request.resolve == 3:
                assert morning.contracts.stolen
                morning.contracts.stolen = 0
            if not request.step:
                break
        assert not morning.contracts.stolen and not morning.contracts.buyer
    same(original.log, news, "news")
    same(erm.w[victim, 73], 0 if erm.day % 7 == 1 else pools, "pools")
