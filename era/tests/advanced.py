"""Run rules of "advanced classes skills.erm" in the original and in the port."""
import re
from pathlib import Path
from types import SimpleNamespace

from erm import Delta, Erm, Ref
import schema

records = {}
SCRIPT, FOLDER = "advanced classes skills.erm", "Advanced Classes Mod/Data/s"
SETS = ((161, 162, 169), (163, 168, 165), (164, 166, 167))
# The names under which the original keeps the class of a commander (lines 18101 to 18129).
CLASSES = dict(enumerate("Fighter Ranger Defender Caster Supporter Leader Scout Undead FireMage".split(), 1))
CLASSES |= dict(enumerate("Dragonslayer Sniper Retaliator ArchMage Constructor King Prospector Lich Vampire".split(), 11))
CLASSES |= dict(enumerate("Paladin Marksmen Avenger Warden Arcanist General Lancer Necromant Ancient".split(), 21))
COLORS = {name: int(code) for name, code in re.findall(
    r"(\w+)=(\d+)", re.search(r"local colors[^=]*= \{(.*?)\n\}", (Path(schema.__file__).parent / "scripts/text.luau").read_text(), re.S)[1])}
GROWN = "Attack Defense Damage Health Speed SpellDmg Passive Aura".split()


class Facts:
    """What the rules ask about a hero and the commander."""
    def __init__(self, hero):
        self.hero, self.human = hero, True
        self.level, self.officer, self.gear, self.abilities = 1, 1, [-1]*6, 0
        # Pieces on the hero and in the backpack.
        self.worn, self.packed, self.log, self.faction = {}, {}, [], 0
        self.name, self.experience, self.troops, self.kinds = "Solmyr", 0, [], {}
        self.spell_level, self.answers = [1]*70, []
        # Dynamic arrays by number, and what a window shows by item and command.
        self.arrays, self.items = {}, {}
        self.skills, self.funds = [0]*28, [0]*8

    @property
    def gold(self):
        return self.funds[6]

    @gold.setter
    def gold(self, amount):
        self.funds[6] = amount

    def HE(self, erm, params, op, args):
        if params[0] not in (self.hero, -1) and op in "OE":
            # Somebody of another player.
            args[-1 if op == "O" else 1].set(-1)
            return
        assert params[0] in (self.hero, -1), params
        if op == "A" and erm.value(args[0]) == 2:
            item, both = erm.value(args[1]), (self.packed, self.worn)
            for target, count in zip(args[2:], (sum(d.get(item, 0) for d in both), self.worn.get(item, 0))):
                if isinstance(target, Ref):
                    target.set(count)
        elif op == "A" and args[0] < 0:
            # Every copy goes, also those in the backpack.
            self.log.append(("take", -args[0]))
            self.worn.pop(-args[0], None)
            self.packed.pop(-args[0], None)
        elif op == "A":
            self.log.append(("give", args[0]))
            self.packed[args[0]] = self.packed.get(args[0], 0)+1
        elif op == "E" and len(args) == 1:
            self.log.append(("experience", args[0]))
        elif op == "E":
            if isinstance(args[0], Ref):
                args[0].set(self.experience)
            args[1].set(self.level)
        elif op == "B":
            args[1].set(self.name)
        elif op == "C" and args[0] == 0 and isinstance(args[2], Ref):
            for target, value in zip(args[2:], self.troops[args[1]]):
                target.set(value)
        elif op == "C" and args[0] == 0:
            self.log.append(("troop", args[1], args[3]))
        elif op == "C":
            self.log.append(("join", *args[1:3]))
        elif op == "W":
            self.log.append(("movement", args[0]))
        elif op == "R":
            self.log.append(("fortune", *args))
        elif op == "O":
            args[0].set(3)
        elif op == "N":
            args[0].set(self.hero)
        elif op == "S":
            args[1].set(min(self.skills[args[0]], 3))
        elif op == "F":
            self.log.append(("primary", *args))
        elif op == "X":
            pass    # the specialty, which only the lines after it name
        else:
            raise NotImplementedError(f"HE:{op}")

    def CO(self, erm, params, op, args):
        assert params == [self.hero]
        first = erm.value(args[0])
        if op == "X" and first == 2:
            args[1].set(self.officer)
        elif op == "A" and first == 3:
            args[2].set(self.gear[erm.value(args[1])])
            args[3].set(0)
        elif op == "B" and first == 1:
            args[2].set(self.abilities >> erm.value(args[1]) & 1)
        elif op == "T":
            args[0].set(self.faction)
        else:
            raise NotImplementedError(f"CO:{op}")

    def OW(self, erm, params, op, args):
        if op == "C":
            for target in args:
                target.set(3)
            return
        if op == "R" and args[0] not in (3, -1):
            self.log.append(("other", args[0], args[1], args[2]))
            return
        assert args[0] in (3, -1)
        if op == "I":
            args[1].set(int(not self.human))
        elif op == "R" and isinstance(args[2], Ref):
            args[2].set(self.funds[args[1]])
        elif op == "R" and isinstance(args[2], Delta):
            self.funds[args[1]] += args[2]
        else:
            raise NotImplementedError(f"OW:{op}")

    def SN(self, erm, params, op, args):
        if op == "P":
            self.log.append(("sound", args[0]))
        elif op == "T":
            # A resource without a price has no line, and there is no upgrade 24. Then the key itself is the text.
            text = erm.language.get(args[0], args[0])
            assert text != args[0] or re.search(r"\.resources\.|\.upgrades\.24\.", text), text
            for name, value in zip(args[2::2], args[3::2]):
                text = text.replace(f"@{name}@", str(erm.value(value)))
            args[1].set(text)
        elif op == "I":
            args[1].set(erm.fill(args[0], erm.frame))
        elif op == "H":
            assert args[0] == "secskill" and erm.value(args[2]) == 0
            args[3].set(erm.strings[199100+args[1]])
        elif op == "D":
            pass    # redraws the screen
        elif op == "K":
            text, place, letter = args[0].of, *(args[1:] if len(args) == 3 else (None, None))
            if letter is None:
                args[1].set(len(text))
            elif isinstance(letter, Ref):
                letter.set(text[place.of if isinstance(place, Ref) else place])
            else:
                args[0].set(text[:place.of] + letter + text[place.of+1:])
        elif op in "MV":
            array, value = self.arrays[args[0]], erm.value
            if len(args) == 2:
                args[1].set(len(array))
            for i, item in enumerate(args[2:], args[1] if len(args) > 2 else 0):
                if isinstance(item, Ref):
                    item.set(array[i])
                else:
                    array[i] = value(item)
        else:
            raise NotImplementedError(f"SN:{op}")

    def SS(self, erm, params, op, args):
        assert op == "L"
        args[0].set(self.spell_level[params[0]])

    def DL(self, erm, params, op, args):
        assert op == "A"
        self.items[args[0], args[1]] = args[2]

    def CA(self, erm, params, op, args):
        assert params == [-1] and op == "T"
        args[0].set(self.faction)

    def ask(self, text, icons):
        self.log.append(("ask", text))
        return self.answers.pop(0)

    def UN(self, erm, params, op, args):
        assert op in "PRN"
        if op == "P":
            args[1].set(0)
        elif op == "N":
            assert erm.value(args[0]) == 3
            erm.write("z", 3, f"Unit {args[2]}", None)

    def BA(self, erm, params, op, args):
        assert op == "H"
        args[1].set(-2 if args[0] else self.hero)

    def MA(self, erm, params, op, args):
        level, living = self.kinds[args[0]]
        args[1].set({"L": level, "X": 16*living}[op])

    def function(self, erm, name, params):
        if name in ("NewIntArray", "NewStrArray"):
            size, target = (0, params[0]) if isinstance(params[0], Ref) else params
            target.set(len(self.arrays)+1)
            self.arrays[len(self.arrays)+1] = [0]*size
        elif name == "Array_Fill":
            self.arrays[params[0]][:] = [params[1]]*len(self.arrays[params[0]])
        elif name == "Array_Push":
            self.arrays[params[0]] += params[1:]
        elif name == "Array_CountValue":
            params[2].set(self.arrays[params[0]].count(params[1]))
        elif name == "acm_GetSecSkillLevel":
            params[2].set(self.skills[params[1]])
        else:
            self.log.append((name, *(erm.value(p) for p in params)))


def drawn(text):
    """A text of the original with its tags as scripts/text.luau gives them to the font."""
    out, colors = [], 0
    for tag, letter in re.findall(r"\{~([^{}]*)\}|(.)", text, re.S):
        if letter:
            # A single brace too ends a color, but font.cpp sees to that.
            out.append(letter)
        elif tag[:1] == ">":
            name, frame = tag[1:].split(":")
            out.append(f"[{name}:0:{frame}]")
        elif tag:
            n = COLORS[tag.lower()]
            colors += 1
            out.append(chr(14+n) if n < 17 else chr(n-16) if n < 19 else
                       "\x03" + chr(7+(n-19)//4) + chr(7+(n-19)//2 % 2) + chr(7+(n-19) % 2))
        elif colors:
            colors -= 1
            out.append("\x1f")
    return "".join(out).encode("cp1252")


def seen(text):
    """font.cpp ends a color at a brace and at the byte of "{~}" alike."""
    return text.replace(b"}", b"\x1f")


def original(ref, *without):
    """The script, with the named functions left to Facts.function."""
    erm = Erm(ref.root)
    erm.load(SCRIPT, FOLDER)
    erm.source = (erm.root / FOLDER / SCRIPT).read_bytes().decode("latin1")
    for name in without:
        del erm.triggers["FU", name]
    return erm


def outputs(erm, first, count):
    return [Ref(erm, "v", first+i) for i in range(count)]


def officer(rng):
    """A hero with a commander, for both sides."""
    e = records["OfficerCareer"]()
    h, n = e.leader, e.npc
    h.hero = rng.choice((4, 36, 105, 128, rng.randrange(156)))
    h.human, n.status, h.level = 1, 1, rng.randint(1, 100)
    h.commander, n.level = rng.choice((0, *CLASSES)), rng.randrange(75)
    limit = 3*(n.level+1)+17
    h.kills = rng.choice((0, limit//2, limit//2+1, limit-1, limit, limit+15, limit+30, rng.randrange(400)))
    n.abilities = rng.randrange(32768)
    n.equipment[:] = [rng.choice((-1, -1, 146, 149, 150, 152, 153, 155)) for _ in range(6)]
    e.opal, e.pendant = rng.choice((0, 0, 3)), rng.choice((0, 5, 40))
    if h.commander == 29:
        e.ancient[:] = [rng.randrange(60) for _ in range(8)]
        e.inherited = rng.choice((0, 5, 7))
    for item in (50, 54, 151, 153, 155, 161, 162, 163, 164, 165, 166, 167, 168, 169):
        # Only the presence of a worn item contributes to the commander.
        count = rng.choice((0, 0, 0, 1, 1, 2))
        h.worn[item] = count > 0
    return e


def enlist(erm, facts, e, setting):
    """Put the hero of the event into the variables of the script."""
    h, n, id = e.leader, e.npc, e.leader.hero
    facts.hero, facts.human, facts.level, facts.officer = id, h.human, h.level, n.level+1
    facts.gear, facts.abilities = list(n.equipment), n.abilities
    facts.worn = {i: 1 for i in range(171) if h.worn[i]}
    word = lambda name, value: erm.write("i", name, value, None)
    if h.commander:
        word(f"Commander_{CLASSES[h.commander]}_{id}", 1)
    word(f"Commander_Kill_Counter_{id}", h.kills)
    word(f"Commander_Opal_SpellDmg_{id}", e.opal)
    word(f"ACM_Com{id}_Artifact_150", e.pendant)
    word(f"Commander_{id}_Ancient_Supporter", int(e.inherited == 5))
    word("acm_Weak_Commanders", int(bool(setting & 128)))
    for name, value in zip(GROWN, e.ancient):
        word(f"Ancient_Commander_{name}_{id}", value)


def masteries(erm, hero, second=0):
    """Check_Com_Masteries: x2 to x14."""
    out = outputs(erm, 1, 13)
    erm.call("Check_Com_Masteries", [hero, *out, 0, second])
    return [r.of for r in out]


class Figures(Facts):
    """The window of a commander. "primary" are its numbers before skills and artifacts."""
    # 11663 writes the first two rows and the last one into the table of the program (0x7A1B88).
    TABLE = ((3, 7, 12, 18, 25), (3, 7, 12, 18, 25), (10, 25, 45, 70, 100), (10, 25, 45, 70, 100), (1, 3, 6, 14, 29), (1, 2, 3, 4, 6),
             (5, 10, 15, 25, 35))

    def CO(self, erm, params, op, args):
        first = erm.value(args[0])
        if op == "P" and isinstance(args[1], Ref):
            args[1].set(self.primary[first])
        elif op == "P":
            self.primary[first] = args[1]
        elif op == "S":
            args[1].set(self.ranks[min(first, 6)])
        elif op == "A":
            args[2].set(self.gear[erm.value(args[1])])
            args[3].set(self.battles[erm.value(args[1])])
        else:
            super().CO(erm, params, op, args)

    def HE(self, erm, params, op, args):
        if op == "F":
            for target, value in zip(args, self.stats):
                target.set(value)
        else:
            super().HE(erm, params, op, args)

    def shown(self):
        """NPC::CalcSkill, with the two fixes of "game bug fixes extended.dll" for Slava's Ring."""
        out, ring = [], 155 in self.gear
        for i, (value, row, rank) in enumerate(zip(self.primary, self.TABLE, self.ranks)):
            grow = lambda n: value*n//100 if i in (2, 3) else n
            if rank and not (ring and rank < 2):
                value += grow(row[rank-1])
            for slot, (item, won) in enumerate(zip(self.gear, self.battles)):
                if item == 155 and self.gear.index(155) == slot:
                    value += grow(row[1])*(rank < 2)
                elif item in (146, 147, 148, 150, 151, 154):
                    of = {146: (0, 5+won//6), 154: (1, 5+won//6), 147: (2, 12+won), 148: (3, 12+won), 150: (4, 1+won//10),
                          151: (5, 1+won//10)}[item]
                    value += grow(of[1])*(of[0] == i)
            out.append(value)
        return out


def figures(vm, erm, rng, e, setting):
    """The numbers in the window of a commander, line 11579."""
    facts, n, h = erm.world, e.npc, e.leader
    facts.__class__ = Figures
    n.skills[:] = [rng.randrange(6) for _ in range(6)]
    n.resistanceRank = rng.randrange(6)
    n.stones[:] = [rng.choice((0, 0, 1, 3)) for _ in range(4)]
    n.equipment[:] = facts.gear = [rng.choice((-1, 146, 147, 148, 150, 151, 154, 155)) for _ in range(6)]
    n.battles[:] = facts.battles = [rng.choice((0, 5, 60, 500)) for _ in range(6)]
    h.primary[:] = facts.stats = [rng.choice((0, 3, 20, 99)) for _ in range(4)]
    enlist(erm, facts, e, setting)
    r = vm.send("OfficerCareer", e)
    facts.ranks = [*n.skills, n.resistanceRank]
    facts.skills = list(h.career.skills)
    for step in range(2):
        erm.write("i", f"H3_Resistance_{step}_Hero{h.hero}", int(h.career.skills[26] > 3+step), None)
    facts.primary = [5+n.stones[1], 5+n.stones[2], 40+20*n.level, 12+4*n.level, 1+n.stones[0], 4+n.stones[3], 5]
    t = records["CommanderStats"](hero=h.hero, npc=n, context=1, heroAttack=h.primary[0], heroDefense=h.primary[1],
                                  heroResistance=h.career.skills[26], axe=rng.randrange(300),
                                  boots=rng.randrange(300), shield=rng.randrange(300))
    for item, won in (146, t.axe), (151, t.boots), (154, t.shield):
        erm.write("i", f"ACM_Com{h.hero}_Artifact_{item}", won, None)
    o = t.officer
    o.hero, o.level, o.magic, o.kills, o.path, o.master, o.constant = h.hero, n.level+1, n.skills[4], h.kills, h.commander, r.master, r.constant
    o.traits[:], o.dwarf, o.golem = r.traits, r.dwarf, r.golem
    plain = vm.send("CommanderStats", records["CommanderStats"](npc=n), spell=-1, additional=-1)
    # Without the window the numbers are those of the game.
    assert [plain.attack, plain.defense, plain.hp, plain.high, plain.power, plain.speed, plain.resistance][:4] == facts.shown()[:4]
    erm.at(11579)
    s, want = vm.send("CommanderStats", t, spell=-1, additional=-1), facts.shown()
    assert (s.attack, s.defense, s.hp, s.high, s.speed, s.resistance) == (
        max(0, want[0]), max(0, want[1]), want[2], want[3], min(99, want[5]), min(100, want[6])), (
        list(r.traits), list(n.skills), facts.gear, facts.battles, facts.stats, (s.attack, s.defense, s.hp, s.high, s.speed, s.resistance), want)


def officers(vm, ref, rng, cases):
    """The class of a commander: its numbers, how it grows and its secrets."""
    erm = original(ref, "ACM_Select_Commander_Role", "ACM_Select_Commander_Role_Upg")
    for setting in (0, 128):
        with vm.profile("wog_commanders", f"advanced_classes {setting}"):
            for _ in range(cases):
                e = officer(rng)
                erm.reset()
                erm.world = facts = Facts(0)
                enlist(erm, facts, e, setting)
                id, h = e.leader.hero, e.leader
                master, kills, limit, path, *traits, constant = masteries(erm, id)
                dwarf, golem = masteries(erm, id, 1)[4:6]
                r = vm.send("OfficerCareer", e)
                assert (kills, path) == (h.kills, h.commander)
                assert (r.master, r.maximum, r.constant, r.dwarf, r.golem) == (master, limit, constant, dwarf, golem)
                assert list(r.traits) == traits, (h.commander, list(r.traits), traits)

                # One more counted stack, lines 11946 to 11988.
                g = records["OfficerGrowth"](path=path, kills=min(kills, 9999), maximum=limit, answer=-1,
                                             credits=rng.randrange(6), unlock=rng.randrange(4))
                erm.assoc["i", "Commander_Round_Counter"] = g.credits
                erm.assoc["i", "Ancient_Unlocked"] = g.unlock >> 1
                erm.assoc["i", "battle_isVisible"] = 1
                values, ranges = feed(erm, rng)
                before = {name: erm.read("i", f"Ancient_Commander_{name}_{id}", None) for name in GROWN}
                facts.log = []
                erm.call("ACM_Com_Kill_Counter_Fkt", [id])
                with vm.draws(*values, above=True) as drawings:
                    r = vm.send("OfficerGrowth", g, step=0)
                assert [(0, high-low) for low, high in drawings] == ranges, (path, g.kills, limit, drawings, ranges)
                assert r.kills == erm.read("i", f"Commander_Kill_Counter_{id}", None) and r.path == path
                assert r.counted == (r.kills > g.kills) == (("sound", "MAGCHDRN") in facts.log)
                grown = [erm.read("i", f"Ancient_Commander_{name}_{id}", None) - before[name] for name in GROWN]
                assert grown == [r.amount if i == r.gain else 0 for i in range(8)]
                asked = {"ACM_Select_Commander_Role": "first", "ACM_Select_Commander_Role_Upg": "promotion"}
                steps = [asked[one[0]] for one in facts.log if one[0] in asked]
                assert steps == [schema.officerStep.names.split()[r.step]][:r.step > 0]
                figures(vm, erm, rng, e, setting)
    with vm.profile("wog_commanders", "advanced_classes"):
        # A choice of the player, lines 12541 and 36490. A promotion starts the count again.
        for step, answer in [(1, i) for i in (-1, 1, 5, 9)] + [(2, i) for i in (-1, 11, 18, 25, 29)]:
            g = records["OfficerGrowth"](kind=1, step=step, path=4*(step == 2), kills=30, maximum=60, answer=answer)
            r = vm.send("OfficerGrowth", g)
            assert (r.path, r.kills) == ((answer, 0 if step == 2 else 30) if answer > 0 else (g.path, 30))
            assert schema.officerStep.names.split()[r.step] == ("passive" if answer == 25 else "nothing")
        # A computer's hero trains the commander with each level, lines 12758 to 12821.
        trains = [int(one[2].rsplit(":", 1)[1]) for one in erm.triggers["HL", -1] if any("^Commander_Lancer_" in text for text, _ in one[1])]
        for _ in range(cases):
            e = officer(rng)
            e.leader.level = rng.choice((5, 6, 19, 20, 20, 20, 21, 50, 51))
            erm.reset()
            erm.world = facts = Facts(0)
            enlist(erm, facts, e, 0)
            facts.human = False
            id = e.leader.hero
            kills, limit, path = masteries(erm, id)[1:4]
            g = records["HeroLevel"](phase=1, hero=id, level=e.leader.level, owned=True, started=True,
                                     career=True, leader=e.leader, officer=e.npc)
            g.leader.human = False
            values, ranges = feed(erm, rng)
            erm.at(*trains)
            training = 6 <= g.level <= 50
            # The same lesson then tries machine upgrades. With no relevant
            # skill, every attempt at upgrade 12 fails and asks for another.
            machine = g.level if training else 0
            with vm.draws(*values, *([0] * machine), above=True) as drawings:
                r = vm.send_one("advanced_classes", "HeroLevel", g).officer
            about = path, kills, limit, g.level, values
            assert [(0, high-low) for low, high in drawings] == ranges + [(0, 23)] * machine, (about, drawings, ranges)
            after = masteries(erm, id)
            assert bool(r.train) == training
            learned = (r.kills, r.path) if r.train else (kills, path)
            assert learned == (after[1], after[3]), (about, learned, after[1], after[3])
        # Human classes are chosen from the Commander page. A leader without
        # a Commander can still draw the machine lessons but no class or coin.
        g = records["HeroLevel"](phase=1, level=6, owned=True, started=True, career=True, human=True)
        g.leader.human, g.leader.level, g.officer.status = True, 6, 1
        with vm.draws():
            assert not vm.send_one("advanced_classes", "HeroLevel", g).officer.train
        g.leader.human, g.human, g.officer.status = False, False, 0
        with vm.draws(*([0] * 6)):
            assert not vm.send_one("advanced_classes", "HeroLevel", g).officer.train
        secrets(vm, erm, ref, rng, cases)
        commander_spells(vm, erm, rng, cases)


def machines(erm, facts, e):
    """The war machines of the hero of an event for the script. Returns the names of the upgrades."""
    h = e.leader
    names = re.findall(r"\^(\w+)_%\(heroId:x\)\^", erm.source)[:24]
    assert len(set(names)) == 24
    facts.hero, facts.human, facts.level = h.hero, h.human, h.level
    facts.skills = list(h.career.skills)
    facts.worn = {i: 1 for i in range(171) if h.worn[i]}
    for name, level in zip(names, e.plan.levels):
        erm.write("i", f"{name}_{h.hero}", level, None)
    for skill, name in (10, "Ballistics"), (20, "Artillery"), (27, "First Aid"):
        for step in range(2):
            erm.write("i", f"H3_{name}_{step}_Hero{h.hero}", int(facts.skills[skill] > 3+step), None)
    erm.write("i", f"Ultimate_Maintain_Eff_{h.hero}", e.plan.maintained, None)
    erm.write("i", f"Ultimate_MR_Eff_{h.hero}", e.plan.resisted, None)
    return names


def machine_card(records, leader, plan, index=0, mana=0, maximum=0):
    control = schema.records["HeroCommand"]["control"].names.split().index("artifact")
    click = records["HeroCommand"](hero=leader.hero, control=control, slot=13+index, down=True, right=True, held=-1)
    click.artifact.item = (4, 5, 6, 3)[index]
    click.artifact.gear = records["GearDetails"](present=True, leader=leader, plan=plan, mana=mana, maximum=maximum)
    return click


def engineer(rng, e):
    h = e.leader
    h.hero = rng.choice((6, 54, 81, 97, rng.randrange(156)))
    h.level = rng.choice((5, 6, 50, 51, rng.randint(1, 110)))
    share = rng.choice((0.1, 0.3, 0.6))
    h.career.skills[:] = [rng.randint(1, 5) if rng.random() < share else 0 for _ in range(28)]
    e.plan.levels[:] = [rng.choice((0, 0, 1, 1, 2, 2, 3)[:rng.choice((6, 7))]) for _ in range(24)]
    e.plan.maintained, e.plan.resisted = rng.randrange(40), rng.randrange(40)
    for item in (142, 45, 42, 61, 65, 49, 50, 51, 108, 46, 47, 48):
        count = rng.choice((0, 1, 1, 2))
        h.worn[item] = count > 0


class Opener(Facts):
    """A hero before a battle, with what it knows and is good at."""
    def HE(self, erm, params, op, args):
        if op == "M":
            args[1].set(self.known[args[0]-15])
        elif op == "X":
            for target, value in zip(args, self.special):
                target.set(value)
        elif op == "F":
            for target, value in zip(args, self.primary):
                target.set(value)
        else:
            super().HE(erm, params, op, args)


def charge_artillery(erm, e):
    """Project the missing five-point charge into the original damage and healing calculations."""
    if e.leader.career.skills[20] == 2:
        # 18891 adds this term directly, before Arlach checks his efficiency.
        # Leave the skill and the independent artillery damage multiplier alone.
        erm.write("i", f"Ultimate_Maintain_Eff_{e.leader.hero}", e.plan.maintained - 5, None)


def opening(vm, erm, rng):
    """The spell of an Arcane Prophet (8187), the shot of Artillery (5975) and the bolt of Eagle Eye (5097)."""
    erm.reset()
    e, facts = records["BattleTraining"](), Opener(0)
    engineer(rng, e)
    machines(erm, facts, e)
    h, pieces = e.leader, (4, 5, 52, 53, 60, 63, 64, 65, 73, 74, 75, 138, 142)
    id, level = h.hero, h.level
    adventurer(rng, erm, facts, h, pieces, [id])
    h.level = facts.level = level
    facts.worn = {i: 1 for i in range(171) if h.worn[i]}
    h.primary[:] = facts.primary = [rng.choice((0, 1, 7, 99)) for _ in range(4)]
    facts.known = e.knownDamage[:] = [rng.randrange(2) for _ in range(9)]
    facts.special = e.specialtyKind, e.specialtySubject = rng.choice(((0, 20), (1, 2), (1, 146), (3, 15), (3, 146)))
    for skill, name in ((11, "Eagle Eye"), (20, "Artillery")):
        rank = h.career.skills[skill] = facts.skills[skill] = rng.randrange(6)
        for step in range(2):
            erm.write("i", f"H3_{name}_{step}_Hero{id}", int(rank > 3+step), None)
    erm.world = facts
    values, ranges = feed(erm, rng, (0, 1, 2, 3, 4, 5, 6))
    if erm.read("i", f"Grandmaster_Mage_Hero{id}", None):
        erm.call("Mage_Skill_Fkt_1", [id, 1])
    with vm.draws(*values, above=True) as drawings:
        r = vm.send("BattleTraining", e)
        assert [(0, high-low) for low, high in drawings] == ranges, (drawings, ranges)
    word = lambda name: erm.read("i", f"{name}{id}", None)
    assert (r.foresight.spell, r.foresight.power) == (word("Arcane_Prophet_Spell_"), word("Arcane_Prophet_Spell_Damage")), values
    charge_artillery(erm, e)
    low, high = outputs(erm, 1, 2)
    erm.call("acm_Hero_GetArtilleryMinMaxDamage", [id, low, high])
    shoots = facts.skills[20] > 0 and 4 in facts.worn
    assert (r.volleyMin, r.volleyMax) == ((low.of, high.of) if shoots else (0, 0)), (facts.worn, facts.skills[20], facts.special)
    erm.random = lambda low, high: 0
    erm.call("Magic_Artillery_Shoot1", [0, id, 1])
    bolts = [(r.boltBase+roll)*r.boltTimes*r.efficiency//100 for roll in (0, 49)]
    assert bolts == [word("EagleEye_Low_Damage_Hero"), word("EagleEye_High_Damage_Hero")] or not facts.skills[11] and bolts == [0, 0]


def engineering(vm, ref, rng, cases):
    """The war machines: their upgrades at the masters and at a new level, their efficiency and shots."""
    erm = original(ref, "uwm_Upgrade_LevelData", "acm_GetSecSkillLevel", "uwm_TownMgr_RedrawResourcePanel", "uwm_DlgItem_Show")
    after = original(ref, "Intelligence_Set_Spell_Points", "ACM_GenerateRandomSpell")
    with vm.profile("advanced_classes"):
        goblin_rewards(vm, after)
        for _ in range(cases):
            opening(vm, erm, rng)
            tent(vm, after, rng)
            care(vm, after, rng)
            e = records["BattleTraining"]()
            engineer(rng, e)
            erm.reset()
            erm.world = facts = Facts(0)
            machines(erm, facts, e)
            id, rate = e.leader.hero, Ref(erm, "v", 1)
            erm.call("ACM_Warmachine_Efficiency", [id, rate])
            # Undo the original shot cost (18915), then include the second
            # Advanced shot. Line 6103 tests Arlach's remaining efficiency.
            raw = rate.of + 5 * erm.read("i", "Total_Ballista_Shots", None)
            base = few(erm, id) + int(e.leader.career.skills[20] == 2)
            extra = lambda n: sum(n >= threshold for threshold in (195, 295, 395)) if id == 81 else 0
            efficiency = raw - 5 * (base + extra(raw - 5 * base))
            shots = base + extra(efficiency)
            r = vm.send("BattleTraining", e)
            assert (r.efficiency, r.shots) == (efficiency, shots)
            card = vm.send_one("advanced_classes", "HeroCommand", machine_card(records, e.leader, e.plan))
            assert schema.records["HeroCommandResult"]["action"].names.split()[card.action] == "notice"
            assert card.prompt.startswith(b"\n\n  Number of ballista shots in combat: {%d}\n\n" % shots)
            upgrades = card.prompt.splitlines()[4:]
            assert len(upgrades) == 6 and all(line.startswith(b"  ") and line.endswith(b"\x1f") for line in upgrades)
        for _ in range(cases):
            workshop(vm, erm, rng)
        for _ in range(cases):
            machine_lesson(vm, erm, rng)


class Helper(Facts):
    """A hero with machines, a stack that the tent treats, and what the goblins may find."""
    spells = ()

    def BA(self, erm, params, op, args):
        if op == "H":
            args[1].set(self.hero)
        elif op == "Q":
            args[0].set(0)
        elif op == "O":
            for target in args:
                target.set(3)
        else:
            raise NotImplementedError(f"BA:{op}")

    def BM(self, erm, params, op, args):
        if op == "G":
            args[1].set(0)
            args[2].set(self.stack["G"])
        elif isinstance(args[0], Ref):
            args[0].set(self.stack[op])
        else:
            self.stack[op] = args[0] + self.stack[op]*isinstance(args[0], Delta)

    def SN(self, erm, params, op, args):
        if op == "H" and args[0] == "monname":
            args[3].set("First Aid Tent" if erm.value(args[1]) == 147 else f"Creature {args[1]}")
        else:
            super().SN(erm, params, op, args)

    def BU(self, erm, params, op, args):
        if op == "M":
            self.log.append(("note", args[0]))

    def MM(self, erm, params, op, args):
        assert op == "S"
        self.log.append(("hover", args[0]))

    def MA(self, erm, params, op, args):
        kind = erm.value(args[0])
        args[1].set(self.stack["tier"] if op == "L" and hasattr(self, "stack") else self.table[op][kind])

    def CO(self, erm, params, op, args):
        if op == "D":
            args[0].set(int(self.dead))
        else:
            super().CO(erm, params, op, args)

    def DL(self, erm, params, op, args):
        if op == "A":
            super().DL(erm, params, op, args)

    def UN(self, erm, params, op, args):
        if op == "J":
            self.log.append(("artifact", args[1]))
            args[2].set(7)

    def HE(self, erm, params, op, args):
        first = erm.value(args[0])
        if op == "I" and isinstance(args[0], Ref):
            args[0].set(self.mana)
        elif op == "I":
            self.mana = args[0] + self.mana*isinstance(args[0], Delta)
        elif op == "X":
            for target, value in zip(args, self.special):
                target.set(value)
        elif op == "A" and first == 4:
            self.log.append(("machine", args[1]))
        elif op == "B" and first == 2:
            args[1].set(self.profession)
        elif op == "C" and len(args) > 4:
            self.log.append(("join", first, args[1]))
        elif op == "M":
            self.log.append(("spell", args[0]))
        else:
            super().HE(erm, params, op, args)

    def function(self, erm, name, params):
        if name == "Intelligence_Set_Spell_Points":
            params[2].set(self.maximum)
        elif name == "GetMaxMonsterId":
            params[0].set(196)
        elif name == "ACM_GenerateRandomSpell":
            self.log.append(("draw", *params[:2]))
            params[3].set(10)
        else:
            raise NotImplementedError(name)


def tent(vm, erm, rng):
    """The First Aid Tent has touched a stack, lines 6682 to 6888 and 7044."""
    erm.reset()
    o, battle, facts = officer(rng), records["BattleAction"](stage=15), Helper(0)
    e, target = battle.army, battle.target
    battle.previous.unit, e.present = 147, True
    engineer(rng, e)
    h = e.leader
    # The commander gives nothing without the ability of a Hierophant, which an Arcanist learns for good.
    o.leader.hero, o.leader.level = h.hero, h.level
    for item in range(171):
        h.worn[item] = h.worn[item] or o.leader.worn[item]
    o.leader.worn[:] = h.worn[:]
    erm.world = facts
    enlist(erm, facts, o, 0)
    machines(erm, facts, e)
    career = vm.send("OfficerCareer", o)
    h.career.skills[27] = facts.skills[27] = rng.randrange(6)
    for step in range(2):
        erm.write("i", f"H3_First Aid_{step}_Hero{h.hero}", int(facts.skills[27] > 3+step), None)
    facts.special = rng.choice(((0, 27), (0, 27), (0, 20), (1, 27)))
    h.specialty = facts.special[1] if facts.special[0] == 0 else -1
    facts.faction, facts.dead, learned = rng.choice((0, 1, 1, 7)), rng.random() < 0.3, rng.random() < 0.3
    erm.write("i", f"ACM_Com_{h.hero}_Passive_2", int(learned), None)
    a = e.officer
    a.faction, a.second, a.level, a.traits[:] = facts.faction, 2*learned, o.npc.level+1, career.traits[:]
    e.commanded = not facts.dead or learned
    side, target.unit, e.tier = rng.randrange(2), rng.choice((0, 13, 150, 173, 174, 191, 192)), rng.randrange(7)
    target.health = rng.choice((0, 1, 5, 35, 200, 1000))
    target.initial = rng.choice((0, 1, 20, 500))
    target.count = min(target.initial+1, rng.choice((1, target.initial, max(1, target.initial-1), max(1, target.initial//2))))
    target.wound = rng.choice((0, 0, rng.randrange(target.health or 1), max(0, target.health-1)))
    e.marked, e.capacity = rng.random() < 0.2, rng.choice((-1, 0, 1, 40, 300, 5000, 100000))
    e.name, e.tent = b"Solmyr", b"First Aid Tent"
    facts.name = "Solmyr"
    facts.stack = dict(N=target.count, B=target.initial, H=target.health, L=target.wound, T=target.unit, I=side, G=int(e.marked), tier=e.tier)
    word = lambda name: erm.read("i", name, None)
    erm.write("i", "Improved_Tent", 21*side, None)
    budget = f"Tent_Capacity_{('Att', 'Def')[side]}"
    erm.write("i", budget, e.capacity, None)
    erm.write("i", "battle_isVisible", 1, None)
    erm.write("i", f"battle_hero_{side}", h.hero, None)
    charge_artillery(erm, e)
    values, ranges = feed(erm, rng, (0, 1, 34, 35, 57, 58, 79, 80))
    erm.at(6682)
    with vm.draws(*values, above=True) as drawings:
        r = vm.send_one("advanced_classes", "BattleAction", battle).recovery
    assert drawings == ranges, (drawings, ranges)
    healed = word(f"Healed_Amount_Battle_{h.hero}")
    assert r.healed == healed
    # Compute living creatures from total health. Overheal is a separate
    # permanent increase and not part of the ordinary resurrection count.
    now, wound = target.count, target.wound
    if healed and target.health:
        life = min(target.initial*target.health, target.count*target.health-target.wound+healed)
        now = (life+target.health-1)//target.health
        wound = now*target.health-life
    added = facts.stack["B"]-target.initial
    assert (r.count, r.initial, r.wound, r.capacity) == (now+added, target.initial+added, wound, max(0, word(budget)))
    taught = [word(f"WM_Crt_{target.unit}_Upg_Hero_{h.hero}_{stat}") for stat in ("Att", "Def", "HP", "Dmg", "Spe")]
    assert taught == [int(i == r.improve) for i in range(5)]
    notes = [text for kind, text in facts.log if kind == "note"]
    if notes:
        if taught[3] or taught[4]:
            notes[0] = erm.language["AC_Warmachine.Treatment_HealUpgr" + ("Dmg" if taught[3] else "Speed")]
        heal = erm.language["AC_Misc.Battle Heal"]
        notes[sum(taught)] = heal.replace("@Heal@", str(healed)).replace("@Res@", str(now-target.count))
    assert [drawn(text) for text in notes] == [text for text in (r.learned, r.note, r.extra) if text], notes
    assert r.empty == b"".join(drawn(text) for kind, text in facts.log if kind == "hover")


def goblin_pick(vm, battle):
    """Send the supply step, supplying only the catalog the request selects."""
    battle.stage, battle.step, battle.request = 3, 2, 0
    out = vm.send_one("advanced_classes", "BattleReward", battle)
    qualities = [out.field.quality] if out.field.quality else []
    if out.next:
        assert out.next in (3, 4, 5)
        battle.request = out.next - 2
        out = vm.send_one("advanced_classes", "BattleReward", battle)
        assert not out.next
        if out.field.quality:
            qualities.append(out.field.quality)
    r = out.field
    kind = schema.records["FieldAward"]["kind"].names.split()[r.kind]
    return "gold" if kind == "resource" and r.item == 6 else kind, r, qualities


def goblin_rewards(vm, erm):
    """Count all qualifying rolls, then enumerate the reward weights."""
    for grade, chance in enumerate((15, 20, 35), 1):
        battle = records["BattleReward"](human=True, interactive=True)
        e = battle.recipient
        e.retained = e.leader.human = e.leader.worn[0] = 1
        e.leader.level = 5
        e.plan.levels[4] = e.wisdom = grade
        e.spells[10] = 3
        # The release used the same roll twice. The spell draw stub returns
        # 10, but its picture and the actual lesson both read spell zero.
        erm.reset()
        erm.world = facts = Helper(0)
        machines(erm, facts, e)
        erm.write("i", "Hero_Attacker_Owner0", 3, None)
        erm.random = lambda low, high: 15 if high == 99 else 0
        erm.at(32545)
        assert ("spell", 0) in facts.log
        assert [one[1:] for one in facts.log if one[0] == "draw"] == [(1, 4)]+[(3, 5)]*(grade == 3)
        cap = 15 if grade == 1 else 16
        spell_draws = 2 if grade == 3 else 1
        for roll in range(100):
            success = roll < chance
            with vm.draws(roll, *([15] + [0]*spell_draws if success else [])) as asked:
                kind, r, _ = goblin_pick(vm, battle)
            assert asked == [(0, 99)]+([(0, cap)] + [(0, 0)]*spell_draws)*success
            assert kind == ("spell" if success else "none")
            if success:
                assert r.item == 10
        e.strays[0] = True
        e.growth[0] = 3
        e.troops[0].unit, e.troops[0].count = 0, 1
        expected = ["gold"]*4+["resource"]*4+["creature"]*3+["experience"]*3+["artifact", "spell", "primary"]
        draws = dict(gold=2, resource=2, creature=7 if grade == 3 else 5, experience=1,
                     artifact=2, spell=spell_draws, primary=1)
        for pick in range(cap+1):
            # Zero offsets select the first allowed stray, then an existing
            # troop for Ultimate. Creature counts include the original growth.
            with vm.draws(0, pick, *([0]*draws[expected[pick]]), above=True):
                kind, r, _ = goblin_pick(vm, battle)
            assert kind == expected[pick], (grade, pick)
            if kind == "creature":
                assert r.amount == 3
        if grade == 1:
            for day, unit, tier, expected in ((7, 132, 5, 138), (8, 130, 5, 130),
                                               (15, 135, 6, 137), (16, 135, 6, 138), (22, 135, 6, 135)):
                e.day, e.strays[unit], e.growth[unit], e.tier[unit] = day, True, 9, tier
                with vm.draws(0, 8, unit, 0, 0, 84, 2):
                    kind, r, _ = goblin_pick(vm, battle)
                assert (kind, r.item, r.amount) == ("creature", expected, 11)


def care(vm, erm, rng):
    """After a battle: the gold for treated troops, spell points, repairs and the goblins (6891, 16669, 32234, 32545)."""
    erm.reset()
    battle = records["BattleReward"](interactive=True)
    e, facts = battle.recipient, Helper(0)
    e.retained = e.seated = True
    facts.special = 0, 0
    engineer(rng, e)
    h = e.leader
    h.human = rng.random() < 0.8
    if rng.random() < 0.3:
        h.hero = rng.choice((48, 109))
    e.plan.levels[4] = rng.randrange(4)
    for item in (4, 5, 6, 19):
        h.worn[item] = rng.choice((0, 1, 1, 2)) > 0
    machines(erm, facts, e)
    id, word = h.hero, lambda name: erm.read("i", name, None)
    erm.world, battle.human, e.id = facts, h.human, h.hero
    erm.write("i", "Hero_Attacker_Owner0", 3, None)

    def phase(name, start=0, last=0, sharp=(), y=()):
        battle.stage, battle.step = dict(prize=(1, 4), mana=(2, 0), repair=(3, 0), goblin=(3, 2))[name]
        facts.log = []
        values, ranges = feed(erm, rng, sharp)
        if last:
            erm.part(start, last, dict(y))
        elif start:
            erm.at(start)
        return values, ranges

    e.healed = rng.choice((0, 1, 700, 90000))
    erm.write("i", "Total_Healed_Amount_Att", e.healed, None)
    phase("prize", 6891)
    r = vm.send_one("advanced_classes", "BattleReward", battle).field
    told = [one[1:] for one in facts.log if one[0] == "say"]
    assert r.amount == facts.gold and told == ([(told[0][0], ((36, r.amount),))] if r.amount else [])
    assert r.text == b"".join(drawn(text) for text, _ in told)

    e.maximum = facts.maximum = rng.choice((10, 60, 200, 998, 1200))
    e.mana = facts.mana = max(0, rng.choice((0, e.maximum-40, e.maximum-5, e.maximum-1, e.maximum, e.maximum+1, e.maximum+300)))
    phase("mana")
    charge_artillery(erm, e)
    # The release's tally already counts two for the Cart (16687), even
    # though its separate writes could add three or miss an exact refill.
    tally = Ref(erm, "v", 1)
    tally.set(0)
    erm.call("ACM_After_Combat_SP_reg", [id, 1, tally])
    erm.write("i", f"Ultimate_Maintain_Eff_{id}", e.plan.maintained, None)
    limit = max(e.maximum, 999) if e.plan.levels[16] == 3 else e.maximum
    expected = e.mana + max(0, min(limit-e.mana, tally.of))
    assert vm.send_one("advanced_classes", "BattleReward", battle).field.mana == expected, (e.mana, e.maximum, tally.of)
    cart = machine_card(records, h, e.plan, 1, e.mana, e.maximum)
    message = vm.send_one("advanced_classes", "HeroCommand", cart)
    assert b"Regenerates spell points after combat: {%d}" % (expected-e.mana) in message.prompt

    kept = rng.randrange(8)
    e.movement = 1000
    battle.left[14:16] = id+1, kept
    e.vacant[:] = [not h.worn[4+i] for i in range(3)]
    for i, name in enumerate(("Bal", "Ammo", "Tent")):
        erm.write("i", f"WM_Maintain_Att_{name}", kept >> i & 1, None)
    phase("repair", 32235, 32243)
    r = vm.send_one("advanced_classes", "BattleReward", battle).field
    assert [4+i for i in range(3) if r.restore >> i & 1] == [one[1] for one in facts.log if one[0] == "machine"]
    assert -r.time == sum(one[1] for one in facts.log if one[0] == "movement")
    assert e.plan.maintained+r.service == word(f"Ultimate_Maintain_Eff_{id}")

    # The earlier days are tested in goblin_rewards.
    e.day = rng.choice((22, 170, 171, 400))
    erm.write("i", "timerDay", e.day, None)
    facts.profession = h.profession = rng.randrange(18)
    facts.table = dict(G=[1+i % 25 for i in range(197)], L=[rng.randrange(-1, 8) for _ in range(197)],
                       H=[rng.choice((0, 5, 30)) for _ in range(197)], F=[rng.choice((0, 90, 5000, 9000)) for _ in range(197)])
    facts.table["F"][150], facts.table["F"][132] = 9000, 9000
    blood = facts.table["F"][erm.consts["MON_BLOOD_DRAGON"]] = 9000
    never = {122, 124, 126, 128, *range(145, 150), *range(160, 164), *range(174, 192)}
    e.strays[:] = [i not in never and facts.table["H"][i] > 0 and 0 <= facts.table["L"][i] <= 6
                   and 0 < facts.table["F"][i] < blood for i in range(197)]
    for i in range(7):
        unit = e.troops[i].unit = rng.choice((-1, 20+i, 130+i))
        e.troops[i].count = 0 if unit < 0 else rng.choice((0, 1, 40))
        facts.troops.append((unit, e.troops[i].count))
    e.growth[:], e.tier[:] = facts.table["G"], facts.table["L"]
    e.spells[10], e.wisdom = 3, 3
    facts.worn[0], facts.skills[7], h.worn[0] = 1, 5, True
    values, ranges = phase("goblin", sharp=(*range(17),))
    grade = e.plan.levels[4]
    if h.human and grade:
        # Keep every draw inside the original reward body. Give its shared
        # chance/category register the independently selected encounter.
        roll = erm.random(0, 99)
        threshold = (0, 15, 20, 35)[grade]
        pick = erm.random(0, 15 if grade == 1 else 16) if roll < threshold else 99
        draw = erm.random

        def encounter(low, high):
            assert (low, high) == (0, 99)
            erm.random = draw
            return pick
        erm.random = encounter
    erm.at(32545)
    # The reference stub emits spell 10 for each draw. Provide a one-spell
    # catalog to the live handler, including the second draw for Ultimate.
    spell_draws = sum(one[0] == "draw" for one in facts.log)
    with vm.draws(*values, *([0]*spell_draws), above=True) as drawings:
        kind, r, classes = goblin_pick(vm, battle)
    ranges += [(0, 0)]*spell_draws
    found = {one[0]: one[1:] for one in facts.log}
    assert [(0, high-low) for low, high in drawings] == ranges, (kind, drawings, ranges)
    told = [one[1:] for one in facts.log if one[0] == "say"]
    if kind == "none":
        assert not told and not facts.log and not any(facts.funds[:6])
        return
    assert r.hint == drawn(facts.items[3, 1] if (3, 1) in facts.items else facts.items[4, 3])
    if kind == "creature":
        assert found["join"] == (r.item, r.amount)
        return
    assert r.text == drawn(told[0][0])
    (picture, item), = told[0][1]
    if kind == "gold":
        assert (picture, item) == (6, r.amount) and word(f"Total_Goblin_Gold_{id}") == r.amount
    elif kind == "resource":
        assert (picture, item) == (r.item, r.amount) and facts.funds[r.item] == r.amount
    elif kind == "experience":
        assert (picture, item) == (17, r.amount) and found["experience"] == (r.amount,)
    elif kind == "artifact":
        assert [one[1] for one in facts.log if one[0] == "artifact"] == classes and picture == 8
    elif kind == "spell":
        assert [one[1:] for one in facts.log if one[0] == "draw"] == [(1, 4)]+[(3, 5)]*(grade == 3)
        assert (picture, item) == (9, 0) and found["spell"] == (0,)  # Release y99.
        assert r.item == 10  # The selected spell supplies both the icon and the lesson.
    else:
        assert (picture, item) == (31+r.item, 1) and [int(i == r.item) for i in range(4)] == [int(n) for n in found["primary"]]


def few(erm, id):
    """The shots of the Ballista without those for a high efficiency."""
    out = Ref(erm, "v", 3)
    erm.call("ACM_Calc_Ballista_Shots", [146, id, 0, out, 0])
    return out.of


def upgrade_text(erm, upgrade, level):
    """Project the corrected English tooltips over the original descriptions."""
    about = Ref(erm, "z", 1)
    erm.call("uwm_Upgrade_GetDescription", [upgrade, level, about])
    text = about.of
    if upgrade == 5 and level == 3:
        text = text.replace("+3 maximum damage", "+3 minimum and maximum damage")
        text = text.replace("Max damage:", "Min and max damage:")
    elif upgrade == 14:
        text = text.replace("Scaling: (%d%%)" % (20, 25, 33)[level-1], "Scaling: (%d%%)" % (25, 50, 100)[level-1])
    elif upgrade == 16 and level == 3:
        text = text.replace("Amount: {+25}", "Amount: {+30}")
    return drawn(text)


class MasterPanel:
    """Drive the same row, selected upgrade, dialogs and buy button as TownPanel."""
    def __init__(self, vm, event, selected=-1, page=0, master=None):
        self.vm, self.e = vm, event
        self.text, self.frame, self.visible, self.sprite = {}, {}, {}, {}
        mode = int(selected >= 12) if master is None else master
        event.key, event.skillSheet = (b"ac.smith", b"ac.enchanter")[mode], b"secskill.def"
        event.city.visiting = event.leader.hero
        event.input = records["Window"]()
        start = self.send(step="start")
        assert start.action == 1
        self.greeting = start.view.sound
        event.input.window = start.view.next
        assert schema.windowKind.names.split()[event.input.window] == "workshop"
        assert self.send().view.sound == b"Enter.wav"
        if selected >= 0:
            self.tab((selected % 12)//3)
            message = self.send("press", selected%3+1).view
            assert message.box.text and message.mark == selected+1
            reply = self.send("answer", mark=message.mark).view
            assert reply.sound == b"button.wav" and self.frame[41] == selected%12
        self.tab(page)

    def send(self, action="open", item=0, mark=0, step="input"):
        e = self.e
        e.step = schema.records["TownCommand"]["step"].names.split().index(step)
        e.input.action = schema.windowAction.names.split().index(action)
        e.input.item, e.input.mark = item, mark
        r = records["TownCommandResult"]()
        r.view.values[:] = e.input.values[:]
        for icon in r.view.box.pictures:
            icon.kind = -1
        self.vm.send_one("advanced_classes", "TownCommand", e, r)
        e.input.values[:] = r.view.values[:]
        ops = schema.windowOp.names.split()
        for change in r.view.changes[:r.view.count]:
            key, op = change.item, ops[change.op]
            if op == "text":
                self.text[key] = change.text
            elif op == "frame":
                self.frame[key] = change.value
            elif op == "sprite":
                self.sprite[key] = change.text
            elif op in ("clear", "set"):
                self.visible[key] = op == "set"
        return r

    def tab(self, page):
        if self.e.input.values[1] != page:
            self.send("release", 100+page)

    def right(self, item):
        return self.send("right", item).view.box.text

    def buy(self):
        return self.send("release", 30722)


def workshop(vm, erm, rng):
    """The window of the two masters, lines 30623 to 31134 and 31365."""
    e = records["TownCommand"]()
    grid, kind, e.city.faction = rng.randrange(4), rng.randrange(2), rng.randrange(9)
    engineer(rng, e)
    present = [rng.random() < 0.8 for _ in range(3)]
    e.leader.worn[4:7] = present
    id = rng.choice((-1, *[rng.randrange(12)+12*kind]*9))
    funds = [rng.choice((0, 5, 10, 20, 40, 40)) for _ in range(6)] + [rng.choice((5000, 15000, 99999))]
    if id >= 0 and rng.random() < 0.7:
        # Enough to buy it, with too many skills in some cases.
        wanted, key = min(e.plan.levels[id]+1, 3), f"AC_Warmachine.upgrades.{id}.levels."
        e.leader.career.skills[:] = [rng.randint(0, 2)*(rng.random() < 0.2) for _ in range(28)]
        for i in range(3):
            skill, rank = (int(erm.language[f"{key}{wanted}.skills.{i}.{word}"]) for word in ("id", "level"))
            if skill >= 0:
                e.leader.career.skills[skill] = rank
        if rng.random() < 0.8:
            funds = [40]*6 + [99999]
    e.wallet.resources[:7] = funds
    erm.reset()
    erm.world = facts = Facts(0)
    machines(erm, facts, e)
    facts.faction, facts.funds = e.city.faction, [*funds, 0]
    levels = list(e.plan.levels)
    ask = facts.function

    def function(erm, name, params):
        if name != "uwm_Upgrade_LevelData":
            ask(erm, name, params)
        elif isinstance(params[1], Ref):
            params[1].set(levels[params[0]])
        else:
            levels[params[0]] = params[1]
    facts.function = function
    word = lambda name, value: erm.write("i", "uwm_" + name, value, None)
    for name, size in ("cost", 8), ("skills", 6):
        erm.call("NewIntArray", [size, Ref(erm, "i", f"uwm_upgrade_{name}_array_id")])
    word("dlg_hero_id", e.leader.hero)
    word("dlg_type", kind)
    word("current_upgrade_id", id)
    present.append(all(present))
    for i, one in enumerate(present):
        word(f"dlg_machines_{i}", int(one))
    erm.call("uwm_Dlg_RedrawWarMachines", [50, grid])
    erm.call("uwm_Dlg_RedrawDisplayedUpgrades", [50, kind, grid])
    if id >= 0:
        erm.call("uwm_Dlg_RedrawSelectedUpgrade", [e.leader.hero, id, min(levels[id]+1, 3)])
    panel = MasterPanel(vm, e, id, grid, kind)

    text = lambda key, **values: drawn(erm.language["AC_Warmachine.dlg." + key])
    show = lambda item: drawn(facts.items[item, 3])
    hidden = {one[1]: not one[2] for one in facts.log if one[0] == "uwm_DlgItem_Show"}

    def describe(upgrade, level):
        return upgrade_text(erm, upgrade, level)

    assert panel.text[51] == panel.text[52] == text(f"types.{kind}.header") and panel.text[28] == text("exit")
    assert [panel.text[i] for i in range(23,28)] == [text(f"machines.{i}") for i in range(4)] + [text(f"types.{kind}.other")]
    assert [panel.text[60+i] for i in range(3)] == [show(60+i) for i in range(3)]
    for i in range(3):
        upgrade = 12*kind+3*grid+i
        missing = not present[grid] and levels[upgrade] < 3
        assert panel.text[4+i] == show(4+i) and panel.text[10+i] == show(10+i)
        assert panel.frame[7+i] == (2 if missing else facts.items[7+i, 4])
        sign = panel.frame[13+i] if panel.visible[13+i] else -1
        assert sign == (1 if missing else -1 if hidden[13+i] else facts.items[13+i, 4])
        assert panel.right(1+i) == describe(upgrade, max(1, levels[upgrade]))
    page = (id % 12)//3 if id >= 0 else grid
    facts.log, old = [], levels[id] if id >= 0 else 0
    if id >= 0:
        assert panel.text[44] == show(44)
        for item in (42, 48, 40):
            assert seen(panel.text[item]) == seen(show(item)), (panel.text[item], show(item))
        assert panel.frame[43] == (2 if not present[page] and old < 3 else facts.items[43, 4])
        assert panel.right(41) == describe(id, min(old+1, 3))
        for i in range(45,48):
            assert panel.visible[i] == (not hidden[i])
            if not hidden[i]:
                assert panel.frame[i] == facts.items[i, 4] and panel.sprite[i] == e.skillSheet
        # Use the release's advance test on the rank actually offered (31020).
        allowed = Ref(erm, "v", 1)
        erm.call("uwm_Hero_AllowedAdvanceUpgrade", [e.leader.hero, old+1, allowed])
        word("upgrade_cant_advance", int(not allowed.of))
        if not allowed.of:
            word("upgrade_cant_afford", 0)  # Eligibility precedes ability to pay.
        if old == 3:
            word(f"dlg_machines_{page}", 1)  # The completed panel is definitive.

    erm.call("uwm_Dlg_TryToUpgrade", [kind, page, id, erm.assoc["i", "uwm_upgrade_cost_array_id"]])
    told = [drawn(one[1]) for one in facts.log if one[0] == "say"]
    buy = panel.buy()
    refusal = buy.view.box.text
    assert ([refusal] if refusal else []) == told
    assert bool(buy.upgrade.rank) == (not told) == (id >= 0 and levels[id] == old+1)
    if id >= 0:
        ask = text("ask").replace(b"@from@", str(old).encode()).replace(b"@to@", str(old+1).encode())
        assert seen(panel.text[49]) == seen(text("maximum") if old == 3 else told[0] if told else ask)
    assert list(buy.payment.change) == [b-a for a, b in zip([*funds, 0], facts.funds)]
    sounds = [one[1].encode() for one in facts.log if one[0] == "sound"]
    if refusal:
        assert ([buy.view.sound] if buy.view.sound else []) == sounds
    else:
        assert (buy.upgrade.index, buy.upgrade.expected, buy.upgrade.rank) == (id, old, old+1)
        e.plan.levels[id] = old+1
        e.wallet.resources[:] = facts.funds
        previous = panel.text[44]
        bought = panel.send(step="purchased")
        assert bought.view.sound == (b"Enchant Item.wav" if kind else b"fixit.wav")
        if old == 2:
            assert panel.text[44] == previous and panel.text[49] == text("maximum")
    voices = []
    for i in range(1, 5):
        facts.log = []
        erm.call("uwm_PlaySound", [kind, i])
        voices += [one[1].encode() for one in facts.log]
    assert panel.greeting == voices[0]
    if buy.view.sound:
        assert buy.view.sound == voices[1]
    assert panel.send(step="closed").view.sound == voices[2 if refusal else 3]


class Pilgrim(Facts):
    """A hero who has just used a place for its primary skills, and what Learning adds."""
    def HE(self, erm, params, op, args):
        if op == "V":
            args[1].set(1)    # the places of this kind that the hero knows; the variable still says none
        elif op == "X":
            for target, value in zip(args, (0, self.specialty, 0, 0, 0, 0, 0)):
                target.set(value)
        else:
            super().HE(erm, params, op, args)


def shrines(vm, ref, rng, cases):
    """Learning at the eight places that teach a primary skill, lines 6352 to 6404."""
    erm = original(ref)
    sites = {site: int(re.search(r":P(\d+)", body[0][0])[1]) for (kind, *site), rules in erm.triggers.items() if kind == "$OB"
             for _, body, _ in rules if len(body) == 1 and "AC_Function_132" in body[0][0] for site in site}
    assert set(sites) == {51, 23, 61, 32, 4, 107, 47, 41}, sites
    for _ in range(cases):
        erm.reset()
        site = rng.choice(list(sites))
        e = records["AdventureEnd"](name=b"Gem", classes=1, arrived=1)
        h, rank = e.visit, rng.randrange(6)
        erm.world = facts = Pilgrim(rng.randrange(156))
        facts.human, facts.name = rng.random() < 0.7, "Gem"
        h.hero, h.human, h.level, h.object = facts.hero, facts.human, 10, site
        e.specialty = facts.specialty = rng.choice((21, -1, 5))
        e.learning = facts.skills[21] = rank
        e.room[:] = [1] * 4
        e.progress.flags = 1
        for step in range(2):
            erm.write("i", f"H3_Learning_{step}_Hero{h.hero}", int(rank > 3+step), None)
        values, ranges = feed(erm, rng, (24, 25, 27, 28, 32, 33, 34, 35, 39, 40, 43, 48, 50, 55))
        erm.call("AC_Function_132", [sites[site]])
        with vm.draws(*values) as drawings:
            r = vm.send_one("advanced_classes", "AdventureEnd", e)
        about = site, rank, e.specialty, values
        assert [(0, high-low) for low, high in drawings] == ranges, (about, drawings, ranges)
        raised = [one[1:] for one in facts.log if one[0] == "primary"]
        assert len(raised) == sum(r.change.primary), (about, raised)
        assert not raised or list(raised[0]) == list(r.change.primary), (about, raised)
        if raised:
            assert (r.picture.kind, r.picture.id) == (31 + raised[0].index(1), 1)
        told = [drawn(one[1]) for one in facts.log if one[0] == "say"]
        # The game shows the text to a person only.
        assert not raised or not facts.human or told == [r.text], (about, told, r.text)


class Climber(Facts):
    """A hero who gains a level: the primary skill that the game has drawn, and two offers that it has not."""
    def __init__(self, hero, stat, limit):
        super().__init__(hero)
        self.offer, self.limit = [stat, -2, -2], limit

    def HL(self, erm, params, op, args):
        assert op == "S" and not params
        for i, item in enumerate(args):
            if isinstance(item, Ref):
                item.set(self.offer[i])
            else:
                self.offer[i] = item

    def UN(self, erm, params, op, args):
        assert (op, args[:2]) == ("C", [0x4A7DD0, 1])
        args[2].set(self.limit)

    def HE(self, erm, params, op, args):
        if op == "B":
            args[1].set(self.profession)
        elif op == "S" and not isinstance(args[1], Ref):
            self.skills[args[0]] = args[1]
        else:
            super().HE(erm, params, op, args)


def levels(vm, ref, rng, cases):
    """The primary skill and the offers of a new level, lines 2068 to 2087 and 12930 to 13076."""
    def prepare(e, stat):
        e.primary = stat
        e.room[:] = (99,)*4
        result = vm.send_one("advanced_classes", "HeroLevel", e)
        assert result.action == 1 and result.options[2] == -1
        return result

    erm = original(ref)
    script = erm.source.split("\n")
    chances = next(n for n, line in enumerate(script, 1) if line.startswith("!?PI") and "Castle's Lords" in "".join(script[n:n+5]))
    explorers = {int(id) for id in re.findall(r"x1=(\d+)", "\n".join(script[13064:13078]))}
    seen_draws = set()
    for _ in range(cases):
        erm.reset()
        erm.at(chances)
        explorer = rng.random() < 0.5
        hero = rng.choice(sorted(explorers if explorer else set(range(144))-explorers))
        limit, known = rng.choice((8, 10)), rng.randint(0, 10)
        e = records["HeroLevel"](career=True, hero=hero, profession=hero//8, level=rng.choice((2, 14, 15, 16, 50)), started=1, limit=limit)
        stat = rng.randrange(4)
        erm.world = facts = Climber(hero, stat, limit)
        facts.profession, facts.level = e.profession, e.level
        # The ranks as the draw sees them: an Expert skill that may rise further counts as Advanced.
        top = rng.random() < 0.5
        for skill in rng.sample(range(28), min(known, limit)):
            e.levels[skill] = facts.skills[skill] = 3 if top else rng.randint(1, 3)
        values, ranges = feed(erm, rng, (0, 1, 2, 3))
        real = erm.random
        # "S2R1" counts from 0 here, api.draw(2, 3) from 2.
        erm.call("acm_AdjustLevelUpPrimarySkills", [hero])
        erm.write("i", "acm_isGameStarted", 1, None)
        erm.at(12930)
        assert erm.random is real
        with vm.draws(*values, above=True) as drawings:
            r = prepare(e, stat)
        about = hero, e.level, limit, list(e.levels), stat, values
        assert [(0, high-low) for low, high in drawings] == ranges, (about, drawings, ranges)
        expected = facts.offer[:]
        if not explorer and e.profession%2 and e.level >= 15 and values[2] == 3:
            awarded = 2+values[1] if stat < 2 and values[0] == 1 else stat
            expected[0] = 2 if awarded == 3 else awarded
        assert [r.primary, *r.options[:2]] == expected, (about, expected, r.primary, list(r.options))
        assert r.gains[2] == 2*(hero == 25 and e.level == 50) and bool(r.notice) == bool(r.gains[2])
        seen_draws.add((explorer, len(ranges)))
        # The levels that a map gives come before the adventurers' trigger works.
        e.started = 0
        if explorer:
            with vm.draws():
                r = prepare(e, stat)
            assert (r.primary, *r.options[:2]) == (stat, -2, -2)
    assert seen_draws >= {(True, 1), (True, 2), (True, 3), (False, 0), (False, 3)} or cases < 200, seen_draws

    e = records["HeroLevel"](career=True, hero=9, profession=1, level=15, started=1, limit=8)
    for stat, draws, expected in ((0, (0, 3, 3), 0), (3, (0, 2, 3), 2),
                                  (1, (1, 3, 2), 3), (1, (1, 3, 3), 2)):
        with vm.draws(*draws):
            r = prepare(e, stat)
        assert (r.primary, *r.options[:2]) == (expected, -2, -2)

    e = records["HeroLevel"](career=True, hero=3, profession=0, level=2, started=1, limit=8)
    for skill in range(28):
        e.forbidden[skill] = skill not in (1, 2)
    # Castle gives skill 1 two chances and skill 2 six. No other skill contributes.
    with vm.draws(2, 1, 0) as ranges:
        r = prepare(e, 3)
    assert ranges == [(0, 7), (0, 1), (0, 99)] and tuple(r.options[:2]) == (2, 1)
    e.forbidden[2] = True
    with vm.draws(0, 0) as ranges:
        r = prepare(e, 3)
    assert ranges == [(0, 1), (0, 99)] and tuple(r.options[:2]) == (1, -2)
    e.forbidden[1] = True
    with vm.draws(0) as ranges:
        r = prepare(e, 3)
    assert ranges == [(0, 99)] and tuple(r.options[:2]) == (-2, -2)


class Ranger(Facts):
    """A hero on a step, and what it may find there."""
    def __init__(self, hero, e):
        super().__init__(hero)
        self.e, self.primary, self.sight = e, [e.attack, 0, 0, 0], []

    def HE(self, erm, params, op, args):
        if op == "X":
            for target, value in zip(args, (0, 3) if self.e.specialty else (3, 0)):
                target.set(value)
        elif op == "P":
            for target in args:
                target.set(0)
        elif op == "R" and isinstance(args[-1], Ref):
            args[1].set(int(self.e.female))
        elif op == "B" and args[0] == 2:
            args[1].set(self.e.profession)
        elif op == "F" and isinstance(args[0], Ref):
            for target, value in zip(args, self.primary):
                target.set(value)
        elif op == "C" and len(args) == 14:
            self.log.append(("join", *args[:2]))
        elif op == "T":
            self.log.append(("fight", *args[3:]))
        elif op in "MI":
            self.log.append(({"M": "spell", "I": "mana"}[op], args[0]))
        elif op == "A" and len(args) == 1:
            self.log.append(("give", args[0]))
        else:
            super().HE(erm, params, op, args)

    def OW(self, erm, params, op, args):
        if op == "G":
            args[1].set(1)
        else:
            super().OW(erm, params, op, args)

    def UN(self, erm, params, op, args):
        if op == "S":
            self.sight.append(args[4])
        elif op == "P":
            args[1].set(int(self.e.mithril))
        elif op == "J":
            self.log.append(("artifact", args[1]))
            args[2].set(99)
        elif op == "N":
            # N3/z704/unit/0 and N3/z705/unit/1.
            erm.write("z", 704+args[3], ("Ogre", "Ogres")[args[3]], None)
        else:
            assert op == "R"

    def TR(self, erm, params, op, args):
        args[0].set({"T": 8 if self.e.water else 2, "E": int(self.e.open), "P": 1}[op])

    def MA(self, erm, params, op, args):
        # Every creature grows by one a week. The Blood Dragon alone bounds the others.
        unit = erm.value(args[0])
        args[1].set({"G": 1, "L": 0, "H": int(self.e.strays[unit]), "F": 9 if unit == erm.consts["MON_BLOOD_DRAGON"] else 1}[op])

    def SN(self, erm, params, op, args):
        if op == "H":
            args[-1].set(("Ogre", "Ogres")[args[2]] if args[0] == "monname" else "")
        else:
            super().SN(erm, params, op, args)

    def function(self, erm, name, params):
        if name == "GetMaxMonsterId":
            params[0].set(196)
        elif name == "ACM_GenerateRandomSpell":
            assert params[:3] == [1, 4, self.hero]
            params[3].set(7)
        else:
            super().function(erm, name, params)


def scouting(vm, ref, rng, cases):
    """What a hero finds on a step (3480 to 3860), and what a won fight teaches (3862)."""
    erm = original(ref, "ACM_GenerateRandomSpell")
    script = erm.source.split("\n")
    trigger = next(n for n, line in enumerate(script, 1) if line.startswith("!?HM-1;") and "scouting is enabled" in line)
    after = next(n for n, line in enumerate(script, 1) if line.startswith("!?FU(OnAfterBattleUniversal);") and "Scouting_Fight" in script[n+1])
    # Neither commanders, emissaries, war machines nor the four unused creatures can come.
    never = {122, 124, 126, 128, *range(145, 150), *range(160, 164), *range(174, 192)}
    rewards = "Magic_Strength Spell_Damage Spell_Crit_Chance Spell_Crit_Damage Physical_Crit_Chance Physical_Crit_Damage".split()
    kinds, parts = (schema.records[one][name].names.split() for one, name in
                    (("ScoutStepResult", "event"), ("ScoutStep", "part")))
    met = {}
    for _ in range(cases*8):
        erm.reset()
        id, rank = rng.choice((48, 109, rng.randrange(156))), rng.randrange(6)
        e = records["ScoutStep"](human=rng.random() < 0.7, level=rng.choice((1, 15, 16, 22, 23, 42, 43, 50, 51, rng.randint(1, 100))),
                                 rank=rank, hero=id, profession=rng.randrange(18), attack=rng.randrange(60), specialty=rng.random() < 0.3,
                                 mithril=rng.random() < 0.7, name=b"Gem", female=rng.random() < 0.5, water=rng.random() < 0.2,
                                 open=rng.random() < 0.9)
        erm.world = facts = Ranger(id, e)
        facts.name, facts.human, facts.level, facts.skills[3] = "Gem", bool(e.human), e.level, rank
        share = rng.choice((0.1, 0.6))
        for item in (0, 52, 53, 101, 164, 166, 167):
            if rng.random() < share or item == 0:
                facts.worn[item], e.worn[item] = rng.choice((1, 1, 1, 2)), 1
        e.pendant, e.lenses = e.worn[101], facts.worn.get(52, 0)+facts.worn.get(53, 0)
        if e.pendant:
            facts.worn[101] = 1  # one non-stacking bonus, including on imported duplicates
        for slot in range(7):
            unit = rng.choice((-1, rng.randrange(118)))
            facts.troops.append((unit, 5 if unit >= 0 else 0))
            e.troops[slot] = unit
        for unit in range(197):
            e.strays[unit] = unit not in never and unit != erm.consts["MON_BLOOD_DRAGON"] and rng.random() < 0.6
        for flag in 999, 1000:
            erm.flags[flag] = bool(e.human)
        erm.flags[-1000] = not e.human
        for step in range(2):
            erm.write("i", f"H3_Scouting_{step}_Hero{id}", int(rank > 3+step), None)
        # The dragons and the best creatures come later in the game, which the game sees to.
        erm.write("i", "timerDay", 200, None)
        accepts = rng.random() < 0.5
        facts.answers = [accepts]
        values, ranges = feed(erm, rng, range(21))
        erm.at(trigger)
        blank = lambda: records["ScoutStepResult"](resource=-1, unit=-1, picture=-1)
        with vm.draws(*values, above=True) as drawings:
            r = vm.send("ScoutStep", e, blank())
            # The first number comes from the generator of ERA.
            assert vm.apart == [0][:len(ranges)], vm.apart
        about = [(name, getattr(e, name)) for name in "human level rank hero attack specialty water open pendant lenses".split()], values, facts.log
        assert [(0, high-low) for low, high in drawings] == ranges, (about, drawings, ranges)
        kind = kinds[r.event]
        sights = facts.sight[:]
        if sights:
            sights[0] = 5+max(rank, 1)
        assert sights == [n for n in (r.sight, r.radius) if n], (about, facts.sight, r.sight, r.radius)
        assert r.limit == erm.read("i", f"Scouting_Event_Chance_{id}", None), about
        log = {one[0]: one[1:] for one in facts.log}
        # A band has its words in a second event.
        text, picture = r.text, (r.picture, r.item)
        if e.human and kind in ("recruit", "patrol"):
            e.part, e.count = parts.index(kind), r.amount+(kind == "recruit")
            e.singular, e.plural = b"Ogre", b"Ogres"
            text = vm.send("ScoutStep", e, blank()).text
            picture = (21, r.unit) if kind == "patrol" else (-1, 0)
        elif kind == "treasure":
            picture = r.picture, 99
        elif kind == "study":
            picture = r.picture, 7
        told = [one for one in facts.log if one[0] in ("say", "ask")]
        if e.human:
            assert [text][:bool(text)] == [drawn(one[1]) for one in told], (about, text, told)
            if told and told[0][0] == "say":
                assert told[0][2] == ((20, 11+min(max(rank, 1), 3)), *[picture][:picture[0] >= 0]), (about, picture, told)
        else:
            assert not told
        assert (("join" in log), ("fight" in log)) == (kind == "recruit" and e.human, kind == "patrol" and accepts), about
        if not e.human:
            recruits = bool(values and e.open and (values[0] in (5, 17) or values[0] in (15, 16) and values[1] == 0))
            assert (kind == "recruit") == recruits and kind != "patrol", about
        if kind == "recruit" and e.human:
            assert log["join"] == (r.unit, r.amount+1), (about, r.unit, r.amount)
        elif kind == "recruit":
            assert r.unit >= 0 and r.amount == values[-1] and not text, about
        elif kind == "patrol" and accepts:
            assert log["fight"] == (r.unit, r.amount), (about, r.unit, r.amount)
        assert ("spell" in log) == (kind == "study") and (kind != "study" or r.maximum == 4), about
        assert log.get("artifact") == ((2*r.quality, ) if kind == "treasure" else None), (about, r.quality)
        assert facts.funds == [r.quantity if i == r.resource else r.gold*(i == 6) for i in range(8)], (about, facts.funds, r.resource, r.quantity)
        assert [int(one[1]) for one in facts.log if one[0] == "fortune"] == [i for i, n in enumerate((r.morale, r.luck)) if n], about
        assert (r.experience, r.movement, r.mana) == tuple(sum(log.get(one, ())) for one in ("experience", "movement", "mana")), about
        gained = {name: n for name in rewards if (n := erm.read("i", f"ACM_Reward_{name}_{id}", None))}
        assert gained == ({rewards[r.reward-1]: r.quantity} if kind == "insight" else {}), (about, gained)
        if ranges and not e.water and e.open and rank:
            met[values[0]] = met.get(values[0], 0)+1
        if kind != "patrol" or not accepts:
            continue
        facts.log = []
        erm.write("i", "Hero_Attacker_Owner0", 3, None)
        values, ranges = feed(erm, rng)
        erm.at(after)
        e.part = parts.index("prize")
        with vm.draws(*values, above=True) as drawings:
            r = vm.send("ScoutStep", e, blank())
        assert [(0, high-low) for low, high in drawings] == ranges == [(0, 4)]
        assert [("say", drawn(one[1]), one[2]) for one in facts.log if one[0] == "say"] == (
            [("say", r.victory, ((30+r.prize, 1), ))] if r.prize else []), (values, facts.log)
        assert [one[1:].index(1)+1 for one in facts.log if one[0] == "primary"] == [r.prize][:r.prize > 0]
    assert cases < 100 or {*range(1, 19)} <= set(met), sorted(met)


def machine_lesson(vm, erm, rng):
    """What a level brings: the Champion's Honor (19708) and the heroes of a computer (31406)."""
    e = records["HeroLevel"](phase=1, owned=True, started=True, career=True)
    engineer(rng, e)
    e.hero, e.level = e.leader.hero, e.leader.level
    e.human = e.leader.human = rng.randrange(2)
    e.plan.levels[:] = [rng.choice((0, 0, 1, 2, 3)) for _ in range(24)]
    erm.reset()
    erm.world = facts = Facts(0)
    machines(erm, facts, e)
    hero, levels = e.leader, e.plan.levels
    rolls, ranges = [], []

    def roll(low, high):
        ranges.append((low, high))
        rolls.append(rng.randint(low, high))
        return rolls[-1]

    learned, rank, primary = -1, 0, 0
    note = praise = b""
    pieces = sum(hero.worn[i] for i in (49, 50, 51, 108))
    if hero.human and pieces >= 2:
        if roll(0, 99) < (20, 20, 50)[pieces-2]:
            chosen, coin = roll(0, 23), roll(0, 1)
            if levels[chosen] <= coin:
                learned, rank = chosen, levels[chosen]+1
                prefix = drawn(erm.language["AC_Warmachine.Champions_Honor_Set_WM"])
                note = prefix + b"\n\n\n  " + upgrade_text(erm, chosen, rank)
        if roll(0, 99) < 25 and pieces >= 3:
            primary = roll(1, 4)
            praise = drawn(erm.language["AC_Warmachine.Champions_Honor_Set_Skill"])
    elif not hero.human and 6 <= hero.level <= 50:
        # Keep the release's order, but use the actual first tier from the
        # smith's data. The missing acm_WM_Upg_GetCost returned skill zero.
        order = [*range(12, 24), *range(12)]
        for _ in range(hero.level):
            chosen = order[roll(0, 23)]
            if levels[chosen]:
                continue
            for index in range(3):
                key = f"AC_Warmachine.upgrades.{chosen}.levels.1.skills.{index}."
                skill, needed = (int(erm.language[key + word]) for word in ("id", "level"))
                if skill >= 0 and hero.career.skills[skill] < needed:
                    break
            else:
                learned, rank = chosen, 1
                break
    with vm.draws(*rolls) as drawings:
        result = vm.send_one("advanced_classes", "HeroLevel", e)
    assert drawings == ranges and schema.records["HeroLevelResult"]["action"].names.split()[result.action] == "train"
    r = result.lesson
    assert (r.upgrade.index if r.upgrade.rank else -1, r.upgrade.rank, r.primary) == (learned, rank, primary)
    assert r.upgrade.expected == max(0, rank-1)
    assert r.note == note and r.praise == praise


def feed(erm, rng, sharp=()):
    """Numbers for the original, some of them from "sharp". Returns the lists of the numbers and their ranges."""
    values, ranges = [], []

    def draw(low, high):
        assert low == 0
        fit = [n for n in sharp if n <= high]
        values.append(rng.choice(fit) if fit and rng.random() < 0.5 else rng.randint(0, high))
        ranges.append((0, high))
        return values[-1]
    erm.random = draw
    return values, ranges


# The variables behind the ranks of the three classes, with the bit and the level of a career.
RANKS = [(f"{rank}_{name}_Hero", bit, level) for bit, name in enumerate(("Warrior", "Mage", "Adventurer"))
         for rank, level in (("Master", 4), ("Grandmaster", 5))]


def adventurer(rng, erm, facts, h, pieces, heroes=range(156)):
    """A hero for both sides, who wears some of these artifacts."""
    h.hero, h.human, h.level = rng.choice(heroes), rng.random() < 0.8, rng.choice((1, 4, 5, 19, 20, 21, 40, 99))
    # The bits of the path are the classes. There is no Grandmaster of two (lines 1444 to 1475).
    h.career.path = path = rng.choice((0, 1, 1, 2, 2, 4, 4, 3, 5, 6))
    h.career.level = 0 if not path else rng.choice((4, 5)) if path in (1, 2, 4) else 4
    share = rng.choice((0.3, 0.8, 1))
    facts.hero, facts.human, facts.level = h.hero, bool(h.human), h.level
    facts.worn, facts.packed = {}, {}
    for item in pieces:
        if rng.random() < share:
            # Match the non-stacking projection used by the game for each item.
            facts.worn[item] = h.worn[item] = 1
        if rng.random() < 0.2:
            facts.packed[item] = 1
    for name, bit, level in RANKS:
        erm.write("i", f"{name}{h.hero}", int(h.career.level >= level and h.career.path >> bit & 1), None)


def equipment(phase, human=False, item=-1, pieces=()):
    e = records["Equipment"](phase=phase, human=human, slot=0 if item >= 0 else -1, assigned=-1, loan=-1)
    e.changed.item, e.changed.spell = item, -1
    for slots in (e.inventory.body, e.inventory.pack, e.inventory.bodySpells, e.inventory.packSpells):
        slots[:] = [-1] * len(slots)
    if phase == 1:
        e.inventory.body[0] = item
    for i, piece in enumerate(pieces, int(item >= 0)):
        e.inventory.body[i] = piece
    return e


def ensembles(vm, ref, rng, cases):
    """The sets, what they give in the morning and after a battle."""
    erm = original(ref)
    groups = {tuple(map(int, re.findall(r"v998=(\d+)", line))) for line in
              re.findall(r"^!\?AE[01][&|](v998.*?);", erm.source, re.M)}
    groups |= {(45, 46, 47, 48), (49, 50, 51), (52, 53), (63, 64, 65), *SETS}
    with vm.profile("advanced_classes"):
        for _ in range(cases//20):
            for group in sorted(groups):
                equip, item = rng.randrange(2), rng.choice(group)
                erm.reset()
                erm.world = facts = Facts(5)
                facts.human, share = rng.random() < 0.8, rng.choice((0.3, 0.8, 1))
                facts.worn = {i: rng.choice((1, 1, 1, 2)) for i in group if rng.random() < share}
                facts.packed = {i: rng.randint(1, 2) for i in group if rng.random() < 0.2}
                pieces = [i for i, n in facts.worn.items() for _ in range(n)]
                e = equipment(equip, facts.human, item, pieces)
                copies = facts.worn.get(item, 0)
                if not equip:
                    # The piece still counts for the script, and no longer for the event.
                    facts.worn[item] = facts.worn.get(item, 0)+1
                erm.v[998] = item
                erm.trigger("AE", equip)
                erm.trigger("FU", "OnEquipArt" if equip else "OnUnequipArt")
                policy = vm.send("Artifact", records["Artifact"](item), spell=-1).stowDuplicate
                stow = policy == 2 or policy == 1 and facts.human
                assert (("take", item) in facts.log) == bool(equip and copies == 1 and stow), (item, copies, policy)
                if copies:
                    # No distinct piece changed. Compare only the item's intrinsic
                    # stats by running it alone, without any set thresholds.
                    erm.reset()
                    erm.world = facts = Facts(5)
                    facts.human = e.human
                    facts.worn = {} if equip else {item: 1}
                    erm.v[998] = item
                    erm.trigger("AE", equip)
                    erm.trigger("FU", "OnEquipArt" if equip else "OnUnequipArt")
                r = vm.send_one("advanced_classes", "Equipment", e)
                stats, fortune = [0]*4, [0]*2
                for what, *numbers in facts.log:
                    if what == "primary":
                        stats = [a+b for a, b in zip(stats, numbers)]
                    elif what == "fortune" and not copies:
                        fortune[numbers[0]] += numbers[1]
                case = item, equip, facts.human, copies, pieces
                assert (list(r.stats), [r.morale, r.luck]) == (stats, fortune), (case, list(r.stats), stats, fortune)
        # At two distinct dragon pieces, another #41 changes no threshold.
        for equip in (0, 1):
            e = equipment(equip, True, 41, (41, 42))
            assert not any(vm.send_one("advanced_classes", "Equipment", e).stats)
            e = equipment(equip, True, 43, (41, 42))
            delta = 3 if equip else -3
            assert list(vm.send_one("advanced_classes", "Equipment", e).stats) == [0, 0, delta, delta]
        for pieces in range(7):
            for coat in (0, 1):
                e = equipment(2, pieces=list(range(31, 31 + pieces)) + [168] * coat)
                r = vm.send_one("advanced_classes", "Equipment", e)
                assert not any(r.stats) and (r.morale, r.luck) == (coat + (pieces >= 5), coat)
        # Combat adds only the positive net grant. Each item contributes its
        # own Power, but only distinct Tomes cross a set threshold.
        for pieces, human, native, power in (
            ((86, 87, 88, 155, 155), False, 2, 16),
            ((86, 86, 87), True, 0, 3),
            ((161, 162, 169), True, 0, 1),
            ((161, 162, 169), False, 0, 0),
            ((162,), True, 2, 0),
        ):
            e = equipment(3, human, pieces=pieces)
            e.week, e.nativePower = 35, native
            r = vm.send_one("advanced_classes", "Equipment", e)
            assert r.extraPower == power and not any(r.stats) and not r.morale and not r.luck
            e.week = 34
            assert not vm.send_one("advanced_classes", "Equipment", e).extraPower
        # Include the last Archdevil's Suite piece despite the missing comma on line 38492.
        lists = [text for text in re.findall(r"artSet_%\(set\)\^:S\^(,[\d,]+)\^", erm.source) if text != ","]
        assert len(lists) == 18
        topic = schema.records["HeroDetail"]["topic"].names.split().index("artifact")
        view = records["HeroSheet"](view=schema.heroView.names.split().index("details"))
        view.detail.topic = topic
        recipe = view.detail.recipe
        recipe.inventory.body[:] = [-1]*19
        recipe.inventory.pack[:] = [-1]*64
        recipe.inventory.body[4], recipe.inventory.pack[0], recipe.inventory.pack[63] = 11, 11, 17
        for item in range(171):
            recipe.item, recipe.product, recipe.count = item, 143, 2
            recipe.parts[:2] = [17, 11]
            found = next((text for text in lists if f",{item}," in text + ","), "")
            pieces = [int(n) for n in found.split(",") if n]
            if not found and item not in (12, 18, 24, 30, *range(31, 37), 60, 61, 62):
                pieces = [11, 17]
            for named in range(2):
                recipe.named = named
                note = vm.send("HeroSheet", view, pages=1).detail
                expected = "\n\n{~red}artifact 143{~}" if pieces and not named and not found else ""
                if pieces:
                    expected += "\n"
                for piece in pieces:
                    color = {11:"LightGreen", 17:"Orange"}.get(piece, "Grey")
                    expected += f"\n{{~{color}}}artifact {piece}{{~}}"
                assert note.text == drawn(expected), (item, named, note.text, expected)
        recipe.item, recipe.product = 77, -1
        assert not vm.send("HeroSheet", view, pages=1).detail.text
        for worn in (0, 1, 2):
            for packed in (0, 1, 2, 5):
                day = records["CareerDay"](phase=5)
                horn = day.supplies[9]
                horn.worn, horn.total = worn, worn + packed
                assert list(vm.send("CareerDay", day).goods) == [0, 5*packed, 0, 5*packed, 5*packed, 5*packed, 0]
        for _ in range(cases//4):
            prizes(vm, erm, rng)
            mornings(vm, erm, rng)


def prizes(vm, erm, rng):
    phases = "cornucopia tomes trophy relic medal boots".split()
    pieces = (140, 86, 87, 88, 89, 7, 16, 100, 28, 21, 45, 46, 47, 48, 66, 67, 68, 59)
    for phase in phases:
        erm.reset()
        erm.world = facts = Facts(0)
        e = records["BattlePrize"](phase=phases.index(phase), experience=rng.choice((0, 99, 5000, 14999999, 2000000000)),
                                   name=b"Solmyr", claimed=rng.choice((0, 0, rng.randrange(512))))
        h = e.leader
        adventurer(rng, erm, facts, h, pieces)
        if phase == "medal":
            for item in (66, 67, 68):
                if h.worn[item]:
                    facts.worn[item] = 1
        facts.experience = e.experience
        for i in range(9):
            erm.write("i", f"{161+i}_Class_Artifact_Hero{h.hero}", e.claimed >> i & 1, None)
        erm.write("i", "Creature_Bank_Flag_Fight", 1, None)
        erm.write("i", "battle_hero_0", h.hero, None)
        erm.write("i", "Hero_Attacker_Owner0", 3, None)
        values, ranges = feed(erm, rng, (0, 25, 26, 29, 30, 96, 97, 98, 99))
        if phase == "cornucopia":
            erm.part(14300, 14318, {1: h.hero})
        elif phase == "tomes":
            erm.part(14363, 14375, {2: h.hero})
        elif phase == "trophy":
            erm.part(14377, 14389, {2: h.hero}, {-10: facts.name})
        else:
            erm.at({"relic": 16415, "medal": 19374, "boots": 19565}[phase])
        with vm.draws(*values) as asked:
            r = vm.send("BattlePrize", e)
        assert asked == ranges, (phase, asked, ranges)
        told = [one for one in facts.log if one[0] == "say"]
        log = {one[0]: one[1:] for one in facts.log}
        assert len(told) <= 1 and r.recruits == 0
        if h.human:
            assert r.text == (drawn(told[0][1]) if told else b"") and (
                [(r.picture, r.item)] if r.picture >= 0 else []) == (list(told[0][2]) if told else []), (phase, told)
        gained = [(i, n) for i, n in enumerate(facts.funds) if n]
        if "other" in log:
            # AC 19377 aliases the bank flag to the owner. The amount still comes
            # from that roll, but only the clearing hero's player may receive it.
            recipient, resource, amount = log["other"]
            assert phase == "medal" and recipient == 1 and resource == 6 and not gained
            gained.append((resource, amount))
        assert ([(r.resource, r.amount)] if r.resource >= 0 else []) == gained, phase
        assert r.experience == sum(log.get("experience", ()))
        assert ([int(i == r.stat) for i in range(4)] if r.stat >= 0 else None) == (list(log["primary"]) if "primary" in log else None)
        assert (r.relic if r.relic >= 0 else None, ) == log.get("give", (None,)) and (r.movement,) == log.get("movement", (0,))


def mornings(vm, erm, rng):
    phases = "growth firebird estates statue pendant stores glyph".split()
    start = dict(zip(phases, (8564, 10154, 10178, 16135, 16720, 19415, 19670)))
    for phase in phases:
        erm.reset()
        erm.world = facts = Facts(0)
        e = records["CareerDay"](phase=phases.index(phase), name=b"Solmyr")
        h = e.leader
        adventurer(rng, erm, facts, h, (164, 166, 167, 133, 107, 51))
        if phase in ("firebird", "estates"):
            h.hero = facts.hero = rng.choice((130, 15, 18, 47, 52, 79, 84, 94, 143))
        h.victories[2] = rng.choice((0, 19, 20, 45, 70, 99, 100, 130))
        erm.write("i", f"Adventurer_Set_Count_Hero{h.hero}", h.victories[2], None)
        # The original reaches the all-owner stores loop only on a human turn.
        opening_human = phase == "stores" or h.human
        for name, value in dict(timerDay=8, timerWeekDay=1, timerOnce=1, timerIsAi=int(not opening_human),
                                timerIsHuman=int(opening_human), timerOwner=3).items():
            erm.write("i", name, value, None)
        for i, group in enumerate(e.troops):
            group.unit, group.level = rng.choice((-1, 20+i, 20+i, 20+i)), rng.randint(0, 7)
            group.count = 0 if group.unit < 0 else rng.choice((1, 33, 34, 700, 100000))
            group.living = rng.randrange(2)
            facts.troops.append((group.unit, group.count))
            facts.kinds[group.unit] = group.level, group.living
            e.names[i].value = b"Unit %d" % group.unit
        for item, supply in zip((*range(109, 118), 140), e.supplies):
            supply.worn = rng.choice((0, 0, 1, 1, 2))
            supply.total = supply.worn+rng.choice((0, 0, 1, 5))
            facts.worn[item], facts.packed[item] = supply.worn, supply.total-supply.worn
        values, ranges = feed(erm, rng)
        erm.at(start[phase])
        with vm.draws(*values) as asked:
            r = vm.send("CareerDay", e)
        assert asked == ranges, (phase, asked, ranges)
        more = [0]*7
        for one in facts.log:
            if one[0] == "troop":
                more[one[1]] += one[2]
        assert list(r.extra) == more, (phase, list(r.extra), more)
        if phase == "growth":
            assert list(r.gathered) == [erm.read("i", f"Grand_Adv_{h.hero}_Creature_LvL_{i+1}", None) for i in range(7)]
        if phase == "stores":
            horn = e.supplies[9]
            old = int(horn.total - (5 if horn.worn == 1 else 0) > 0)
            for resource in (1, 3, 4, 5):
                facts.funds[resource] += 5 * (horn.total - horn.worn - old)
        if h.human or phase != "glyph":
            assert list(r.goods) == facts.funds[:7], (phase, list(r.goods), facts.funds)
        log = {one[0]: one[1:] for one in facts.log}
        assert ((r.unit, r.recruits) if r.recruits else None) == log.get("join")
        assert r.experience == sum(log.get("experience", ()))
        told = [one for one in facts.log if one[0] == "say"]
        assert r.text == (drawn(told[0][1]) if told and h.human else b"") and (
            [(r.picture, r.item)] if r.picture >= 0 else []) == (list(told[0][2]) if told and h.human else [])


def commander_spells(vm, erm, rng, cases):
    """The spells of the Arch Mage and the Warden, clicks in window 278 (lines 37266 to 37362)."""
    for _ in range(cases):
        choice = rng.randrange(14)
        e = records["CommanderStudy"](mark=rng.randrange(2), gold=rng.choice((0, 4999, 5000, 15000, 20000)))
        e.path, e.kills, e.faction = rng.choice((14, 24)), rng.choice((0, 4, 5, 10, 29, 30, 50)), rng.randrange(9)
        erm.reset()
        erm.world = facts = Facts(7)
        facts.faction, facts.gold, facts.answers = e.faction, e.gold, [rng.random() < 0.8]
        facts.officer = 40
        facts.spell_level = [rng.randint(1, 5) for _ in range(70)]
        purchases = {}
        word = lambda name, value: erm.write("i", name, value, None)
        out = Ref(erm, "v", 1)
        erm.call("ACM_GetDefaultCommanderSpell", [e.faction, out])
        spells = []
        for item in range(14):
            erm.call("ACM_GetClickedCommanderSpell", [40+item, e.path, Ref(erm, "v", 2)])
            spells.append(erm.v[2])
            purchases[spells[-1]] = owned = rng.randrange(2)
            word(f"Com_Attack_Caster_7_{spells[-1]}_purchased", owned)
        initial = out.of
        e.current = rng.choice((initial, *(i for i in spells if purchases[i])))
        word(f"Commander_{CLASSES[e.path]}_7", 1)
        word("Commander_Kill_Counter_7", e.kills)
        word("acm_cmdSpell_7", e.current)
        word("ACM_Commander_Hero_ID", 7)
        erm.v[998], erm.v[999], erm.v[1000] = 278, choice + (40 if e.mark else 1), 13
        word("mouse_item", erm.v[999])
        answers = list(facts.answers)
        erm.at(37335 if e.mark else 37266)
        sheet = vm.send("HeroSheet", records["HeroSheet"](view=7, id=7, study=e), pages=1)
        assert not sheet.layout and not sheet.total
        page = sheet.book
        assert page.available and page.initial == initial and list(page.spells) == spells
        e.spell = page.spells[choice]
        e.known, e.level = purchases[e.spell], facts.spell_level[e.spell]
        command = records["HeroCommand"](view=7, control=5, hero=7, study=e, interactive=True)
        r = vm.send_one("advanced_classes", "HeroCommand", command)
        asked = [one[1].encode("cp1252") for one in facts.log if one[0] == "ask"]
        assert ([r.prompt] if r.action == 3 else []) == asked
        if asked and answers[0]:
            price, kills = r.price, r.amount
            command.phase = 1
            r = vm.send_one("advanced_classes", "HeroCommand", command)
            assert r.action == 2 or (r.price, r.amount) == (price, kills)
        told = [one[1].encode("cp1252") for one in facts.log if one[0] == "say"]
        assert ([r.prompt] if r.action == 2 else []) == told
        completed = not told and (not asked or answers[0])
        assert (schema.records["HeroCommandResult"]["action"].names.split()[r.action] == "study") == bool(completed)
        cost = r.price if completed else 0
        assert cost == e.gold-facts.gold and (r.study.sound == 1) == (("sound", "Gold01") in facts.log) == (cost > 0)
        selected = r.study.selected if completed else e.current
        assert selected == erm.assoc["i", "acm_cmdSpell_7"], (choice, e.mark, selected)


def secrets(vm, erm, ref, rng, cases):
    """The two classes that a player has to find, lines 34785 to 34906."""
    kinds = "kills click clue".split()
    say = lambda key: drawn(ref.say("AC_Misc." + key).decode("cp1252"))
    for unlock in range(4):
        for kills in (0, 124, 125, 400):
            r = vm.send("OfficerSecret", records["OfficerSecret"](unlock=unlock, number=kills))
            new = kills >= 125 and not unlock & 1
            assert r.unlock == unlock | new and r.message == (say("Fire_Mage_Unlocked") if new else b"")
        for site, coin in ((site, coin) for site in range(-1, 11) for coin in range(2)):
            # 34886 the coin falls before the script asks which obelisk it is.
            with vm.draws(*[] if unlock & 2 else [coin]) as drawings:
                r = vm.send("OfficerSecret", records["OfficerSecret"](kinds.index("clue"), unlock=unlock, number=site))
            assert drawings == [(0, 1)]*(not unlock & 2)
            told = coin and not unlock & 2 and 0 <= site <= 8
            assert r.message == (say(f"The_Riddle_{site+1}") if told else b"") and r.unlock == unlock
    steps = {int(i): int(n) for i, n in re.findall(r"!#SN:W\^Riddle_Click_(\d)\^/(\d+);", erm.source)}
    assert len(steps) == 9
    order = [steps[i]-steps.get(i-1, 0) for i in range(1, 10)]
    for _ in range(cases):
        unlock, clicks, total = rng.randrange(4), 0, 0
        played = list(order)
        if rng.random() < 0.7:
            played[rng.randrange(9)] = rng.randint(40, 48)
        for picture in played + [rng.randint(40, 48)]:
            r = vm.send("OfficerSecret", records["OfficerSecret"](kinds.index("click"), unlock=unlock, number=picture,
                                                                  clicks=clicks, sum=total))
            clicks, total = clicks+1, total+picture
            right = steps.get(clicks, 0) == total
            assert r.music == (b"Quest.wav" if right and clicks > 3 else b"Error.wav" if not right and clicks > 4 else b"")
            new = right and clicks == 9 and not unlock & 2
            assert r.message == (say("Ancient_Com_Unlocked") if new else b"")
            unlock |= 2*new
            if not right:
                clicks = total = 0
            assert (r.unlock, r.clicks, r.sum) == (unlock, clicks, total)


class Book(Facts):
    """A hero who casts, and the table of the spells."""
    def __init__(self, hero, profession, points):
        super().__init__(hero)
        self.profession, self.points, self.spell, self.quick, self.alive = profession, points, 0, 0, 0
        self.action = 1
        self.effect = [0]*280

    def HE(self, erm, params, op, args):
        if op == "B" and args[0] == 2:
            args[1].set(self.profession)
        else:
            super().HE(erm, params, op, args)

    def BG(self, erm, params, op, args):
        args[0].set({"H": self.hero, "S": self.spell, "Q": 0, "A": self.action}[op])

    def BA(self, erm, params, op, args):
        if op == "Q":
            args[0].set(self.quick)
        else:
            super().BA(erm, params, op, args)

    def BM(self, erm, params, op, args):
        assert op == "N"
        args[0].set(self.alive)

    def BU(self, erm, params, op, args):
        assert op == "M"
        self.log.append(("note", args[0]))

    def CM(self, erm, params, op, args):
        assert op == "R"

    def UN(self, erm, params, op, args):
        assert op == "N" and args[0] == 1
        erm.write("z", args[1], f"Spell {args[2]}", None)

    def DL(self, erm, params, op, args):
        if op == "A":
            super().DL(erm, params, op, args)

    def SS(self, erm, params, op, args):
        assert op == "E"
        at = params[0]*4+args[0]
        if isinstance(args[1], Ref):
            args[1].set(self.effect[at])
        else:
            self.effect[at] = args[1]

    def function(self, erm, name, params):
        assert name == "Calc_Class_Points_Original"
        params[3].set(self.points)


def lesson_orders(vm, erm):
    """33129 accepts a canceled order with a spell still in BG:S, but a skipped turn is different."""
    begin = records["BattleCast"](step=6)
    begin.cast.spell, begin.battle.quick = 66, True
    h = begin.leader
    h.human, h.hero, h.profession, h.points[1], h.career.skills[18] = 1, 41, 5, 100, 1
    setup = records["BattleCast"](step=8, leader=h)
    setup.cast.hero, setup.order.humanBattle = h.hero, True
    trainer = vm.send_one("advanced_classes", "BattleCast", setup, creature=-1).force.quickLesson
    for action, first in ((0, 30), (1, 29), (1, 30), (1, 31), (6, 30), (12, 30)):
        erm.reset()
        erm.world = facts = Book(h.hero, h.profession, h.points[1])
        facts.action, facts.spell, facts.quick, facts.skills[18] = action, begin.cast.spell, 1, 1
        erm.write("i", "Spell_Trainer_Mod", 1, None)
        draws = []

        def draw(low, high):
            draws.append((low, high))
            return first if len(draws) == 1 else 0

        erm.random = draw
        erm.at(27329)  # The old Summon handler exits before BG:A0 at 27389.
        erm.at(33114)
        learned = erm.read("i", "SpellTrainerHero41_Spell66", None)
        assert learned == (action in (0, 1) and first <= 30)
        assert draws == [(0, 99)]*(1+learned)
        if action == 1:
            passed = int(first < 30)
            with vm.draws(first, *([0]*passed)) as asked:
                r = vm.send_one("advanced_classes", "BattleCast", begin, creature=-1)
            assert asked == [(0, 99)]*(1+passed) and r.practice.progress[66] == passed
        elif action != 0:
            # The game filters NONE before BG0. Option 73's tent cannot cancel under AC.
            assert trainer and len(draws) == 1
    erm.reset()


def comparable_lesson_rolls(erm, rng, chance, quick=False):
    """Compare every draw in the common domain. fix_casting exercises exact ties."""
    values, ranges = feed(erm, rng)
    roll = erm.random

    def draw(low, high):
        value = roll(low, high)
        threshold = 30 if quick and len(values) == 1 else chance
        if high == 99 and value == threshold:
            values[-1] = (value + 1) % 100
        return values[-1]

    erm.random = draw
    return values, ranges


def lessons(vm, ref, rng, cases):
    """How the spells of a hero grow by casting, lines 32945 to 34778."""
    erm = original(ref, "Calc_Class_Points_Original")
    lesson_orders(vm, erm)
    # Spell, the name of its upgrade and the spell under which its casts are counted.
    kinds = {int(id): (name, int(key)) for id, name, key in re.findall(
        r"^!!if&y4=(\d+)/y8\d>=0;[^!]*!!SN:W\^Hero%Y99_([\w ]+)_Upgrade\^.*?SpellTrainerHero%Y99_Spell(\d+)\^/d\+1", erm.source, re.S | re.M)}
    names = {key: name for name, key in kinds.values()}
    assert len(kinds) == 32 and len(names) == 26
    goals = {key: [n for n in range(2, 1100) if n in map(int, re.findall(r"\by1=(\d+)", block))] for key, block in re.findall(
        r"^!!SN:W\^SpellTrainerHero%Y99_Spell(\d+)\^/\?y1;\s*(!!if\|y1=.*?)!!SN:W\^Hero%Y99_", erm.source, re.S | re.M)}
    table = [vm.send("SpellDefinition", records["SpellDefinition"](id=i)).effect[:] for i in range(70)]
    lines = "Fire", "Earth", "Air", "Water", "Title", "FireExtra"
    shown = dict(zip(lines, ((1, 3), (2, 3), (3, 3), (4, 3), (5, 3), (6, 3))))
    grown = learned = 0
    for _ in range(cases):
        # Remove Obstacle asks for a roll of its own first (24772).
        id = rng.choice(sorted(kinds)) if rng.random() < 0.7 else rng.choice([n for n in range(10, 70) if n != 64])
        begin, end, study = records["BattleCast"](step=6), records["BattleCast"](step=7), records["SpellBook"](view=6)
        begin.cast.spell = end.cast.spell = id
        h, facts = begin.leader, Book(0, rng.randrange(18), rng.choice((-5, 0, 10, 40, 100)))
        adventurer(rng, erm, facts, h, (76, 77, 78, 139))
        h.specialty, h.spellSpecialty = 8, -1
        h.human, h.profession, h.points[1] = 1, facts.profession, facts.points
        h.career.skills[:] = [rng.choice((0, 0, 1, 2, 3, 4, 5)) if n in (14, 15, 16, 17, 18) else 0 for n in range(28)]
        facts.human, facts.skills, facts.spell = True, list(h.career.skills), id
        for step in range(2):
            erm.write("i", f"H3_Scholar_{step}_Hero{h.hero}", int(h.career.skills[18] > 3+step), None)
        begin.battle.quick = facts.quick = rng.random() < 0.3
        end.leader, end.battle.quick, study.leader = begin.leader, begin.battle.quick, h
        # Force minimum scaling for the start alone, keeping ordinary
        # Power for the duration calculation after the spell resolves.
        h.primary[2] = -100
        progress, upgrade = [0]*70, [0]*70
        for key in names:
            upgrade[key] = rng.randrange(len(goals[str(key)]))
            progress[key] = rng.choice((goals[str(key)][upgrade[key]]-1, rng.randrange(120)))
        for key in range(15, 27):
            progress[key] = upgrade[key] = rng.choice((h.level, max(0, h.level+rng.randint(-3, 16))))
        erm.zs.clear()
        facts.effect = [n for row in table for n in row]
        erm.world = facts
        erm.write("i", "Spell_Trainer_Mod", 1, None)
        erm.write("i", "Damage_Spells_Increment", 1, None)
        erm.call("Map_Start_Upgrade_Spells_Reset", (), h.hero)
        for key in range(70):
            erm.write("i", f"SpellTrainerHero{h.hero}_Spell{key}", progress[key], None)
            if key in names:
                erm.write("i", f"Hero{h.hero}_{names[key]}_Upgrade", upgrade[key], None)
        study.progress[:], study.upgrade[:] = progress, upgrade
        case = h.hero, id, h.level, list(h.career.skills[14:19]), facts.worn, bool(begin.battle.quick)

        # The table of the hero, a right click on the picture of the specialty.
        erm.at(32945)
        r = vm.send("SpellBook", study)
        for name, page in zip(lines, (0, 1, 2, 3, 4, 5)):
            assert seen(r.pages[page].value) == seen(drawn(facts.items[shown[name]])), (case, name)

        quota, chance = outputs(erm, 1, 2)
        erm.call("Spell_Trainer_Calc", [h.hero, quota, chance])
        begin.cast.mastery = rng.randrange(4)
        key = kinds[id][1] if id in kinds else id
        unit = {11: 50, 13: 35, 27: -1, 28: -1, 30: -1, 37: 5, 38: 80, 39: 100, 54: -1, 56: 5}.get(key, 1)
        gain = unit * upgrade[key] if id in kinds else 0
        # Traps carry the upgrade in the caster's sheet before the attack.
        base = table[id][begin.cast.mastery]
        r = records["BattleCastResult"](creature=-1)
        r.change.effect = base + (gain if id in (11, 13) else 0)
        r.practice.progress[:], r.practice.upgrade[:] = progress, upgrade
        values, ranges = comparable_lesson_rolls(erm, rng, chance.of, begin.battle.quick)
        erm.at(33114)
        with vm.draws(*values) as asked:
            vm.send_one("advanced_classes", "BattleCast", begin, r)
        assert asked == ranges, (case, asked, ranges)
        end.order.lesson = id in kinds and bool(erm.read("i", "Flag_V898_Value", None))
        assert r.change.lesson == end.order.lesson, (case, r.change.lesson, end.order.lesson)
        scaling = 7 if id == 36 else -7 if 30 <= id <= 33 else 0
        assert r.change.effect == base + scaling + gain, (case, r.change.effect, base, gain)
        old = (-gain if id == 28 else gain) if end.order.lesson else 0
        assert facts.effect[id*4+3] == table[id][3] + old, (case, old)
        after = [erm.read("i", f"SpellTrainerHero{h.hero}_Spell{key}", None) for key in range(70)]
        assert list(r.practice.progress) == after and list(r.practice.upgrade) == upgrade, case

        # Its end, sometimes with a stack that it has hurt.
        count = rng.choice((0, 0, 1, 2, 5))
        erm.write("i", "Upgrade_Counter", count, None)
        if rng.random() < 0.7:
            spell, end.tier, alive = rng.randint(15, 26), rng.randrange(7), rng.randrange(2)
            end.name, end.order.hitSpell = f"Spell {spell}".encode(), spell
            end.subject.life, facts.alive = 1 if alive else 2, 10*alive
            for name, value in (("Flag_V896_Value", 1), ("Spell_Number_Damage", spell), ("ST_Stack_Number1", 3), ("Monster_Level", end.tier)):
                erm.write("i", name, value, None)
        d = records["BattleCastResult"](creature=-1)
        d.practice.progress[:], d.practice.upgrade[:], d.practice.state.lessons = after, upgrade, count
        facts.log.clear()
        values, ranges = comparable_lesson_rolls(erm, rng, chance.of)
        erm.at(33423)
        erm.at(34240)
        with vm.draws(*values) as asked:
            vm.send_one("advanced_classes", "BattleCast", end, d)
        assert asked == ranges, (case, asked, ranges)
        assert list(d.practice.progress) == [erm.read("i", f"SpellTrainerHero{h.hero}_Spell{key}", None) for key in range(70)], case
        for key, name in names.items():
            assert d.practice.upgrade[key] == erm.read("i", f"Hero{h.hero}_{name}_Upgrade", None), (case, name)
        assert d.practice.state.lessons == erm.read("i", "Upgrade_Counter", None), case
        told = [seen(drawn(text)) for what, text in facts.log if what == "note"]
        assert [seen(n.text) for n in d.finish.messages if n.text] == told, (case, told)
        assert [n.sound for n in d.finish.messages if n.sound] == [b"CLIMAX.wav"]*len(told)
        grown += list(d.practice.upgrade[27:]) != upgrade[27:]
        learned += list(d.practice.progress[15:27]) != after[15:27]
    assert grown > cases/20 and learned > cases/20, (grown, learned)


class Duel(Facts):
    """The heroes of a battle, and for a side without one the number -1."""
    def __init__(self, sides, quick):
        super().__init__(sides[0].hero if sides[0] else -1)
        self.sides, self.quick, self.mana = sides, quick, 0

    def number(self, side):
        return self.sides[side].hero if self.sides[side] else -1

    def HE(self, erm, params, op, args):
        side = next((one for one in self.sides if one and one.hero == params[0]), None)
        if side is None:
            # Nobody: the scripts ask it all the same, and nothing changes.
            assert params[0] == -1 and op == "A"
        elif op == "X":
            for target, value in zip(args, side.special):
                target.set(value)
        elif op == "M":
            args[1].set(int(side.learned))
        elif op == "I":
            self.mana += 1
        else:
            side.HE(erm, params, op, args)

    def BH(self, erm, params, op, args):
        assert op == "N"
        args[0].set(self.number(params[0]))

    def BA(self, erm, params, op, args):
        for side, target in zip(args[::2], args[1::2]) if op == "H" else ():
            target.set(self.number(side))
        if op == "Q":
            args[0].set(self.quick)
        elif op == "O":
            for target in args:
                target.set(3)


def casters(vm, ref, rng, cases):
    """Who may cast more than once a round, and what the weeks of magic do at the start of a battle."""
    helpers = 74, 83, 84, 58, 59
    erm = original(ref, *(f"AC_Function_{n}" for n in helpers))
    flags = [("grand", "Double_Cast_{er}"), ("master", "Master_Mage_Extra_Cast_{}"), ("tomes", "Elemental_Set_{}"),
             ("special", "Special_Hero_Extra_Cast_{T}")]
    special = 10, 25, 59, 61, 77, 95, 108, 120, 139, 9, 14, 24, 33, 40, 46, 63, 107, 137, 88, 129
    for case in range(cases):
        week = rng.choice((0, 31, 32, 33, 34, 37, 38, 39, 40, 41, 44, rng.randrange(47)))
        human = case % 2 == 0
        quick = rng.random() >= 0.8
        if case < 6:
            week, quick = (34, 41, 44)[case//2], True
        erm.reset()
        sides = []
        orders = [records["BattleCast"](step=8) for _ in range(2)]
        for side, order in enumerate(orders):
            order.cast.hero = -1
            order.order.side, order.order.week, order.order.humanBattle = side, week, human
            order.battle.quick = quick
            h = order.leader
            if side and rng.random() < 0.3:
                sides.append(None)
                continue
            facts = Facts(0)
            # Of the two sides one has the even numbers.
            adventurer(rng, erm, facts, h, (86, 87, 88, 89), [n for n in rng.choice((special, range(156))) if n % 2 == side])
            kind = rng.choice((0, 1, 3, 3, 3))
            what = rng.choice(((8, 14, 15, 16, 17, 25), (30, 36, 54), (*range(13, 27), *range(37, 56)))[min(kind, 2)])
            facts.special = kind, what, *[0]*5
            h.specialty, h.spellSpecialty = what if kind == 0 else -1, what if kind == 3 else -1
            facts.learned = order.known = rng.random() < 0.8
            order.cast.hero = h.hero
            sides.append(facts)
        erm.world = duel = Duel(sides, quick)
        duel.human = human
        erm.write("i", "Magic_Week_Number", week, None)
        replies = [records["BattleCastResult"](creature=-1) for _ in orders]
        for side, reply in enumerate(replies):
            force = reply.force
            force.hastened = force.slowed = 1
            erm.write("i", f"Week_Haste_Cast{side}", 1, None)
            erm.write("i", f"Week_Slow_Cast{side}", 1, None)
        values, ranges = feed(erm, rng, (49, 50))
        for line in (3024, 14119, 27722, 27916, 30164, 29844):
            erm.at(line)
        with vm.draws(*values) as asked:
            for order, reply in zip(orders, replies):
                vm.send_one("advanced_classes", "BattleCast", order, reply)
            visible = records["BattleCast"](step=9)
            visible.order.week, visible.order.humanBattle, visible.battle.quick = week, human, quick
            gift = vm.send_one("advanced_classes", "BattleCast", visible, creature=-1).gift
        assert asked == ranges
        word = lambda name: erm.read("i", name, None)
        school = {37: 2, 38: 4, 39: 8, 40: 1}.get(week, 0) if human else 0
        assert all(reply.force.weekSchool == school for reply in replies)
        for side, facts in enumerate(sides):
            force = replies[side].force
            assert not force.quickLesson   # Spell Trainer is disabled here.
            assert force.hastened == word(f"Week_Haste_Cast{side}") and force.slowed == word(f"Week_Slow_Cast{side}")
            for field, name in flags[1:]:
                name = name.format(("att", "def")[side], T=("Att", "Def")[side])
                assert getattr(force, field) == (facts is not None and word(name)), (name, facts and facts.special, orders[side].leader.level)
            # AC 27722 divides four defender specialties using the wrong local.
            # Both armies follow the attacker's divisors and Uland exclusion.
            h = orders[side].leader
            spell = h.spellSpecialty
            steps = {13: 10, 15: 7, 16: 8, 17: 10, 18: 16, 19: 15, 20: 10,
                     21: 10, 22: 13, 23: 12, 24: 15, 38: 12, 39: 12}
            expert = (h.level // steps.get(spell, 1)
                      if facts and orders[side].known and 13 <= spell <= 39 and spell != 37 else 0)
            assert force.expert == expert, (side, spell, expert)
            if facts and (side == 0 or spell not in (17, 18, 37, 38, 39) and orders[0].leader.spellSpecialty != 37):
                assert force.expert == word(("Magic_Specialists_Att", "Magic_Specialists_Def")[side])
            assert force.week == (facts is not None)*(word(f"Magic_Week_34_{('att', 'def')[side]}") + word(f"Magic_Week_41_{('att', 'def')[side]}"))
        assert gift.mana == (10 if duel.mana else 0) and duel.mana in (0, sum(s is not None for s in sides))
        given = {one[1] for one in duel.log if one[0] == "AC_Function_84"}
        assert given == ({week} if human and week in (31, 32, 33) else set())
        for side, reply in enumerate(replies):
            assert reply.opening == ({31: 41, 32: 43, 33: 46}[week] if given and sides[side] else 0)


class Pupil(Facts):
    """A hero who gets spells, which only the log keeps."""
    def HE(self, erm, params, op, args):
        assert op == "M"
        if isinstance(args[1], Ref):
            args[1].set(0)
        else:
            self.log.append(("spell", args[0], args[1]))

    def CM(self, erm, params, op, args):
        for target, value in zip(args, self.click[op]):
            target.set(value)


def weeks(vm, ref, rng, cases):
    """The weeks of magic: the draw, the message and the spells of a school."""
    erm = original(ref)
    met = set()
    with vm.profile("advanced_classes"):
        def forecast(e):
            return vm.send_one("advanced_classes", "Turn", e)

        for day, weekday, first in ((1, 1, 1), (8, 1, 0), (9, 2, 1)):
            with vm.draws():
                r = forecast(records["Turn"](phase=1, first=first, day=day, weekday=weekday))
                assert not r.forecast.write and not r.step and not r.prompt.kind
        with vm.draws(35):
            r = forecast(records["Turn"](phase=1, first=1, day=8, weekday=1))
            assert r.forecast.write and r.forecast.week == 35 and not r.step and not r.prompt.kind
        for n in range(47):
            for second in range(2):
                erm.reset()
                for name, value in (("timerOnce", 1), ("timerDay", 8), ("timerWeekDay", 1), ("Critical_Sorcery_Mod", 1), ("Reworked_Magic_Specialists_Mod", 1)):
                    erm.write("i", name, value, None)
                erm.world = facts = Facts(0)
                values, ranges = [], []

                def draw(low, high):
                    values.append(n if not values else second)
                    ranges.append((low, high))
                    return values[-1]
                erm.random = draw
                erm.at(29587)
                week = erm.read("i", "Magic_Week_Number", None)
                e = records["Turn"](phase=1, first=1, day=8, weekday=1, interactive=1)
                with vm.draws(n, *(n+one for one in values[1:])) as asked:
                    r = forecast(e)
                # The second draw of the script is added to the first.
                assert asked == [(0, 46), *((n, n+high) for low, high in ranges[1:])]
                (_, text, ((picture, item),)), = facts.log
                assert r.forecast.write and r.forecast.week == week and not r.prompt.kind and r.step
                e.step, e.reply, e.magicWeek = r.step, 1, r.forecast.week
                with vm.draws():
                    shown = forecast(e)
                assert not shown.step and not shown.forecast.write and shown.prompt.count == 1
                icon = shown.prompt.pictures[0]
                assert (seen(shown.prompt.text), icon.kind, icon.number) == (seen(drawn(text)), picture, item), n
                met.add(week)
                # The same message on a right click on End Turn.
                erm.world = facts = Pupil(0)
                facts.click = {"F": [512], "I": [12], "S": [0]}
                erm.at(29838)
                (_, text, ((picture, item),)), = facts.log
                press = records["ScreenCommand"](device=2, down=1, magicWeek=week,
                                                  role=schema.screenRole.names.split().index("endTurn"))
                click = vm.send_one("advanced_classes", "ScreenCommand", press, picture=-1)
                assert schema.screenAction.names.split()[click.action] == "notice" and click.allowNative
                assert (seen(click.notice), click.picture, click.item) == (seen(drawn(text)), picture, item), week
        assert len(met) == 40, len(met)
        for n in range(47):
            erm.world = facts = Pupil(0)
            erm.call("AC_Function_83", [0, n])
            e = records["BattleCast"](step=9)
            e.order.week, e.order.humanBattle = n, True
            r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1)
            assert [("spell", id, 1) for id, lent in enumerate(r.gift.spells) if lent] == facts.log, n


SKILLS = {7: "Wisdom", 8: "Mysticism", 14: "Fire Magic", 15: "Air Magic", 16: "Water Magic", 17: "Earth Magic", 18: "Scholar",
          24: "Intelligence", 25: "Sorcery", 26: "Resistance"}


def skilled(rng, erm, facts, h, ids=SKILLS):
    """Ranks up to Grandmaster in these skills."""
    for id in ids:
        rank = h.career.skills[id] = rng.choice((0, 1, 2, 3, 4, 4, 5, 5))
        facts.skills[id] = rank
        for step in range(2):
            erm.write("i", f"H3_{SKILLS[id]}_{step}_Hero{h.hero}", int(rank > 3+step), None)


class Struck(Duel):
    """A spell hurts a stack. The stacks have the numbers of the scripts, 0 to 41."""
    codes = dict(none=0, hero=1, move=2, defend=3, attack=6, shoot=7, cast=10)
    first = None

    def __init__(self, sides, e, stacks, actor, target, aim, schools):
        super().__init__(sides, e.quick)
        self.e, self.stacks, self.actor, self.target, self.aim, self.schools = e, stacks, actor, target, aim, schools
        self.action = self.codes[schema.hitOrder.names.split()[e.action]]
        self.damage, self.log = e.damage, []

    def side(self, number):
        return next((one for one in self.sides if one and one.hero == number), self.first)

    def HE(self, erm, params, op, args):
        # The number of the hero whose turn it is stands for a hero too.
        number = self.number(self.e.acting) if params[0] == -1 else params[0]
        if op == "I":
            side = self.side(number)
            if isinstance(args[0], Ref):
                args[0].set(side.mana)
            else:
                side.mana = args[0] + side.mana*isinstance(args[0], Delta)
        elif op == "O":
            args[0].set(number)
        elif op == "F":
            # Nobody (22107) has no Master of Fire, so that the value does not count.
            args[2].set(self.side(number).power if number >= 0 else 0)
        elif op == "X":
            super().HE(erm, [number], op, args)
        elif number >= 0:
            Facts.HE(self.side(number), erm, [number], op, args)

    def CO(self, erm, params, op, args):
        officer = self.side(params[0]).commander
        args[1].set({("X", 2): officer.level, ("S", 4): officer.magic}[op, args[0]])

    def OW(self, erm, params, op, args):
        assert op == "I"
        args[1].set(int(not self.side(erm.value(args[0])).human if erm.value(args[0]) >= 0 else 0))

    def BG(self, erm, params, op, args):
        args[0].set({"A": self.action, "S": getattr(self.e, "extra", getattr(self.e, "spell", -1) if self.action == 1 else -1), "Q": self.e.acting, "H": self.number(self.e.acting),
                     "N": self.actor, "E": self.aim}[op])

    def MR(self, erm, params, op, args):
        if op != "F":
            args[0].set(self.target if op == "N" else getattr(self.e, {"D": "basic", "S": "spell"}[op]))
        elif isinstance(args[0], Ref):
            args[0].set(self.damage)
        else:
            self.damage = args[0] + self.damage*isinstance(args[0], Delta)
            self.assigned = True

    def BM(self, erm, params, op, args):
        if params[0] < 0:
            return
        stack = self.stacks[params[0]]
        if op in "MV":
            self.log.append((op, params[0], *args))
        elif op == "G":
            args[1].set(stack["turns"].get(erm.value(args[0]), 0))
            args[2].set(3)
        elif isinstance(args[0], Ref):
            args[0].set(stack[op])
        else:
            stack[op] = args[0]

    def BA(self, erm, params, op, args):
        if op != "Q" or isinstance(args[0], Ref):
            super().BA(erm, params, op, args)

    def MA(self, erm, params, op, args):
        assert op == "L"
        args[1].set(self.stacks[self.actor]["tier"])

    def BU(self, erm, params, op, args):
        assert op == "M"
        self.log.append(("note", args[0]))

    def SS(self, erm, params, op, args):
        args[0].set(self.schools[params[0]])

    def UN(self, erm, params, op, args):
        assert op == "C"
        args[2].set(self.e.automatic if args[1] == 1 else 0)

    def function(self, erm, name, params):
        side = self.side(params[0])
        if name == "Intelligence_Set_Spell_Points":
            params[2].set(side.maximum)
        else:
            assert name == "Check_Com_Masteries"
            o = side.commander
            given = {2: o.master, 5: o.path, 6: o.dwarf, 7: o.golem, 11: o.traits[5], 12: o.traits[6]}
            for i, target in enumerate(params, 1):
                if isinstance(target, Ref):
                    target.set(given[i])


def corrected_spell_hit(erm, lines, shown_only):
    """Run MR1 with the corrected commander arguments, percentage rolls and flat armor timing."""
    world = erm.world
    e, target, aim = world.e, world.target, world.aim
    own, home, roll = world.sides[e.acting], world.number(e.target.side), erm.random
    commanded = world.action == 10 and 174 <= e.actor.unit <= 191 and own is not None

    def resistance(low, high):
        # 12200-1 compare with <=. Use a one-based roll for an exact percentage.
        assert (low, high) == (0, 100)
        return 1 + roll(0, 99)

    def commander(spell, stack):
        damage, cost = outputs(erm, 1, 2)
        erm.random = resistance
        erm.call("ACM_Calc_Commander_Spell_damage", [own.hero, damage, spell, 1, stack, 0, cost, world.number(stack//21)])
        erm.random = roll
        return damage.of, cost.of

    for line in lines:
        if e.quick and line in shown_only:
            continue
        if line == 10840 and commanded and e.actor.unit in (179, 188) and aim >= 0 and e.sides[e.acting].gold < 1000000:
            # 10863 omitted the aimed hero. Retain the ERM payout, limit and notification.
            damage, _ = commander(15, aim)
            erm.part(10848, 10850, {12: e.acting})
            erm.part(10864, 10872, {5: own.hero, 7: e.aimLife, 10: damage, 33: e.sides[e.acting].gold})
        elif line == 11723 and commanded:
            # Hero zero can cast too. 11754 grants the Arch Mage's ten points to path 14.
            damage, cost = commander(e.spell, target)
            chance = attack = power = 0
            if e.target.side != e.acting:
                chance, power = outputs(erm, 1, 2)
                erm.call("H3_Calc_Crit_Chance_and_Damage", [own.hero, chance, power, 1, home, e.spell, target])
                o = own.commander
                chance = chance.of + o.master*{4: 15, 14: 10}.get(o.path, 0) + 15*(o.inherited == 4)
                attack, power = roll(0, 99), power.of
            args = {5: target, 9: attack, 16: chance, 20: damage, 50: own.hero, 60: cost, 99: power}
            erm.part(11759, 11763, args)
            erm.part(11767, 11773, args)
        elif line == 13641 and world.action == 1 and e.human and own.hero == 0:
            erm.part(13655, 13688, {4: own.hero})
        elif line == 17277:
            # All the spells in this group deal damage. Ignore the destination hex in BG:S.
            continue
        elif line == 19210:
            world.assigned = False
            erm.at(line)
            # 12190-4 already applied the protection unless 19223 replaced that damage.
            if home >= 0 and (not commanded or world.assigned):
                erm.part(17286, 17298, {99: home})
        elif line == 22094:
            damage = world.damage
            erm.at(line)
            if 0 < damage <= 10 and world.damage == 0:
                assert e.spell == 13 and world.actor == target and e.target.turns[13] > 0
                world.damage = damage
        else:
            erm.at(line)


def school_teams(e, step):
    """Project the interpreter's two heroes into the shared battle context."""
    hit = records["DamageContext"](step=step, spell=e.spell)
    hit.battle.controller = e.acting
    for side, s in enumerate(e.sides):
        team, h = hit.teams[side], s.leader
        team.leader.hero = h.hero if s.present else -1
        team.leader.level, team.leader.specialty, team.leader.spellSpecialty = h.level, h.specialty, h.spellSpecialty
        pieces = [i for i, equipped in enumerate(h.worn) if equipped]
        team.leader.worn[:] = pieces + [-1]*(19-len(pieces))
        team.career, team.officer, team.human, team.name = h.career, s.officer, s.human, s.name
        team.power, team.mana, team.maximum = h.primary[2], s.mana, s.maximum
        team.ward, team.resisted, team.aura = e.ward[side], e.resisted[side], e.aura[side]
        team.discoveries[:], team.victories[:] = h.discoveries[:], h.victories[:]
    hit.caster = hit.teams[e.acting].leader
    return hit


def school_context(e, actor, target, share):
    hit = school_teams(e, 5)
    hit.base, hit.battle.quick = e.basic, e.quick
    for out, source, slot in ((hit.impact.source, e.actor, actor), (hit.impact.target, e.target, target)):
        out.hp, out.stack.slot = source.life, slot % 21
        for field in ("side", "hex", "unit", "count", "health", "speed", "defense"):
            setattr(out.stack, field, getattr(source, field))
    m = hit.school
    m.order, m.automatic, m.paid, m.opening, m.boosted = e.action, e.automatic, e.paid, e.opening, e.boosted
    m.week, m.mines, m.gold, m.tier = e.week, e.mines, e.sides[e.acting].gold, e.actor.tier
    m.wall, m.shocked = e.target.turns[13], e.target.turns[19] > 0
    m.aim.unit, m.aim.side = e.aimUnit, e.aimSide
    m.aim.count, m.aim.health = int(e.aimLife > 0), e.aimLife
    if share:
        m.power = share.power
        m.upgrade = m.arrowUpgrade = share.upgrade
    return hit


def critical_outcome(vm, e, chance, power, case):
    """Check the observable critical threshold against an ordinary enemy.

    The game can roll 0 through 99. At either extreme only the guaranteed
    result is possible. Keep the two critical weeks and the target's shock
    but exclude unrelated weekly damage, stacks and mastery effects.
    """
    hit = school_teams(e, 5)
    hit.spell, hit.base, hit.battle.quick = 15, 10000, True
    hit.teams[e.acting].human = True
    hit.school.order = schema.hitOrder.names.split().index("hero")
    hit.school.shocked = e.target.turns[19] > 0
    hit.school.week = e.week if e.week in (5, 6) else 0
    hit.impact.target.stack.side = 1 - e.acting
    hit.impact.target.hp = 1000000
    foe = e.sides[1 - e.acting]
    cover = 50 * sum(foe.leader.worn[item] for item in (37, 39, 43)) if foe.present else 0
    rolls = ([min(99, chance - 1)] if chance > 0 else []) + ([max(0, chance)] if chance < 100 else [])
    for roll in rolls:
        with vm.draws(roll) as asked:
            r = vm.send_one("advanced_classes", "BattleDamage", records["BattleDamage"](hit=hit), damage=hit.base)
        assert asked == [(0, 99)]
        assert (r.cue.effect == 82) == (roll < chance), (case, roll, chance, r.cue.effect)
        expected = r.school.dealt * (power if roll < chance else 100) // 100
        assert r.school.dealt > 0 and r.damage == max(0, expected - cover), (case, roll, power, r.damage, expected, cover)


def struck(vm, ref, rng, cases):
    """What a hero adds to a spell, and what a spell does to a stack."""
    erm = original(ref, "Check_Com_Masteries", "Intelligence_Set_Spell_Points")
    definitions = [vm.send("SpellDefinition", records["SpellDefinition"](id=i)) for i in range(70)]
    schools = [row.schools for row in definitions]
    # Every trigger for the damage of a spell but the lessons, and those that the quick combat leaves out.
    lines = [int(n) for n in re.findall(r"^(\d+)$", "\n".join(
        str(erm.source.count("\n", 0, found.start())+1) for found in re.finditer(r"^!\?MR1\b", erm.source, re.M)), re.M)]
    lines = [n for n in lines if n not in (28258, 28285, 34533)]
    shown_only = [n for n in lines if "-936" in erm.source.split("\n")[n-1]]
    assert len(lines) == 17 and len(shown_only) == 5, (lines, shown_only)
    pieces = [20, 21, 22, 23, 24, 26, 27, 28, 29, 30, 37, 39, 43, 46, 48, 57, 58, 59, 76, 77, 78, 86, 87, 88, 89, 106, 124, 127, 128,
              135, 139, 170]
    sets = [(41, 42, 43, 44, 39, 40), (11, 17, 23, 29, 101), (7, 16, 100, 28, 21), (103, 13, 22, 25, 9, 98), (104, 14, 20, 26, 8, 56),
            (31, 32, 33, 34, 35, 36), (79, 80, 81, 82), (163, 168, 165), (57, 58, 59), (45, 46, 47, 48)]
    damaging = (11, 13, *range(15, 27), 57)
    orders = schema.hitOrder.names.split()
    met = {}
    for case in range(cases):
        e = SimpleNamespace(spell=rng.choice(damaging), visible=int(rng.random() < 0.8), quick=int(rng.random() < 0.15),
                            automatic=int(rng.random() < 0.2), acting=rng.randrange(2), week=rng.choice((0, 8, 36, rng.randrange(47))),
                            boosted=int(rng.random() < 0.2), mines=rng.choice((0, 1, 2, 5)), human=0, paid=0,
                            ward=[0, 0], resisted=[0, 0], aura=[0, 0],
                            sides=(records["HitSide"](), records["HitSide"]()), actor=records["HitStack"](), target=records["HitStack"]())
        if e.quick:
            e.visible = 0
        order = "hero" if e.spell == 57 or rng.random() < 0.4 else rng.choice(("move", "attack", "attack", "cast", "cast", "shoot"))
        if order in ("move", "attack"):
            e.spell = rng.choice((11, 11, 13, e.spell))
        e.action = orders.index(order)
        e.opening = order == "hero" and not e.quick and rng.random() < 0.3
        e.damage = rng.choice((1, 9, 10, 11, 60, rng.randint(1, 5000)))
        e.basic = e.damage + rng.choice((0, 0, rng.randrange(500)))
        erm.reset()
        sides = []
        for side in range(2):
            s = e.sides[side]
            if rng.random() < 0.15 and not (order in ("hero", "cast") and side == e.acting):
                sides.append(None)
                continue
            s.present, facts = 1, Facts(0)
            worn = {*rng.sample(pieces, 6), *rng.choice(sets), *(rng.choice(sets) if rng.random() < 0.3 else ())}
            # Hero 0 has rules of its own. Of the two sides one has the even numbers.
            adventurer(rng, erm, facts, s.leader, worn, [n for n in ((0, 1) if rng.random() < 0.15 else range(156)) if n % 2 == side])
            h, id, word = s.leader, s.leader.hero, lambda name, value: erm.write("i", name, value, None)
            skilled(rng, erm, facts, h)
            h.primary[2] = facts.power = rng.choice((0, 3, 20, 99))
            what = rng.choice(((0, 7), (0, 18), (0, 14), (0, 15), (0, 16), (0, 17), (3, 57), (3, 15), (1, 7), (1, 18), (3, 7)))
            facts.special = *what, *[0]*5
            h.specialty, h.spellSpecialty = what[1] if what[0] == 0 else -1, what[1] if what[0] == 3 else -1
            s.human, s.name = h.human, b"Solmyr"
            s.maximum = facts.maximum = rng.choice((10, 100, 300))
            s.mana = facts.mana = rng.choice((0, 2, 5, s.maximum*95//100-1, s.maximum*95//100, 500))
            o = facts.commander = records["Officer"](
                level=rng.choice((1, 20, 21, 30, 31, 40, 41, 45, 46, 50, 51, 75)), magic=rng.randrange(6), master=rng.random() < 0.5,
                path=rng.choice((0, 4, 4, 14, 14, 5, 29, 29)), dwarf=rng.randrange(40), golem=rng.randrange(60),
                hero=id)
            o.traits[:] = [rng.choice((100, 100, 130, 250)) for _ in range(8)]
            # Only an Ancient remembers the class before.
            o.inherited = rng.choice((0, 4))*(o.path == 29)
            s.officer = o
            word(f"Commander_{id}_Ancient_Caster", int(o.inherited == 4))
            s.gold = rng.choice((0, 0, 999990, 1000000))
            word("Brute_Gold_Def" if side else "Brute_Gold_Att", s.gold)
            e.ward[side], e.resisted[side] = rng.choice((0, 1, 2, 3, 3)), rng.choice((0, h.level-1, h.level))
            word(f"WM_MR_Ench_{id}", e.ward[side])
            word(f"Ultimate_MR_Eff_{id}", e.resisted[side])
            word(f"Battlemage_Precast_{side}", int(not e.opening or side != e.acting))
            sides.append(facts)
        own, foe = sides[e.acting], sides[1-e.acting]
        word = lambda name, value: erm.write("i", name, value, None)
        read = lambda name: erm.read("i", name, None)
        for name, value in dict(Magic_Week_Number=e.week, battle_current_side=e.acting, battle_isVisible=e.visible, landmine_var=e.mines, Incinerate=-1,
                                Real_Attack_0=1, Magic_Arrow_dmg_increment=2, Specialists_SP_Damage_increase=e.boosted,
                                Specialists_SP_Damage_spell_bonus=125, Critical_Sorcery_Mod=1, Cast_Hit_Counter=e.paid, MA_Stack_Number=-1).items():
            word(name, value)
        for i, value in enumerate((e.acting, sides[0].hero if sides[0] else -1, sides[1].hero if sides[1] else -1)):
            erm.v[9280+i] = value

        # The stacks.
        stacks = {}

        def stack(record, side, unit, slot=None):
            number = 21*side + (rng.choice((0, 3, 20)) if slot is None else slot)
            if number not in stacks:
                count, health = rng.choice((1, 7, 300)), rng.choice((1, 20, 300))
                stacks[number] = dict(T=unit, I=side, N=count, H=health, L=rng.randrange(health), S=rng.choice((1, 3, 4, 5, 9, 15)),
                                      D=rng.choice((0, 1, 3, 40)), P=number, F=0, tier=rng.randrange(7),
                                      turns={n: rng.choice((0, 0, 1, 5, 6, 15)) for n in (13, 19)})
            s = stacks[number]
            record.unit, record.side, record.count, record.health, record.hex, record.tier = s["T"], s["I"], s["N"], s["H"], number, s["tier"]
            record.life, record.speed, record.defense, record.control = s["N"]*s["H"]-s["L"], s["S"], s["D"], side
            for spell, turns in s["turns"].items():
                record.turns[spell] = turns
            return number
        units = (0, 32, 33, 116, 117, 145, 146, 147, 148, 174, 179, 188)
        actor = stack(e.actor, e.acting, rng.choice((179, 188, 174, 182, 192)) if order == "cast" else rng.choice((13, 150, 192)))
        if order in ("move", "attack") and rng.random() < 0.6:
            target = stack(e.target, e.acting, 0, actor % 21)
        else:
            target = stack(e.target, rng.choice((e.acting, 1-e.acting, 1-e.acting)), rng.choice(units))
        e.slot = target
        aim = target if rng.random() < 0.8 else -1
        e.aimUnit, e.aimLife = (stacks[aim]["T"], e.target.life) if aim >= 0 else (-1, 0)
        e.aimSide = e.target.side

        # What the hero adds, for this spell and for the Magic Arrow of a Brute.
        world = erm.world = Struck(sides, e, stacks, actor, target, aim, schools)
        share = None
        if own:
            s, h = e.sides[e.acting], e.sides[e.acting].leader
            h.discoveries[1], h.discoveries[2], h.discoveries[3] = (rng.choice((0, 0, 9)) for _ in range(3))
            h.victories[1] = rng.choice((0, 5, 20))
            share = SimpleNamespace(power=records["SpellPower"](), upgrade=rng.choice((0, 7)))
            p = share.power
            p.mana, p.maximum, p.arrows, p.rings = s.mana, s.maximum, rng.choice((0, 12)), rng.choice((0, 2, 11))
            p.foresight.spell, p.foresight.power = rng.choice((0, 15, e.spell)), rng.randrange(1, 30)
            for name, value in {f"Magic_Arrow_Hero{h.hero}": p.arrows, f"Magi_Set_Count_Hero{h.hero}": p.rings,
                                f"Mage_Set_Count_Hero{h.hero}": h.victories[1], f"Arcane_Prophet_Spell_{h.hero}": p.foresight.spell,
                                f"Arcane_Prophet_Spell_Damage{h.hero}": p.foresight.power, "Spell_Trainer_Mod": 1, "Damage_Spells_Increment": 1,
                                f"SpellTrainerHero{h.hero}_Spell{e.spell}": share.upgrade, f"SpellTrainerHero{h.hero}_Spell15": share.upgrade,
                                f"ACM_Reward_Spell_Damage_{h.hero}": h.discoveries[1], f"ACM_Reward_Spell_Crit_Chance_{h.hero}": h.discoveries[2],
                                f"ACM_Reward_Spell_Crit_Damage_{h.hero}": h.discoveries[3]}.items():
                word(name, value)
            about = h.hero, h.level, dict(own.worn), list(h.career.skills), own.special[:2], e.spell, e.week
            # The book uses the hero's percentage to adjust the actual
            # damage bonus. Give the preview enough Power to expose a
            # one-point difference without rounding it away.
            book = records["SpellBook"](leader=h, power=p, area=108)
            book.leader.primary[2] = 20
            book.upgrade[15] = book.upgrade[e.spell] = share.upgrade
            with vm.draws():
                values = vm.send("SpellBook", book)
            for id in (15, e.spell):
                percent, extra, chance, power = outputs(erm, 1, 4)
                erm.call("H3_Calc_Normal_Spell_Damage", [h.hero, percent, extra, 1, id, 0])
                erm.call("H3_Calc_Crit_Chance_and_Damage", [h.hero, chance, power, 1, foe.hero if foe else -1, id, target])
                row = definitions[id]
                plain = 20 * row.power + row.effect[values.rank[id]]
                gain = plain * percent.of // 100 - plain
                if id in (11, 13):
                    gain = (50 if id == 11 else 35) * share.upgrade
                assert values.effect[id] == gain, (about, id, values.effect[id], gain)
            critical_outcome(vm, e, chance.of, power.of, about)
            e.human = h.human

            # The right button on a spell of an Arch Mage, line 37193.
            if e.spell in range(15, 27):
                # Before selecting a stack, the opposing hero is known. A preview never rolls resistance.
                study = records["BattleEstimate"](hit=school_context(e, actor, target, share))
                study.hit.step = 6
                study.hit.impact.target.stack.unit = -1
                study.hit.teams[e.acting].officer.path = 14
                damage, cost, factor = outputs(erm, 1, 3)
                erm.random = lambda low, high: high
                factor.set(world.number(1-e.acting))
                erm.call("ACM_Calc_Commander_Spell_damage", [h.hero, damage, e.spell, 1, -1, 0, cost, factor])
                text = erm.language["AC_Misc.ACM_Com_Buy_Spell_3"]
                for name, value in (("Y50", damage), ("Y51", cost), ("Y52", factor)):
                    text = text.replace(f"%{name}", str(value.of))
                page = records["HeroSheet"](view=7)
                page.study.path = 14
                assert e.spell in vm.send("HeroSheet", page, pages=1).book.spells
                with vm.draws() as drawings:
                    help = vm.send("BattleEstimate", study).help
                assert not drawings and seen(help) == seen(drawn(text)), (help, text)

        before = dict(stacks[target]), dict(stacks[actor])
        values, ranges = feed(erm, rng, (0, 0, 1, 2, 99))
        corrected_spell_hit(erm, lines, shown_only)
        # 22805 can overwrite the preceding hit with zero.
        hit = school_context(e, actor, target, share)
        result = records["BattleDamageResult"](damage=e.damage)
        result.school.burn = -1
        about = case, order, e.spell, e.damage, e.basic, e.week, stacks[target], stacks[actor], [f and f.hero for f in sides], e.acting
        with vm.draws(*values, above=True) as drawings:
            vm.send_one("advanced_classes", "BattleDamage", records["BattleDamage"](hit=hit), result)
            assert [(0, high-low) for low, high in drawings] == ranges, (about, drawings, ranges)
        assert result.damage == world.damage, (about, result.damage, world.damage)
        r, cue = result.school, result.cue
        assert r.lesson == (order == "hero" and own is not None and 10 <= e.spell <= 26)
        t, a = stacks[target], stacks[actor]
        changed = (r.stride, r.speed, r.defense) if target != actor else (r.stride+r.speed, r.stride+r.speed, r.defense)
        assert changed == (a["S"]-before[1]["S"], t["S"]-before[0]["S"], t["D"]-before[0]["D"]), (about, changed)
        told = [seen(drawn(one[1])) for one in world.log if one[0] == "note"]
        assert not e.visible or [seen(n.value) for n in r.notes if n.value] == told, (about, told)
        assert not e.visible or ([cue.sound.upper()] if cue.sound else []) == [
            f"{one[1]}.wav".encode().upper() for one in world.log if one[0] == "sound"], about
        assert not e.visible or ([cue.effect] if cue.effect else []) == [one[2] for one in world.log if one[0] == "V"], about
        casts = {}
        for what, _, *numbers in world.log:
            if what == "M" and numbers and isinstance(numbers[0], int):
                casts[numbers[0]] = numbers
        c = r.influence
        assert ({c.spell: [c.spell, c.turns, c.rank]} if c.spell else {}) == casts, (about, casts)
        if own:
            s = e.sides[e.acting]
            assert max(0, s.mana-r.cost)+r.mana == own.mana, (about, s.mana, r.cost, r.mana, own.mana)
            name = "Brute_Gold_Def" if e.acting else "Brute_Gold_Att"
            assert s.gold+r.gold == read(name), (about, s.gold, r.gold, read(name))
            assert r.dealt == read(f"Magic_Damage_Counter_Hero_{own.hero}"), about
            assert e.resisted[e.acting]+r.gains == read(f"Ultimate_MR_Eff_{own.hero}"), about
        assert r.burn == read("Incinerate") and r.mine == e.mines-read("landmine_var"), about
        assert (r.arrow and aim >= 0) == (read("MA_Stack_Number") >= 0), about
        met["burn"] = met.get("burn", 0)+(r.burn > 0)
        for name in ("mana", "gold", "mine", "arrow", "cost", "gains", "stride", "speed", "defense"):
            met[name] = met.get(name, 0)+bool(getattr(r, name))
    assert cases < 500 or min(met.values()) > 0, met


class Blow(Struck):
    """A stack strikes or shoots another."""
    # The addresses in the program that tell one kind of damage from another, and one more for the second victim of a breath.
    causes = dict(melee=4462398, shot=4455011, around=4456676, fireball=4454752, cloud=4455746, behind=1)
    codes = dict(none=0, attack=6, shoot=7)
    FLAGS = dict(living=16, dragon=1 << 31, steadfast=1024, fireproof=16384, undead=262144, summoned=4194304)

    def __init__(self, sides, e, stacks, actor, target, aim, guard):
        Duel.__init__(self, sides, e.quick)
        self.e, self.stacks, self.actor, self.target, self.aim, self.guard = e, stacks, actor, target, aim, guard
        self.action = self.codes[schema.records["Hit"]["action"].names.split()[e.action]]
        self.kind = self.causes[schema.hitKind.names.split()[e.kind]]
        self.damage, self.stopped, self.log = e.damage, bool(e.blocked), []

    def MF(self, erm, params, op, args):
        if op == "E":
            assert args == [0]
            self.stopped = True
        elif op == "F" and not isinstance(args[0], Ref):
            self.damage = args[0]
        elif op != "D" or isinstance(args[0], Ref):
            args[0].set({"N": self.target, "F": self.damage, "D": self.damage, "W": 0}[op])

    def BM(self, erm, params, op, args):
        if op == "T" and params[0] not in self.stacks:
            args[0].set(-1)
            return
        stack = self.stacks[params[0]]
        if op == "K":
            self.log.append(("hurt", params[0], args[0]))
        elif op == "G":
            args[1].set(stack["turns"].get(erm.value(args[0]), 0))
            if isinstance(args[2], Ref):
                args[2].set(stack["ranks"].get(erm.value(args[0]), 0))
        elif op == "U":
            assert args[0] == 3
            if isinstance(args[1], Ref):
                args[1].set(self.shots)
            else:
                self.shots = args[1] + self.shots*isinstance(args[1], Delta)
        elif op in "SA" and isinstance(args[0], Delta):
            stack[op] += args[0]
        else:
            super().BM(erm, params, op, args)

    def BU(self, erm, params, op, args):
        if op == "E":
            # The first of the hexes around the victim holds another living stack of its side.
            args[1].set(-1 if args[0] else self.beside)
        else:
            super().BU(erm, params, op, args)

    def OW(self, erm, params, op, args):
        if op == "R":
            # A hero's number stands for the player as well.
            self.side(args[0]).funds[args[1]] += args[2]
        else:
            super().OW(erm, params, op, args)

    def MM(self, erm, params, op, args):
        assert op == "S"
        self.log.append(("note", args[0]))

    def CM(self, erm, params, op, args):
        assert op == "D"
        args[0].set(1)

    def MA(self, erm, params, op, args):
        unit = erm.value(args[0])
        args[1].set(next(s["tier" if op == "L" else "H"] for s in self.stacks.values() if s["T"] == unit))

    def UN(self, erm, params, op, args):
        assert op == "C" and args[0] == 42149568
        args[2].set(self.kind)

    def function(self, erm, name, params):
        if name == "ACM_GetActualStackSide":
            params[1].set(self.stacks[params[0]]["control"])
        elif name == "acm_GetStacksInRadius":
            params[3].set(1)
            self.arrays[1] = self.guard
        elif name == "WOG_44_CheckIfMonDrainsLife":
            params[1].set(int(params[0] in (63, 154, 159)))
        elif name == "ACM_Calc_neighbouring_hex_2":
            params[2].set(params[1])
        elif name == "ACM_GetStackHeadPosition":
            params[1].set(0)
        elif name in ("ACM_DrawActionPlay", "ACM_ExecutePhoenixResurrection"):
            self.log.append((name,))
        elif name == "ACM_PlayCustomAnimation":
            pass
        elif name == "Check_Com_Masteries":
            o = self.side(params[0]).commander if params[0] >= 0 else records["Officer"]()
            given = {1: o.level, 2: o.master, 3: o.kills, 5: o.path, 11: o.traits[5], 12: o.traits[6], 13: o.traits[7]}
            for i, target in enumerate(params, 1):
                if isinstance(target, Ref):
                    target.set(given[i])
        else:
            super().function(erm, name, params)

    def absorption(self, erm, guard):
        """Check the released BM:K and model only the intended differences in its transcript."""
        for i, event in enumerate(self.log):
            if event[:2] != ("hurt", guard):
                continue
            life = self.e.guard
            old = self.e.saver and not erm.read("i", "Avenger_Com_Mastery_Flag", None)
            assert not old or event[2] == life - 1
            lethal = old or event[2] >= life
            save = lethal and self.e.saver and self.e.sides[self.e.target.side].officer.master
            amount = life - save if lethal else event[2]
            self.log[i] = ("hurt", guard, amount)
            if self.e.visible:
                text = erm.language["AC_Misc.ACM_Com_Avenger_Absorb"]
                assert self.log[i+1] == ("note", text.replace("%Y50", "0"))
                self.log[i+1] = ("note", text.replace("%Y50", str(amount)))
                notice = ("note", erm.language["AC_Misc.ACM_Com_Avenger_Revive"])
                if old and not save:
                    assert self.log.pop(i-1) == notice
                elif save and not old:
                    self.log.insert(i, notice)
            return save
        return False

    def check_hits(self, r, guard, about):
        """Compare damage, notices and rebirth in the order of era_hits.cpp hit, applyHit and splash."""
        expected = []
        for event in self.log:
            if event[0] == "note" and self.e.visible:
                expected.append(("note", seen(drawn(event[1]))))
            elif event[0] in ("hurt", "ACM_DrawActionPlay", "ACM_ExecutePhoenixResurrection"):
                expected.append(event)
        actual = [("note", seen(n.value)) for n in r.notes if self.e.visible and n.value]
        resolve = [("ACM_DrawActionPlay",), ("ACM_ExecutePhoenixResurrection",)]
        # 37009-37014. The rescue notice precedes BM:K. The absorption notice follows it.
        assert bool(r.absorbed) == (r.transfer >= 0), (about, r.transfer, r.absorbed)
        if r.transfer >= 0:
            actual.append(("hurt", guard, r.transfer))
            if self.e.visible:
                actual.append(("note", seen(r.absorbed)))
            actual.extend(resolve)
        # 38182-38185. The Lich's BM:K0 on a one-point shot is still a hit.
        if r.cloud and self.stacks[self.beside]["flags"]["living"]:
            actual.append(("hurt", self.beside, r.splash))
            actual.extend(resolve)
        assert actual == expected, (about, actual, expected)


def avenger(vm, erm):
    """With 19 HP, distinguish transfers of 18, 19 and 20 and a spent rescue."""
    finish = schema.records["Hit"]["part"].names.split().index("finish")
    attack = schema.records["Hit"]["action"].names.split().index("attack")
    for kind, damage, master, available, transfer, saved in (
            ("behind", 1, True, True, -1, False), ("melee", 1, True, True, 0, False),
            ("melee", 19, True, True, 18, False), ("melee", 20, True, True, 18, True),
            ("melee", 22, True, True, 18, True), ("melee", 22, False, True, 19, False),
            ("melee", 20, False, True, 19, False), ("melee", 20, True, False, 19, False)):
        erm.reset()
        e = records["Hit"](part=finish, kind=schema.hitKind.names.split().index(kind), action=attack,
                           visible=True, damage=damage, guard=19, saver=available)
        e.target.side = 1
        hero = Facts(1)
        hero.commander = records["Officer"](path=23, hero=hero.hero, master=master)
        e.sides[1].present, e.sides[1].officer = 1, hero.commander
        stacks = {21: dict(I=1, P=97), 22: dict(T=182, N=1, H=20, L=1)}
        world = erm.world = Blow([None, hero], e, stacks, 0, 21, 21, [22])
        erm.write("i", "battle_isVisible", 1, None)
        erm.write("i", "Avenger_Com_Mastery_Flag", int(available), None)
        erm.at(36975)
        r = records["HitResult"](damage=damage, transfer=-1)
        vm.send("Hit", e, r)
        about = "Avenger", kind, damage, world.log
        assert (r.damage, r.transfer, r.saved) == (world.damage, transfer, saved), about
        assert world.absorption(erm, 22) == saved, about
        world.check_hits(r, 22, about)


def blows(vm, ref, rng, cases):
    """What the class mod does with the damage of a blow or shot, before and after the rules of the Master spells."""
    erm = original(ref, "Check_Com_Masteries", "Intelligence_Set_Spell_Points", "ACM_GetActualStackSide", "acm_GetStacksInRadius",
                   "ACM_DrawActionPlay", "ACM_ExecutePhoenixResurrection", "ACM_PlayCustomAnimation", "ACM_Calc_neighbouring_hex_2",
                   "ACM_GetStackHeadPosition")
    lines = [int(one[2].rsplit(":", 1)[1]) for key in (("MF", 1), ("FU", "OnMonsterPhysicalDamage")) for one in erm.triggers[key]]
    first, last = sorted(n for n in lines if n < 20000), sorted(n for n in lines if n > 35000)
    before = next(int(one[2].rsplit(":", 1)[1]) for one in erm.triggers["FU", "ACM_OnBeforeMelee"]
                  if any("drainPercent" in text for text, _ in one[1]))
    memories = sorted(set(re.findall(r"\^(\w+_Attacking_Stack)\^", erm.source)))
    assert len(first) > 20 and len(last) > 5 and len(memories) > 10, (first, last, memories)
    avenger(vm, erm)
    pieces = [7, 8, 9, 16, 25, 31, 38, 46, 48, 54, 55, 56, 69, 81, 97, 99, 102, 105, 163]
    sets = [(41, 42, 43, 44, 39, 40), (11, 17, 23, 29, 35), (31, 32, 33, 34, 35, 36), (8, 14, 20, 26, 38), (45, 46, 47, 48), (69, 97, 99),
            (54, 55, 56)]
    kinds, actions = schema.hitKind.names.split(), schema.records["Hit"]["action"].names.split()
    met = {}
    for case in range(cases):
        erm.reset()
        shooting = rng.random() < 0.3
        kind = rng.choice(("shot", "shot", "shot", "fireball", "cloud") if shooting else ("melee",)*6 + ("around",)*3 + ("behind",))
        e = records["Hit"](kind=kinds.index(kind), action=actions.index("shoot" if shooting else "attack"), visible=rng.random() < 0.9,
                           shooting=shooting, acting=rng.randrange(2), damage=rng.choice((1, 40, 60, rng.randint(1, 900), rng.randint(1, 60000))),
                           shield=rng.random() < 0.2, bloodlust=rng.random() < 0.2)
        if rng.random() < 0.08:
            # The opening shot of a Ballista belongs to no order.
            e.action, e.kind, e.shooting, kind, shooting = 0, kinds.index("shot"), 1, "shot", True
        e.quick = rng.random() < 0.15
        if e.quick:
            e.visible = 0
        e.constant = e.damage
        sides = []
        for side in range(2):
            s = e.sides[side]
            if side and rng.random() < 0.15:
                sides.append(None)
                continue
            s.present, facts = 1, Facts(0)
            worn = {*rng.sample(pieces, 7), *rng.choice(sets), *(rng.choice(sets) if rng.random() < 0.5 else ())}
            adventurer(rng, erm, facts, s.leader, worn, [n for n in (105, 36, *range(156)) if n % 2 == side])
            h, id, word = s.leader, s.leader.hero, lambda name, value: erm.write("i", name, value, None)
            facts.name, s.name, s.human = "Solmyr", b"Solmyr", h.human
            h.victories[0], h.discoveries[4], h.discoveries[5] = rng.choice((0, 5, 60)), rng.choice((0, 0, 20)), rng.choice((0, 0, 30))
            word(f"Warrior_Set_Count_Hero{id}", h.victories[0])
            word(f"ACM_Reward_Physical_Crit_Chance_{id}", h.discoveries[4])
            word(f"ACM_Reward_Physical_Crit_Damage_{id}", h.discoveries[5])
            s.maximum = facts.maximum = rng.choice((10, 100, 300))
            s.mana = facts.mana = rng.choice((0, s.maximum-6, s.maximum-3, s.maximum-1, s.maximum, 500))
            o = facts.commander = records["Officer"](
                level=rng.choice((1, 19, 20, 34, 35, 49, 50, 75)), magic=rng.randrange(6), master=rng.random() < 0.6,
                path=rng.choice((0, 3, 7, 11, 12, 13, 17, 18, 19, 23, 29, 29)), kills=rng.choice((0, 7, 40, 200, 900)), hero=id)
            o.traits[:] = [rng.choice((100, 100, 130, 250)) for _ in range(8)]
            o.inherited = rng.choice((0, 3))*(o.path == 29)
            if o.path == 29:
                # The abilities of an Arcanist: a Paladin, a Temple Guardian or a Brute of its own.
                o.second = sum(1 << n for n in (0, 2, 5) if rng.random() < 0.4)
            for n in range(9):
                word(f"ACM_Com_{id}_Passive_{n+1}", o.second >> n & 1)
            s.officer = o
            word(f"Commander_{id}_Ancient_Defender", int(o.inherited == 3))
            s.gold, s.experience = rng.choice((0, 0, 999990, 1000000)), rng.choice((0, 0, 9999990, 10000000))
            s.chance = rng.choice((20, 25, 60, 100))
            for name, value in (("Brute_Gold", s.gold), ("Paladin_Experience", s.experience)):
                word(f"{name}_{'Def' if side else 'Att'}", value)
            word(f"{'Def' if side else 'Att'}_Prospector_Res_Chance", s.chance)
            sides.append(facts)
        word = lambda name, value: erm.write("i", name, value, None)
        read = lambda name: erm.read("i", name, None)

        # The stacks: the one whose turn it is, the one it has been sent against, one next to each and an Avenger.
        stacks, commanders = {}, (174, 176, 179, 182, 183, 185, 188, 190)
        tiers = {}

        def stack(side, units, slot):
            number, unit = 21*side+slot, rng.choice(units)
            count = 1 if unit >= 174 else rng.choice((1, 7, 300))
            health, tier = tiers.setdefault(unit, (rng.choice((1, 20, 300)), rng.randrange(8)))
            flags = {name: rng.random() < share for name, share in
                     dict(living=0.7, steadfast=0.2, fireproof=0.2, undead=0.2, summoned=0.15).items()}
            stacks[number] = dict(T=unit, I=side, N=count, H=health, L=rng.randrange(health), S=rng.choice((1, 3, 4, 5, 9, 51, 70, 90, 120)),
                                  A=rng.choice((1, 2, 3, 40)), P=number, tier=tier, control=side if rng.random() < 0.9 else 1-side,
                                  F=sum(Blow.FLAGS[name] for name in flags if flags[name]), flags=flags,
                                  turns={n: rng.choice((0, 0, 1, 5)) for n in (27, 31, 42, 43)}, ranks={31: rng.choice((1, 3))})
            return number
        units = (0, 33, 63, 146, 147, 150, 154, 164)
        actor = stack(e.acting, units + commanders*2, 2)
        aim = stack(1-e.acting, units + commanders*2, 2)
        beside, foe = stack(e.acting, units, 5), stack(1-e.acting, units, 5)
        answer = not shooting and e.action and rng.random() < 0.4
        near = kind in ("fireball", "cloud", "behind") or kind == "around" and rng.random() < 0.5
        striker, victim = (aim, beside if near else actor) if answer else (actor, foe if near else aim)
        guard = stack(stacks[victim]["I"], (182,), 7)
        y = e.sides[stacks[victim]["I"]]
        near = y.present and y.officer.path == 23 and rng.random() < 0.7
        if near:
            e.guard = stacks[guard]["H"]-stacks[guard]["L"]
        # Pass the physical roles through the original callbacks. A response
        # can hit someone beside the original attacker as well.
        aimed = actor if answer else aim
        e.aimed, e.answer, e.first, e.saver = victim == aimed, bool(answer), victim == 0, rng.random() < 0.7
        e.block = rng.random() < 0.4
        if rng.random() < 0.5:
            stack(stacks[striker]["I"], (148,), 8)

        def describe(record, number):
            s = stacks[number]
            record.unit, record.side, record.count, record.health, record.hex, record.tier = s["T"], s["I"], s["N"], s["H"], number, s["tier"]
            record.life, record.speed, record.attack, record.control = s["N"]*s["H"]-s["L"], s["S"], s["A"], s["control"]
            for name in s["flags"]:
                setattr(record, name, s["flags"][name])
            for spell, turns in s["turns"].items():
                record.turns[spell] = turns
            record.rank[31] = s["ranks"][31]
        describe(e.attacker, striker)
        describe(e.target, victim)
        for name in memories:
            word(name, striker)
        e.luck = rng.choice((0, 0, 0, -1, 140))
        for name, value in dict(battle_acting_side=e.acting, battle_isVisible=e.visible, battle_acting_stack=striker, Magog_Fireball_Enable=1,
                                ATT_LUCK_BONUS_FACTOR=e.luck, RET_LUCK_BONUS_FACTOR=e.luck, Avenger_Com_Mastery_Flag=e.saver,
                                ACM_Now_Retail=0).items():
            word(name, value)
        for name in ("Att_Luck_Type", "Ret_Luck_Type"):
            word(name, (e.luck > 0)*3 - (e.luck < 0)*3)
        for name in ("Att", "Def"):
            word(f"{name}_Com_Block_ability", e.block)
        for number in range(42):
            word(f"Hierophantr_Shield_Cast{number}", number if e.shield and number == victim else -1)
            word(f"Oger_Leader_Cast{number}", number if e.bloodlust and number == striker else -1)
        for side in range(2):
            word(f"battle_hero_{side}", sides[side].hero if sides[side] else -1)
        if e.shield and not y.present or e.acting and not sides[1] and stacks[striker]["T"] in (176, 185):
            # Nobody casts the shield for a side without a hero, and hero -1 has no spell points.
            continue
        world = erm.world = Blow(sides, e, stacks, striker, victim, aimed, [foe, guard] if near else [foe])
        world.first, world.shots, world.beside = None, 1, beside if stacks[victim]["I"] == e.acting else foe
        if not e.shooting:
            erm.at(before, [striker, victim])
        own, old = sides[stacks[striker]["I"]], dict(stacks[victim])
        about = case, kind, actions[e.action], striker, victim, e.damage, stacks[striker], old, [f and f.hero for f in sides], e.acting
        for part, some in ("strike", first), ("finish", last):
            e.part = schema.records["Hit"]["part"].names.split().index(part)
            world.log.clear()
            values, ranges = feed(erm, rng, (0, 1, 2, 5, 6, 7, 19, 20, 99))
            for line in some:
                # The two original checks infer a response from BG:N == MF:N.
                # Other handlers need the real striker even on a secondary hit.
                world.actor = victim if e.answer and line in (7906, 36906) else striker
                before_hit = world.damage
                erm.at(line)
                if line == 10732 and own and sides[e.acting] and e.action and kind in ("melee", "shot", "around"):
                    # 10763 writes the old mana when the award fills the pool.
                    side = sides[e.acting]
                    o = side.commander
                    bonus = (6 if o.level >= 50 else 4 if o.level >= 35 else 3 if o.level >= 20 else 2)*o.traits[6]//100
                    room = side.maximum - e.sides[e.acting].mana
                    qualifies = e.attacker.unit in (176, 185) or o.second & 4
                    if 174 <= e.attacker.unit <= 191 and qualifies and 0 < room <= bonus:
                        assert side.mana == e.sides[e.acting].mana
                        side.mana = side.maximum
                        if e.visible:
                            text = ref.say("AC_Misc.Temple Guardian", points=room, hero=side.name)
                            world.log.append(("note", text.decode("cp1252")))
                if line == 10778 and own and kind == "around":
                    # Apply the omitted second 80 percent step before the passive.
                    source = e.sides[e.attacker.side]
                    key = "Brute_Gold_Def" if e.attacker.side else "Brute_Gold_Att"
                    if read(key) > source.gold:
                        base = min(before_hit, e.target.life)*4//5
                        award = (base*4//5)*source.officer.traits[6]//100
                        total = min(1000000, source.gold + award)
                        word(key, total)
                        if e.visible:
                            assert world.log.pop()[0] == "note"
                            if total > source.gold:
                                text = ref.say("AC_Misc.Brute", gold=total)
                                world.log.append(("note", text.decode("cp1252")))
                if line == 17168 and world.damage > before_hit:
                    # Preserve the proc and base roll. X14 in the original counts Angels.
                    def bonus(first):
                        pieces = sum(i in own.worn for i in range(first, first+6))
                        return 150 if pieces >= 5 else 50 if pieces == 4 else 0
                    world.damage += (bonus(39)-bonus(31))*(2 if own.worn.get(81) == 1 else 1)
                    if e.visible:
                        text = ref.say("AC_Misc.Red Dragon Flame", damage3=world.damage-before_hit)
                        assert world.log[-1][0] == "note"
                        world.log[-1] = ("note", text.decode("cp1252"))
                if line == 19160 and kind == "around" and not e.aimed:
                    # No inference from the two armies when Hypnotize switches sides.
                    source = e.sides[e.attacker.control]
                    share = 73 + 2*source.leader.level if source.present and source.leader.hero == 105 else 50
                    reduced = before_hit*share//100 if 174 <= e.attacker.unit <= 191 else 0
                    world.damage = reduced or before_hit
            r = records["HitResult"](damage=e.damage, transfer=-1)
            with vm.draws(*values, above=True) as drawings:
                vm.send("Hit", e, r)
                assert [(0, high-low) for low, high in drawings] == ranges, (about, part, drawings, ranges)
            assert (r.damage, bool(r.blocked)) == (world.damage, world.stopped), (about, part, r.damage, r.blocked, world.damage, world.stopped)
            expected_save = world.absorption(erm, guard)
            world.check_hits(r, guard, (about, part))
            if e.visible:
                heard = [one[1].upper().removesuffix(".WAV").encode() for one in world.log if one[0] == "sound"]
                assert [n.value.upper().removesuffix(b".WAV") for n in r.sounds if n.value] == heard, (about, part, heard)
                assert [n for n in r.shown if n] == [one[2] for one in world.log if one[0] == "V"], (about, part)
            if part == "strike":
                t = stacks[victim]
                # Defender cannot raise an already weak target to its floors.
                assert (r.speed, r.attack) == (min(0, t["S"]-old["S"]), min(0, t["A"]-old["A"])), (about, r.speed, r.attack, t)
                casts = {one[2]: list(one[2:]) for one in world.log if one[0] == "M"}
                assert {c.spell: [c.spell, c.turns, c.rank] for c in r.casts if c.turns} == casts, (about, casts)
                assert r.burn == read(f"Burned_Stack_{victim}"), about
                assert r.drain == read("acm_drainHp"), (about, r.drain, read("acm_drainHp"))
                assert not r.shield or e.shield and read(f"Hierophantr_Shield_Cast{victim}") == -1, about
                assert e.bloodlust-r.bloodlust == (read(f"Oger_Leader_Cast{striker}") >= 0), about
                actor_side = sides[e.acting]
                if actor_side:
                    assert e.sides[e.acting].mana+r.mana == actor_side.mana, (about, r.mana, actor_side.mana, e.sides[e.acting].mana)
                    assert r.dealt == read(f"Damage_Counter_Hero_{actor_side.hero}"), about
                if own:
                    s, name = e.sides[stacks[striker]["I"]], "Def" if stacks[striker]["I"] else "Att"
                    assert s.gold+r.gold == read(f"Brute_Gold_{name}"), (about, r.gold)
                    assert s.experience+r.experience == read(f"Paladin_Experience_{name}"), (about, r.experience)
                    assert (r.chance or s.chance) == read(f"{name}_Prospector_Res_Chance"), about
                    assert list(r.goods) == own.funds[:7], (about, list(r.goods), own.funds)
            else:
                assert r.saved == expected_save, about
                assert r.spent == (kind == "shot" and e.action == actions.index("shoot") and
                                   174 <= e.attacker.unit <= 191 and own is not None and own.commander.path == 12), about
            for name in ("blocked", "mana", "gold", "experience", "chance", "burn", "drain", "speed", "attack", "transfer", "saved", "splash",
                         "shield", "bloodlust", "dealt"):
                happened = r.transfer >= 0 if name == "transfer" else bool(getattr(r, name))
                met[part, name] = met.get((part, name), 0) + happened
            e.damage, e.blocked = r.damage, r.blocked
    never = {name for _, name in met} - {name for (_, name), count in met.items() if count}
    assert cases < 500 or not never, never


class Order(Blow):
    """The rules around an order of a stack. "ghosts" are living stacks of which only the number counts."""
    codes = Struck.codes

    def __init__(self, sides, e, stacks, actor, aim, acting, action):
        Duel.__init__(self, sides, getattr(e, "quick", False))
        self.stacks, self.actor, self.aim, self.acting = stacks, actor, aim, acting
        self.action, self.ghosts, self.first = self.codes[action], set(), None

    def BG(self, erm, params, op, args):
        args[0].set({"A": self.action, "S": -1, "Q": self.acting, "H": self.number(self.acting), "N": self.actor, "E": self.aim,
                     "D": self.stacks[self.aim]["P"] if self.aim >= 0 else -1}[op])

    def BM(self, erm, params, op, args):
        if params[0] not in self.stacks:
            if isinstance(args[0], Ref):
                args[0].set({"N": int(params[0] in self.ghosts), "I": params[0]//21}.get(op, -1))
        elif op == "C":
            self.log.append(("fire", args[0]))
        elif op == "S" and not isinstance(args[0], (Ref, Delta)) or op == "R" and args[0] == 0:
            self.stacks[params[0]][op] = args[0]
        else:
            super().BM(erm, params, op, args)

    def BU(self, erm, params, op, args):
        if op == "T":
            args[0].set(0)
        else:
            super().BU(erm, params, op, args)

    def BA(self, erm, params, op, args):
        if op == "Q":
            args[0].set(int(self.quick))
        else:
            super().BA(erm, params, op, args)

    def CO(self, erm, params, op, args):
        if op in "DT":
            # Alive, and of any kind: it only chooses the first spell in the book of the commander.
            args[0].set(0)
        else:
            super().CO(erm, params, op, args)

    def HE(self, erm, params, op, args):
        if op == "F":
            for target in args:
                target.set(self.side(params[0]).power)
        else:
            super().HE(erm, params, op, args)

    def SS(self, erm, params, op, args):
        assert op == "E" and args[0] == 3
        if isinstance(args[1], Ref):
            args[1].set(0)
        elif args[1]:
            self.log.append(("extra", args[1]))

    @staticmethod
    def called(unit, plural):
        return f"M{unit}"+"s"*bool(plural)

    def SN(self, erm, params, op, args):
        if op == "H" and args[0] == "monname":
            args[3].set(self.called(erm.value(args[1]), erm.value(args[2])))
        elif op == "H" and args[0] == "spell":
            args[-1].set("Hypnotize")
        elif op == "X":
            args[0].set(self.actor)
        elif op == "T" and args[0] == "AC_Misc.Com_Battle_Text_0":
            # A commander without a class has no such text, and only its numbers are asked for here.
            args[1].set("")
        elif op == "M" and len(args) == 1:
            self.arrays.pop(args[0], None)
        else:
            super().SN(erm, params, op, args)

    def function(self, erm, name, params):
        if name == "Check_Com_Masteries":
            o = self.side(params[0]).commander
            given = {2: o.master, 3: o.kills, 4: o.maximum, 5: o.path, **{6+i: value for i, value in enumerate(o.traits)}}
            for i, target in enumerate(params, 1):
                if isinstance(target, Ref):
                    target.set(given[i])
        elif name in ("ACM_Com_Kill_Counter_Fkt", "BattleStack_Shoot", "ACM_BattleStack_MeleeAttack", "ACM_Com_Summon_Undead",
                      "ACM_Com_Summon_Warmachine", "Commander_Spells_Scaling"):
            self.log.append((name, *params))
        elif name == "ACM_GetRandomLivingStackFromSide":
            params[1].set(self.actor)
        elif name == "acm_GetStacksInRadius":
            self.log.append(("fear",))
            params[3].set(1)
            self.arrays[1] = []
        elif name == "H3_Calc_Normal_Spell_Damage":
            # The Fire Mage's two area spells can see the Devil set in fighters().
            gear = self.side(params[0]).worn
            pieces = sum(bool(gear.get(item)) for item in (11, 17, 23, 29, 101))
            params[1].set(120 if pieces >= 4 else 100)
        elif name in ("Array_SortedUnique", "NewIntArray", "Array_Push"):
            if name == "NewIntArray":
                Facts.function(self, erm, name, params)
        else:
            super().function(erm, name, params)


def fighters(rng, erm, acting, share=1):
    """Two sides with their commanders: the records of the sides and the heroes of the scripts."""
    records_of, heroes = [], []
    pieces = (10, 11, 17, 23, 29, 101, 15, 19, 27, 81, 146, 152)
    for side in range(2):
        s = records["HitSide"]()
        records_of.append(s)
        if rng.random() < 0.1:
            heroes.append(None)
            continue
        s.present, facts = 1, Facts(0)
        worn = {*rng.sample(pieces, 5), *rng.choice(((11, 17, 23, 29, 101), (10, 15, 19, 27), ()))}
        adventurer(rng, erm, facts, s.leader, worn, [n for n in (36, 105, 128, 4, *range(1, 156)) if n % 2 == side and n not in (6, 54, 81, 97)])
        id, word = s.leader.hero, lambda name, value: erm.write("i", name, value, None)
        s.human, facts.power = s.leader.human, rng.choice((0, 3, 30))
        facts.special = 0, 0, 0, 0, 0, 0, 0
        o = facts.commander = records["Officer"](
            level=rng.choice((1, 9, 20, 24, 25, 29, 30, 44, 45, 54, 55, 75)), magic=rng.randrange(6), master=rng.random() < 0.6,
            path=rng.choice((0, *CLASSES)), kills=rng.choice((0, 7, 20, 21, 31, 41, 51, 200, 900)), maximum=rng.choice((51, 900, 9999)), hero=id)
        o.traits[:] = [rng.choice((100, 100, 130, 250)) for _ in range(8)]
        if o.path:
            word(f"Commander_{CLASSES[o.path]}_{id}", 1)
        if o.path == 29:
            o.inherited = rng.choice((0, 1, 2, 7, 9))
            o.second = 1 << rng.randrange(9) if rng.random() < 0.7 else 0
            if o.inherited:
                word({9: f"Commander_{id}_Ancient_FireMage"}.get(o.inherited, f"Commander_{id}_Ancient_{CLASSES[o.inherited]}"), 1)
        for n in range(9):
            word(f"ACM_Com_{id}_Passive_{n+1}", o.second >> n & 1)
        word(f"Commander_Kill_Counter_{id}", o.kills)
        s.officer = o
        name = ("Att", "Def")[side]
        facts.shots, facts.summons, facts.machines = (rng.choice((0, 1, 5)) for _ in range(3))
        facts.called, facts.regenerated = rng.random() < 0.3, rng.random() < 0.3
        word(f"ACM_Marksmen_Shots_{name}", facts.shots)
        word(f"{name}_Commander_Summon_Undead", facts.summons)
        word(f"{name}_Commander_Summon_WM", facts.machines)
        word(f"{name}_Commander_Summon_WM_Round", facts.called)
        word(f"{name}_Com_Regeneration_flag", facts.regenerated)
        heroes.append(facts)
    for side, facts in enumerate(heroes):
        erm.write("i", f"battle_hero_{side}", facts.hero if facts else -1, None)
    return records_of, heroes


def soldier(rng, record, stacks, side, units, number):
    """A stack for the script, and the same one in the record of an event."""
    unit = rng.choice([one for one in units if one not in [s["T"] for s in stacks.values()]])
    count = 1 if unit >= 174 else rng.choice((1, 2, 7, 300))
    health = rng.choice((1, 20, 300))
    s = stacks[21*side+number] = dict(
        T=unit, I=side, N=count, B=count+rng.choice((0, 0, 1, 3, 50))*(unit < 174), H=health, L=rng.randrange(health), P=rng.randrange(187),
        A=rng.choice((1, 2, 3, 40)), D=rng.choice((1, 2, 3, 40)), S=rng.choice((2, 3, 4, 5, 9)), R=1, tier=rng.randrange(8), control=side,
        F=sum(bit for bit in (16, 1024, 1 << 26) if rng.random() < {16: 0.8, 1024: 0.2, 1 << 26: 0.3}[bit]),
        turns={34: rng.choice((0, 0, 0, 2))}, ranks={34: rng.choice((0, 0, 0, 1))})
    show(record, s)
    return 21*side+number


def show(record, s):
    """The state of a stack after a step."""
    record.unit, record.side, record.control, record.count, record.initial, record.health = s["T"], s["I"], s["control"], s["N"], s["B"], s["H"]
    record.life, record.tier, record.attack, record.defense, record.speed = max(0, s["N"]*s["H"]-s["L"]), s["tier"], s["A"], s["D"], s["S"]
    record.living, record.steadfast, record.done = bool(s["F"] & 16), bool(s["F"] & 1024), bool(s["F"] & 1 << 26)
    record.turns[34], record.rank[34] = s["turns"][34], s["ranks"][34]


def orders(vm, ref, rng, cases):
    """The rules at the start of an order, after a blow and at the end of an order, with their draws in the order of the script."""
    erm = original(ref, "Check_Com_Masteries", "ACM_Com_Kill_Counter_Fkt", "ACM_BattleStack_MeleeAttack", "ACM_Com_Summon_Undead",
                   "ACM_Com_Summon_Warmachine", "Commander_Spells_Scaling", "ACM_GetRandomLivingStackFromSide", "acm_GetStacksInRadius",
                   "H3_Calc_Normal_Spell_Damage", "ACM_GetActualStackSide")
    commanders, others = (*range(174, 192), ), (0, 33, 63, 116, 146, 150)
    drawings_of = lambda drawings: [(0, high-low) for low, high in drawings]
    texts_of = lambda world, kind: [one for one in world.log if one[0] == kind]
    met = {}
    parts = {"stun": 0, "fire": 1, "learn": 2, "answer": 3, "weaken": 4, "raise": 7}
    actions = schema.hitOrder.names.split()

    def current(actor, s):
        """Refresh the actor after a trigger, including control and any wound."""
        stack = actor.stack
        stack.unit, stack.side, stack.controller = s["T"], s["I"], s["control"]
        stack.count, stack.initial, stack.health, stack.wound = s["N"], s["B"], s["H"], s["L"]
        stack.attack, stack.defense, stack.speed = s["A"], s["D"], s["S"]
        actor.tier, actor.living, actor.acted = s["tier"], bool(s["F"] & 16), bool(s["F"] & 1 << 26)
        actor.name = Order.called(s["T"], s["N"] != 1).encode()

    def space(formation):
        formation.room = True
        for direction, spot in enumerate(formation.spaces):
            spot.hex, spot.open, spot.wide = 80 + direction, True, True

    def heard(world, reactions, about):
        expected, actual = [], []
        for one in world.log:
            if one[0] == "note":
                expected.append(("note", seen(drawn(one[1]))))
            elif one[0] == "sound":
                expected.append(("sound", one[1].upper().removesuffix(".WAV").encode()))
            elif one[0] == "V":
                expected.append(one)
        for number, reaction in reactions:
            cue = reaction.cue
            if cue.message:
                actual.append(("note", seen(cue.message)))
            if cue.sound:
                actual.append(("sound", cue.sound.upper().removesuffix(b".WAV")))
            if cue.effect:
                actual.append(("V", number, cue.effect))
        assert actual == expected, (about, actual, expected)

    for case in range(cases*2):
        # The start of an order, lines 6064, 10684, 10907, 11791 and 38029.
        erm.reset()
        acting = rng.randrange(2)
        sides, heroes = fighters(rng, erm, acting)
        action = rng.choice(("move", "defend", "attack", "attack", "attack", "shoot", "cast", "cast"))
        e = records["HitStart"](action=actions.index(action), quick=rng.random() < 0.1, aimed=action in ("attack", "shoot") or rng.random() < 0.7,
                                spell=b"Hypnotize", side=sides[acting])
        e.visible = not e.quick and rng.random() < 0.8
        stacks = {}
        actor = soldier(rng, e.actor, stacks, acting, rng.choice((commanders, commanders, commanders, others)), 2)
        aim = soldier(rng, e.target, stacks, 1-acting if action != "cast" else acting, others+commanders[:3], 5)
        e.name, e.foe = (Order.called(stacks[n]["T"], many).encode() for n, many in ((actor, 0), (aim, stacks[aim]["N"] != 1)))
        world = erm.world = Order(heroes, e, stacks, actor, aim if e.aimed else -1, acting, action)
        way = [Ref(erm, "v", 900)]
        erm.call("ACM_CalcDistanceBetweenHexes", [stacks[actor]["P"], stacks[aim]["P"] if e.aimed else -1, *way])
        e.distance = way[0].of
        erm.write("i", "battle_isVisible", e.visible, None)
        values, ranges = feed(erm, rng, (0, 1, 2, 3, 50, 51, 99))
        before, number = dict(stacks[aim]), stacks[actor]["T"]
        for line in (6064, 10684, 10907, 11791, 38029):
            erm.at(line)
        if (not e.quick and action in ("attack", "shoot") and 174 <= number <= 191
                and heroes[acting] and heroes[acting].hero in (36, 105, 128)):
            # Discard only the unused roll at 6129, preserving every subsequent input.
            assert ranges.pop(0) == (0, 3)
            values.pop(0)
        with vm.draws(*values, above=True) as drawings:
            r = vm.send("HitStart", e)
        about = case, action, number, before, acting, [f and f.hero for f in heroes], sides[acting].officer.path, values, world.log
        assert drawings_of(drawings) == ranges, (about, drawings, ranges)
        read = lambda name: erm.read("i", name, None)
        strikes = read("007.AttackA.Times") if action == "attack" else read("007.ShootA.Times")
        if number == 146 and action == "shoot" and not e.quick and sides[acting].present:
            # The shots of the Ballista itself belong to another rule. They were counted before the set.
            strikes -= read("Total_Ballista_Shots")-1
        assert r.strikes == strikes, (about, r.strikes, strikes)
        casts = [one for one in world.log if one[0] == "M"]
        assert casts == ([("M", aim, 60, 2, 3)] if r.charm else []), (about, r.charm)
        hero = heroes[acting].hero if heroes[acting] else -1
        assert r.charmLimit == max(0, read(f"Succubus_Charm_Value_{hero}")), (about, r.charmLimit)
        if e.visible:
            assert [r.note][:bool(r.note)] == [drawn(one[1]) for one in texts_of(world, "note")], (about, r.note)
        assert min(before["B"], before["N"]+r.resurrect) == stacks[aim]["N"] or not r.resurrect and before["N"] == stacks[aim]["N"], (about, r.resurrect)
        assert r.teach == (read("ACM_BG_Commander_Cast") >= 0), (about, r.teach)
        assert r.distance == read(f"Lancer_Commander_Distance_{('Att', 'Def')[acting]}"), (about, r.distance)
        for name in ("strikes", "charm", "charmLimit", "resurrect", "teach", "distance"):
            met["start", name] = met.get(("start", name), 0)+bool(getattr(r, name))

        # After a blow or a shot.
        erm.reset()
        sides, heroes = fighters(rng, erm, acting)
        shooting = rng.random() < 0.3
        e = records["BattleStrike"](stage=1)
        e.battle.quick = rng.random() < 0.1
        e.impact.ranged = shooting
        e.impact.role = 2 if not shooting and rng.random() < 0.4 else 0
        e.fresh = rng.random() < 0.7
        e.visible = not e.battle.quick and rng.random() < 0.8
        for side, hero in enumerate(heroes):
            team, h = e.teams[side], e.teams[side].leader
            h.hero = -1
            if hero:
                reserve = (e.left, e.right)[side]
                reserve[4:7] = hero.shots, hero.summons, hero.machines
                h.hero, h.level, team.power = hero.hero, sides[side].leader.level, hero.power
                team.officer = sides[side].officer
                pieces = [i for i, count in hero.worn.items() for _ in range(count)]
                h.worn[:] = pieces + [-1]*(19-len(pieces))
        stacks, side = {}, rng.randrange(2)
        striker = soldier(rng, records["HitStack"](), stacks, side, rng.choice((commanders, commanders, others)), 2)
        victim = soldier(rng, records["HitStack"](), stacks, 1-side, others+commanders[:3], 5)
        if rng.random() < 0.2:
            stacks[rng.choice((striker, victim, victim))]["N"] = 0
        for number in striker, victim:
            if rng.random() < 0.1:
                stacks[number]["control"] = 1-stacks[number]["I"]
        e.impact.source.active = own = rng.random() < 0.6
        world = erm.world = Order(heroes, e.battle, stacks, striker if own else victim, victim if own else striker, side if own else 1-side,
                                  "shoot" if shooting else "attack")
        space(e.formation)
        e.formation.standing = standing = rng.choice((2, 18, 19, 20))
        slots = [n for n in range(21*side, 21*side+21) if n != striker]
        world.ghosts = {*slots[:standing-(stacks[striker]["N"] > 0)]}
        for name, value in dict(battle_isVisible=e.visible, acm_attackStack=striker, acm_defendStack=victim, ACM_Now_Retail=int(e.impact.role == 2),
                                ACM_Com_Retail_Counter=e.fresh, ACM_Com_0_Passive_8=(sides[side].officer.second >> 7) & 1).items():
            erm.write("i", name, value, None)
        given = [striker, victim, int(shooting)]
        chief = heroes[side]

        def step(part, lines, **known):
            """Run these triggers and then the step of the port, with the same numbers. Returns the result."""
            world.log.clear()
            old = {number: dict(s) for number, s in stacks.items()}
            values, ranges = feed(erm, rng, (0, 1, 2, 5, 6, 7, 9, 10, 12, 19, 40))
            for line in lines:
                erm.at(line, given[:2] if line in (11218, 11398, 11424, 17807, 36807, 11458, 36939) else given)
            e.step = parts[part]
            current(e.impact.source, old[striker])
            current(e.impact.target, old[victim])
            e.kills = int(not old[victim]["N"])
            e.fired = False
            e.drain = known.get("drain", 0)
            about = case, part, shooting, old, striker, victim, chief and (chief.hero, chief.commander.path), values, list(world.log)
            # The ERM stub records the call. The actual placement now draws
            # one of the six guaranteed free spaces in the same listener.
            if texts_of(world, "ACM_Com_Summon_Undead"):
                values.append(0)
                ranges.append((0, 5))
            with vm.draws(*values, above=True, about=about) as drawings:
                r = vm.send_one("advanced_classes", "BattleStrike", e)
                reactions = [(striker, r.source), (victim, r.target)]
                if part == "weaken":
                    for field in ("attack", "defense", "speed"):
                        d = e.impact.target.stack
                        setattr(d, field, getattr(d, field) + getattr(r.target, field))
                    assert r.resume == 5
                    e.step = r.resume
                    weapon = vm.send_one("advanced_classes", "BattleStrike", e)
                    reactions.append((victim, weapon.target))
            assert drawings_of(drawings) == ranges, (about, drawings, ranges)
            for name, value in (("stun", r.target.endTurn), ("study", r.study), ("credit", r.credit),
                                ("again", r.follow == 1), ("shoot", r.follow == 2)):
                met[part, name] = met.get((part, name), 0)+bool(value)
            for name in ("attack", "defense", "speed"):
                met[part, name] = met.get((part, name), 0)+any(getattr(one, name) for _, one in reactions)
            if e.visible and part in ("stun", "answer", "weaken"):
                heard(world, reactions, about)
            return r, old, about, reactions

        if not shooting:
            stun, old, about, _ = step("stun", [17125])
            now = stacks[victim]
            assert stun.target.endTurn == stun.target.clearAnswers == (now["R"] == 0), about
            assert not stun.target.endTurn or now["F"] == old[victim]["F"] | 1 << 26
            # 11218 burns and learns in one trigger. The fire itself draws nothing.
            kills = lambda: erm.read("i", f"Commander_Kill_Counter_{chief.hero}", None) if chief else 0
            had = kills()
            world.log.clear()
            values, ranges = feed(erm, rng)
            state = {number: dict(s) for number, s in stacks.items()}
            erm.at(11218, given[:2])
            fire, extra = texts_of(world, "fire"), texts_of(world, "extra")
            learned = kills()-had
            # 11398 begins the list of the dead, 11424 counts them.
            stacks[victim]["N"] = 0
            erm.at(11398, given[:2])
            for list_ in world.arrays.values():
                list_[:] = [victim]
            erm.at(11424, given[:2])
            credits = len(texts_of(world, "ACM_Com_Kill_Counter_Fkt"))
            stacks.update(state)
            current(e.impact.source, stacks[striker])
            current(e.impact.target, stacks[victim])
            assert [("fire", stun.quote)][:bool(stun.quote)] == fire, (about, fire, stun.quote)
            if fire:
                assert stun.resume == 1
                e.step, e.quote.spell = stun.resume, stun.quote
                with vm.draws():
                    r = vm.send_one("advanced_classes", "BattleStrike", e)
                assert r.area.spell == stun.quote and r.area.rank == 3 and r.area.hostile and r.resume == 2
                assert [("extra", r.area.quantity)][:r.area.quantity > 0] == extra, (about, extra, r.area.quantity)
            e.step, e.fired, e.kills = parts["learn"], bool(fire), 1
            with vm.draws(*values, above=True) as drawings:
                r = vm.send_one("advanced_classes", "BattleStrike", e)
            assert drawings_of(drawings) == ranges and (r.study, r.credit) == (learned, credits), (about, ranges, r.study, learned, r.credit, credits)
            met["learn", "study"] = met.get(("learn", "study"), 0)+bool(r.study)
            # 17807 the life that the blow has stolen, 36939 one more answer.
            stolen = rng.choice((0, 0, 1, 25, 5000))
            erm.write("i", "acm_drainHp", stolen, None)
            state = dict(stacks[striker])
            out = [Ref(erm, "v", 901), Ref(erm, "v", 902)]
            if stolen and state["N"] > 0:
                erm.call("ACM_HealAndReviveStack", [striker, stolen, *out])
            else:
                for one in out:
                    one.set(0)
            stacks[striker] = state
            r, old, about, _ = step("answer", [17807, 36939], drain=stolen)
            assert r.source.restore == out[1].of, (about, r.source.restore, out[1].of)
            assert (r.follow == 1) == bool(texts_of(world, "ACM_BattleStack_MeleeAttack")), about
            stacks[striker] = old[striker]
        else:
            if stacks[victim]["N"] == 0:
                r, old, about, _ = step("learn", [11458])
                original_credit = len(texts_of(world, "ACM_Com_Kill_Counter_Fkt"))
                assert r.credit == (original_credit and chief.commander.path != 9) and not r.study, about
            r, old, about, _ = step("answer", [36807])
            assert (r.follow == 2) == bool(texts_of(world, "BattleStack_Shoot")), about
        r, old, about, reactions = step("weaken", [11035, 17306])
        change = tuple(sum(getattr(one, name) for _, one in reactions) for name in ("attack", "defense", "speed"))
        assert change == tuple(stacks[victim][k]-old[victim][k] for k in "ADS"), (about, change)
        r, old, about, _ = step("raise", [38255])
        raised = texts_of(world, "ACM_Com_Summon_Undead")
        assert ([r.arrival.unit] if r.arrival.count else []) == [one[2] for one in raised], (about, r.arrival.unit)

        # The end of an order, line 37908, and the turn of a commander, lines 35841 and 37689.
        erm.reset()
        sides, heroes = fighters(rng, erm, acting)
        action = rng.choice(("move", "defend", "attack", "shoot", "cast"))
        e = records["HitOver"](action=actions.index(action), visible=1, side=sides[acting])
        stacks = {}
        actor = soldier(rng, e.acting, stacks, acting, rng.choice((commanders, commanders, commanders, others)), 2)
        aim = soldier(rng, records["HitStack"](), stacks, 1-acting, others, 5)
        world = erm.world = Order(heroes, e, stacks, actor, aim, acting, action)
        erm.write("i", "battle_isVisible", 1, None)
        values, ranges = feed(erm, rng, (20, 21, 24, 40))
        erm.at(37908)
        with vm.draws(*values, above=True) as drawings:
            r = vm.send("HitOver", e)
        about = case, "over", action, stacks[actor], sides[acting].officer.path, values
        assert drawings_of(drawings) == ranges and r.fear == bool(texts_of(world, "fear")), (about, drawings, ranges, r.fear, world.log)
        met["over", "fear"] = met.get(("over", "fear"), 0)+r.fear
        e = records["BattleAction"](stage=9)
        e.options.heals = rng.random() < 0.6
        if stacks[actor]["T"] >= 174 and sides[acting].present:
            o, hero = e.options, heroes[acting]
            o.commander, o.officer = True, sides[acting].officer
            space(o.formation)
            e.actor.side, e.actor.count = acting, stacks[actor]["N"]
            e.actor.health, e.actor.wound = stacks[actor]["H"], stacks[actor]["L"]
            reserve = (e.left, e.right)[acting]
            reserve[6], reserve[11], reserve[12] = hero.machines, hero.called, hero.regenerated
            erm.write("i", f"{('Att', 'Def')[acting]}_Com_Regeneration_ability", e.options.heals, None)
            world.log.clear()
            values, ranges = feed(erm, rng)
            for one in erm.triggers["FU", "OnBattleRegeneratePhase"]:
                if one[2].endswith(":35841") or any("^Att_Commander_Summon_WM_Round^" in text for text, _ in one[1]):
                    erm.at(int(one[2].rsplit(":", 1)[1]))
            called = texts_of(world, "ACM_Com_Summon_Warmachine")
            if called:
                values.append(0)
                ranges.append((0, 5))
            with vm.draws(*values, above=True) as drawings:
                r = vm.send_one("advanced_classes", "BattleAction", e).support
            about = case, "turn", stacks[actor], sides[acting].officer.path, values, world.log
            assert drawings_of(drawings) == ranges, (about, drawings, ranges)
            note = r.cue.message
            assert [seen(note)][:bool(note)] == [seen(drawn(one[1])) for one in texts_of(world, "note")], (about, note)
            assert ([r.arrival.unit] if r.arrival.count else []) == [one[2] for one in called], (about, r.arrival.unit)
            assert e.actor.wound-r.heal == stacks[actor]["L"], (about, r.heal)
            met["turn", "machine"] = met.get(("turn", "machine"), 0)+bool(r.arrival.count)
            met["turn", "heal"] = met.get(("turn", "heal"), 0)+bool(r.heal)
    never = {key for key, count in met.items() if not count} - {(part, name) for part in parts for name in ("stun", "study", "credit", "again", "shoot", "attack", "defense", "speed")
                                                              if (part, name) not in (("stun", "stun"), ("answer", "again"), ("answer", "shoot"), ("weaken", "attack"),
                                                                                      ("weaken", "defense"), ("weaken", "speed"))}
    assert cases < 500 or not never, never


class Shell(Blow):
    """A Ballista shoots, or somebody strikes a machine."""
    force = 0

    def BM(self, erm, params, op, args):
        stack = self.stacks.get(params[0])
        if stack is None:
            # Nobody stands there.
            args[0].set({"N": 0, "T": -1, "I": -1}[op])
        elif op == "C":
            self.log.append(("bolt", args[0], self.force))
        elif op in "ADSH" and isinstance(args[0], Delta):
            stack[op] += args[0]
        else:
            super().BM(erm, params, op, args)

    def SS(self, erm, params, op, args):
        # The strength and the factor of a spell are changed for one shot.
        if op == "E" and not isinstance(args[1], Ref):
            assert args[0] == 3
            self.force = args[1]
        elif isinstance(args[-1], Ref):
            args[-1].set(0)

    def SN(self, erm, params, op, args):
        if op == "H":
            assert args[:3:2] == ["monname", 0] and erm.value(args[1]) == 148
            args[3].set("Ammo Cart")
        else:
            super().SN(erm, params, op, args)

    def function(self, erm, name, params):
        if name == "ACM_GetDistanceBetweenStacks":
            params[2].set(self.stacks.get(params[1], {}).get("far", 99))
        elif name == "H3_Calc_Crit_Chance_and_Damage":
            params[1].set(self.e.chance)
            params[2].set(self.e.power)
        else:
            super().function(erm, name, params)


def secondary(records, kind=1, human=True, controller=0):
    e = records["BattleDamage"]()
    h = e.hit
    h.step = schema.records["DamageContext"]["step"].names.split().index("secondary")
    h.battle.controller = controller
    h.impact.kind, h.impact.ranged = kind, kind in (1, 3)
    h.battle.order, h.physical.human = (7 if h.impact.ranged else 6), human
    h.impact.source.stack.side, h.impact.target.stack.side = controller, 1-controller
    for team in h.teams:
        team.leader.hero = team.leader.specialty = team.leader.spellSpecialty = -1
        team.leader.worn[:] = [-1]*19
    return e


def shells(vm, ref, rng, cases):
    """The shots of a Ballista, burning arrows and the booby trap, lines 31678 to 32175."""
    erm = original(ref, "ACM_GetDistanceBetweenStacks", "H3_Calc_Crit_Chance_and_Damage", "ACM_GetStackHeadPosition", "ACM_DrawActionPlay")
    lines = [int(one[2].rsplit(":", 1)[1]) for one in erm.triggers["MF", 1] if 31600 < int(one[2].rsplit(":", 1)[1]) < 32200]
    assert len(lines) == 6, lines
    kinds, met = schema.hitKind.names.split(), set()
    for case in range(cases):
        erm.reset()
        kind = rng.choice(("shot",)*5 + ("fireball", "melee", "melee", "around"))
        shot = kind in ("shot", "fireball")
        e = secondary(records, kinds.index(kind), rng.random() < 0.85, rng.randrange(2))
        context, physical = e.hit, e.hit.physical
        own = context.battle.controller
        amount, volleys = rng.choice((1, 7, 40, 250, 5000)), rng.choice((0, 0, 1, 2))
        hits = rng.choice((0, 0, 1, 2, 5))
        chance, power = rng.choice((0, 20, 60, 99)), rng.choice((125, 150, 210))
        (e.left if own == 0 else e.right)[18] = volleys
        e.targetMark = min(3, hits) << 2
        word = lambda name, value: erm.write("i", name, value, None)
        read = lambda name: erm.read("i", name, None)
        sides = []
        for number in range(2):
            if rng.random() < 0.15 and (number or shot is False):
                sides.append(None)
                continue
            team, facts = context.teams[number], Facts(0)
            one = SimpleNamespace(leader=records["Adventurer"](), plan=physical.plans[number])
            engineer(rng, one)
            while number and sides[0] and one.leader.hero == sides[0].hero:
                one.leader.hero = rng.randrange(156)
            for slot, item in enumerate((5, 81)):
                if rng.choice((0, 1, 1, 2)):
                    one.leader.worn[item] = True
                    team.leader.worn[slot] = item
            machines(erm, facts, one)
            team.leader.hero, team.power = one.leader.hero, rng.choice((1, 5, 30))
            facts.power, facts.name = team.power, "Solmyr"
            if number == own:
                # The ERM harness supplies this critical roll explicitly.
                # Only the attacker's Resistance is used for trap damage.
                team.discoveries[2], team.discoveries[3] = chance, power-125
                team.career.skills[26] = one.leader.career.skills[26]
            for step in range(2):
                word(f"H3_Resistance_{step}_Hero{facts.hero}", int(facts.skills[26] > 3+step))
            sides.append(facts)
        stacks = {}

        def stack(number, unit):
            health = rng.choice((1, 3, 20, 21, 60, 90, 101, 200, 390, 600, 900, 5000, 1000001))
            count = rng.choice((1, 1, 20))
            stacks[number] = dict(T=unit, I=number//21, N=count, H=health, A=rng.choice((1, 3, 5, 40)), D=rng.choice((1, 4, 9)), S=rng.choice((3, 4, 9)),
                                  P=number, F=0, far=rng.choice((1, 1, 2, 3)), turns={31: rng.choice((0, 0, 3))}, ranks={31: rng.choice((1, 3))})
            return number
        actor = stack(21*own+rng.choice((0, 2)), rng.choice((146, 146, 146, 2)) if shot else rng.choice((13, 150, 188)))
        machine = rng.random() < (0.1 if shot else 0.85)
        victim = stack(21*(1-own)+rng.choice((0, 3)), rng.choice((145, 146, 147, 148)) if machine else rng.choice((0, 33, 52, 129, 195, 13, 100)))
        for slot in rng.sample([1, 5, 7, 20], 3):
            stack(21*(1-own)+slot, 1)
            if rng.random() < 0.3:
                stacks[21*(1-own)+slot]["N"] = 0
        stacks[victim]["far"] = 0
        for participant, state, number in ((context.impact.source, physical.source, actor),
                                            (context.impact.target, physical.target, victim)):
            s, record = stacks[number], participant.stack
            record.unit, record.side, record.count, record.health, record.hex = s["T"], s["I"], s["N"], s["H"], number
            record.slot = number % 21
            participant.hp = record.health * record.count - (record.health//2 if number == victim and case % 2 else 0)
            record.attack, record.defense, record.speed = s["A"], s["D"], s["S"]
            record.controller, state.turns[31], state.rank[31] = s["I"], s["turns"][31], s["ranks"][31]
        target = context.impact.target
        target.name = b"Ammo Cart"
        for name, value in dict(battle_isVisible=1, battle_acting_stack=actor).items():
            word(name, value)
        for name in "Att", "Def":
            word(f"Ballista_Shot_Counter_{name}", volleys)
        word(f"Ballista_Crippling_Target_{victim}", hits)
        hit = SimpleNamespace(action=1+shot, kind=context.impact.kind, damage=amount, blocked=0, quick=0, acting=own)
        world = erm.world = Shell(sides, hit, stacks, actor, victim, victim, [])
        # The release compares roll > chance. Reflect both values to
        # project roll < chance and keep its subsequent draws in order.
        hit.chance, hit.power, world.human = 99-chance, power, bool(physical.human)
        old = dict(stacks[victim])
        values, ranges = feed(erm, rng, (0, 14, 15, 16, 19, 20, 21, 34, 49, 50, 51, 60, 99))
        levels = physical.plans[own].levels
        for line in lines:
            first, damage = len(values), world.damage
            # 32069 overwrites the percentage with five. Scale the input
            # for the same integer division and the original immunity checks.
            if line == 32038 and 81 in context.teams[own].leader.worn:
                world.damage *= (1, 3, 4, 7)[levels[17]]
            if line == 32117 and not shot:
                # Supply the remaining stack HP for the lethal-hit check,
                # then exercise the two damage branches nested under III.
                health, stacks[victim]["H"] = stacks[victim]["H"], target.hp
                grade = physical.plans[1-own].levels[15]
                if physical.human and sides[1-own] and grade in (1, 2) and target.stack.unit == 148:
                    erm.part(32135, 32172, {1: actor, 4: victim, 90: grade})
                else:
                    erm.at(line)
                stacks[victim]["H"] = health
            else:
                erm.at(line)
            if line == 32038:
                world.damage = damage
            if line == 31787 and len(values) > first:
                values[first] = 99-values[first]
            if line == 31829 and len(values) > first and values[first] == (0, 15, 20, 50)[levels[14]]:
                values[first] -= 1  # Last success on the corrected 0–99 scale.
        with vm.draws(*values, above=True) as drawings:
            r = vm.send_one("advanced_classes", "BattleDamage", e, damage=amount)
        extra, effect = r.secondary, r.physical
        about = case, kind, actor, victim, amount, stacks, [f and f.hero for f in sides], world.log
        assert [(0, high-low) for low, high in drawings] == ranges, (about, drawings, ranges)
        assert r.damage == world.damage, (about, r.damage, world.damage)
        hurt = {one[1]: one[2] for one in world.log if one[0] == "hurt" and one[1] != actor}
        around = {n for n, s in stacks.items() if n != victim and s["I"] == stacks[victim]["I"] and s["N"] and s["far"] <= extra.radius}
        assert hurt == ({n: extra.nearby for n in around} if extra.radius else {}), (about, hurt, extra.nearby, extra.radius)
        edit = (r.left if own == 0 else r.right)[18]
        assert bool(edit.write and edit.value) == (read(f"Ballista_Shot_Counter_{('Att', 'Def')[own]}") > volleys), about
        assert [one[1:] for one in world.log if one[0] == "bolt"] == ([(extra.spell, extra.power)] if extra.spell else []), about
        t = stacks[victim]
        assert bool(effect.shown[0]) == (read(f"Ballista_Crippling_Target_{victim}") > hits), about
        if effect.shown[0]:
            delta = effect.attack, effect.defense, effect.speed, extra.health
            assert delta == tuple(min(t[k]-old[k], 0) for k in "ADSH"), (about, old)
        assert effect.burn == read(f"Burned_Stack_{victim}"), about
        assert [extra.recoil]*bool(extra.recoil) == [one[2] for one in world.log if one[0] == "hurt" and one[1] == actor][:1], about
        assert extra.cue.message == b"".join(drawn(one[1]) for one in world.log if one[0] == "note"), about
        shown = [one[1:] for one in world.log if one[0] == "V"]
        if extra.radius and levels[12] in (1, 2) and not volleys:
            shown.insert(0, (victim, 53))
        actual = [(victim, v) for v in (extra.effect, extra.flash, effect.shown[0]) if v]
        if extra.cue.effect:
            actual.append((actor, extra.cue.effect))
        assert shown == actual, (about, shown)
        outcomes = dict(picture=extra.effect, volley=extra.radius, critical=extra.flash, cripple=effect.shown[0],
                        burn=effect.burn, shock=extra.recoil)
        met |= {name for name, value in outcomes.items() if value} | {f"spell {extra.spell}"}
    assert cases < 500 or len(met) == 11, met


class Warded(Struck):
    """Whether a stack resists a spell. The number of the trigger MR2 is a chance in percent."""
    def __init__(self, sides, e, *rest):
        self.quick, self.mana, self.human = 0, 0, True
        self.sides, self.e, (self.stacks, self.actor, self.target, self.aim, self.schools) = sides, e, rest
        self.action, self.damage, self.log, self.first = self.codes[schema.hitOrder.names.split()[e.action]], e.chance, [], None

    def BM(self, erm, params, op, args):
        if op == "G":
            for target in args[1:]:
                target.set(int(erm.value(args[0]) == 34 and params[0] in self.shielded))
        elif params[0] in self.posts.values():
            args[0].set(next({18: 148, 32: 148, 51: 146, 67: 146, 153: 147, 169: 147}[hex] for hex, n in self.posts.items() if n == params[0]))
        else:
            super().BM(erm, params, op, args)

    def BU(self, erm, params, op, args):
        assert op == "E"
        args[1].set(self.posts.get(args[0], -1))

    def SS(self, erm, params, op, args):
        assert op == "O"
        args[0].set(1 if self.e.friendly else -1)


def wards(vm, ref, rng, cases):
    """The chance to resist a spell, with what pierces it."""
    erm = original(ref, "Check_Com_Masteries")
    lines = [erm.source.count("\n", 0, found.start())+1 for found in re.finditer(r"^!\?MR2\b", erm.source, re.M)]
    assert lines == [8922, 11353, 19227, 19590, 24985, 32380, 32435, 38626], lines
    pieces = 57, 58, 59, 64, 79, 80, 81, 82, 141, 150
    spots = 1, 14, 15, 19, 31, 35, 48, 49, 53, 65, 69, 82, 83, 137, 150, 151, 155, 167, 171, 184, 185, 100
    changed = 0
    for _ in range(cases):
        e = SimpleNamespace(spell=rng.choice((15, 21, 26, 54, 57, 61, 61, rng.randrange(10, 70))), action=7, first=rng.random() < 0.4,
                            chance=rng.choice((0, 20, 95, 100)), acting=rng.randrange(2), friendly=rng.random() < 0.3,
                            sides=(records["HitSide"](), records["HitSide"]()), target=records["HitStack"](),
                            ward=[0, 0], resisted=[0, 0], aura=[0, 0], posts=[0, 0, 0])
        erm.reset()
        word = lambda name, value: erm.write("i", name, value, None)
        sides, posts, shielded = [], {}, set()
        for side, s in enumerate(e.sides):
            if rng.random() < 0.15:
                sides.append(None)
                word(f"battle_hero_{side}", -1)
                continue
            s.present, facts = 1, Facts(0)
            adventurer(rng, erm, facts, s.leader, pieces, [n for n in range(156) if n % 2 == side])
            id = s.leader.hero
            skilled(rng, erm, facts, s.leader, (16,))
            facts.commander = o = records["Officer"](dwarf=rng.randrange(60))
            s.officer, e.ward[side], e.aura[side] = o, rng.randrange(4), rng.randrange(4)
            for name, value in (("battle_hero", id), ("WM_MR_Ench", e.ward[side]), ("WM_MR_Aura", e.aura[side])):
                word(f"{name}_{side if name == 'battle_hero' else id}", value)
            # Compare the first eleven with the original. The native
            # check covers Anti-Magic beyond that script's loop.
            stack = rng.randrange(11)
            if rng.random() < 0.5:
                shielded.add(21*side+stack)
            sides.append(facts)
        word("battle_current_side", e.acting)
        side = rng.randrange(2)
        for i, hex in enumerate(((18, 51, 153), (32, 67, 169))[side]):
            if rng.random() < 0.6:
                e.posts[i], posts[hex] = 1, 21*side+15+i
        t, target = e.target, 21*side+rng.randrange(15)
        t.unit, t.side, t.shooter = rng.choice((0, 144, 145, 146, 147, 148, 149, 150, 174, 182, 191, 192)), side, rng.randrange(2)
        t.hex = rng.choice(spots)
        e.own = side == e.acting and sides[side] is not None
        erm.world = world = Warded(sides, e, {target: dict(T=t.unit, I=side, F=4*t.shooter, P=t.hex)}, 0, target, target, None)
        world.posts, world.shielded = posts, shielded
        erm.v[997] = 0 if e.first else 1
        erm.trigger("FU", "OnDwarfMagicResistance")
        for line in lines:
            erm.at(line)
        query = records["BattleEstimate"](hit=school_teams(e, 7))
        query.hit.battle.round = 0 if e.first else 1
        query.hit.guard = query.hit.teams[side].leader
        d = query.hit.impact.target.stack
        d.unit, d.side, d.hex, d.slot = t.unit, side, t.hex, target % 21
        guard = query.resistance
        guard.shooter, guard.friendly, guard.posts[:] = t.shooter, e.friendly, e.posts
        guard.antiMagic = any(slot // 21 == side for slot in shielded)
        r = vm.send("BattleEstimate", query, chance=e.chance)
        about = e.spell, e.friendly, e.chance, t.unit, t.hex, side, e.acting, [f and (f.hero, f.worn, f.commander.dwarf) for f in sides], posts
        assert world.damage == erm.read("i", "Total_MR2_ValueNew", None), about
        assert r.chance == min(100, max(0, world.damage)), (about, r.chance, world.damage)
        changed += world.damage != e.chance
    assert changed > cases/3, changed
