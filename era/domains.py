"""The names of the numbers that name something.

A number of the interface either measures something, such as a level or an
amount of gold, or it names something: a spell, the side of a battle, a kind
of week. A domain is one such kind of names. era/world.py and era/schema.py
say for every member and field which domain its number belongs to. From here
come the tables that rules read as `C.spell` and the types such as `C.Spell`.

A thing has one name in both languages, and one place gives it:

* The engine's own enumeration, wherever it has one. The Luau name is the
  enumerator without what all of its enumeration share, in words put together
  with a small first letter: `eCreaturePitFiend` is `C.creature.pitFiend`,
  `FOUNTAIN_OF_YOUTH` is `C.object.fountainOfYouth`.
* The game itself, where it shows another name than the engine works with. The
  Zombie of the game is `eCreatureZombieLord`, and rules say `C.creature.zombie`.
  `shown=` below lists these, the engine's word first.
* This file for the rest. The generated header era_choices.h gives it to the
  engine: `C.quality.relic` is `CatalogQualityRelic`.

Some members that belong together are a part of the domain, `C.spells.strike(id)`,
and a number that follows from another is a relation, `C.creatures.eighthOf(town)`.
Both have one line here, and C++ asks `Catalog::spellStrike(id)`.

The names of one mod are a table in that mod, see era/AUTHORING.md.
"""
from dataclasses import dataclass, field
from functools import cache
from fnmatch import fnmatchcase
from pathlib import Path
import re

INCLUDE = Path(__file__).resolve().parents[1] / "include"
RESERVED = {"and", "break", "do", "else", "elseif", "end", "false", "for", "function", "if", "in", "local", "nil",
            "not", "or", "repeat", "return", "then", "true", "until", "while"}
# Enumerators that count the others or mark an end of their list.
BOUNDS = ("kNum*", "kMax*", "MAX_*", "*_COUNT", "const_first_*", "Lowest*", "Highest*", "*Count", "*Kinds", "*Span")


@dataclass(eq=False)
class Domain:
    name: str                                    # the type C.Spell and the table C.spell
    doc: str
    names: dict = field(default_factory=dict)    # Luau name -> number, the first one of a number is the usual one
    cpp: dict = field(default_factory=dict)      # Luau name -> enumerator
    origin: str = ""                             # the enumeration of the engine
    # An amount after all, apart from the few numbers that have a name: a rule
    # may write 12, but not -1 if that says that there is none.
    measure: bool = False
    # The names come from the rule that uses them, such as the controls of its
    # window.
    open: bool = False
    ends: set = field(default_factory=set)
    shown: dict = field(default_factory=dict)    # Luau name -> the engine's word, where the game shows another one
    shift: int = 0                               # what a number has more than the enumerator
    parts: dict = field(default_factory=dict)    # the parts and the relations by their names

    @property
    def table(self):
        return self.name[0].lower() + self.name[1:]

    @property
    def plural(self):
        """The table of the parts, `C.spells` beside `C.spell`."""
        if self.table.endswith("y"):
            return self.table[:-1] + "ies"
        return self.table + ("es" if self.table.endswith(("s", "sh", "ch", "hero")) else "s")

    def called(self, value):
        """The names of a number, the usual one first."""
        return [name for name, number in self.names.items() if number == value]

    def part(self, name, words, doc):
        """Some of the members, for which rules and engine ask by one name.

            CREATURE.part("emissary", "emissaryOfWar..emissaryOfLore", "...")
            C.creatures.emissary(id)               in Luau
            Era::Catalog::creatureEmissary(id)     in C++

        `words` lists members and stretches. A stretch without an end takes in
        every number on that side, and what has a `!` is left out again."""
        assert name not in self.parts, name
        self.parts[name] = Part(self, name, doc, words, _spans(self.names, words))

    def relation(self, name, formula, doc, *, of=None, **given):
        """A number that follows from others by the way they are numbered.

            CREATURE.relation("eighthOf", "supremeArchangel + faction", "...", faction=FACTION)

        The words of the formula are members of this domain and the parameters.
        Those are given with their domains, and with the usual value if a call
        may leave them out. `//` divides. The result is one of `of`, or of this
        domain."""
        assert name not in self.parts, name
        self.parts[name] = Relation(self, name, doc, formula, of or self,
                                    {word: kind if isinstance(kind, tuple) else (kind, None) for word, kind in given.items()})


@dataclass(frozen=True, eq=False)
class Part:
    domain: object
    name: str
    doc: str
    words: str
    spans: list             # the first and the last number of each stretch, None for no end

    @property
    def cpp(self):
        return self.domain.table + self.name[0].upper() + self.name[1:]

    def _test(self, both, either, shift=0):
        """What holds for the number `id` of a member."""
        out = []
        for first, last in self.spans:
            ends = [f"id == {first - shift}"] if first == last else [
                f"id {how} {end - shift}" for how, end in ((">=", first), ("<=", last)) if end is not None]
            one = both.join(ends)
            out.append(f"({one})" if len(ends) > 1 and len(self.spans) > 1 else one)
        return either.join(out)

    def luau(self):
        return f"function(id: {self.domain.name}): boolean return {self._test(' and ', ' or ')} end"

    def inline(self):
        # The engine counts some things from 0 that rules count from 1.
        return f"inline bool {self.cpp}(int id) {{ return {self._test(' && ', ' || ', self.domain.shift)}; }}"


@dataclass(frozen=True, eq=False)
class Relation:
    domain: object
    name: str
    doc: str
    words: str              # the formula
    of: object
    given: dict             # parameter -> its domain and the usual value

    cpp = Part.cpp

    def _formula(self):
        """With numbers in place of the members."""
        return re.sub(r"[a-z]\w*", lambda m: m[0] if m[0] in self.given else str(self.domain.names[m[0]]), self.words)

    def luau(self):
        params, formula = [], self._formula()
        for word, (kind, usual) in self.given.items():
            params.append(f"{word}: {kind.name if kind else 'number'}{'' if usual is None else '?'}")
            if usual is not None:
                formula = re.sub(rf"\b{word}\b", f"({word} or {usual})", formula)
        return f"function({', '.join(params)}): {self.of.name} return {formula} end"

    def inline(self):
        assert not any(kind and kind.shift for kind in (self.domain, self.of, *(k for k, _ in self.given.values()))), self.name
        params = [f"int {word}{'' if usual is None else f' = {usual}'}" for word, (_, usual) in self.given.items()]
        return f"inline int {self.cpp}({', '.join(params)}) {{ return {self._formula().replace('//', '/')}; }}"


def _spans(names, words):
    """`pikeman..angel monk !cavalier` as stretches of numbers in order."""
    lowest, highest = -1 << 31, 1 << 31
    wanted, barred = [], []
    for word in words.split():
        first, dots, last = word.lstrip("!").partition("..")
        low = names[first] if first else lowest
        high = low if not dots else names[last] if last else highest
        (barred if word[0] == "!" else wanted).append((low, high))
    kept = []
    for first, last in sorted(wanted):
        if kept and first <= kept[-1][1] + 1:
            kept[-1] = kept[-1][0], max(last, kept[-1][1])
        else:
            kept.append((first, last))
    for first, last in barred:
        assert any(a <= first and last <= b for a, b in kept), words
        kept = [(a, b) for one, two in kept for a, b in ((one, min(two, first - 1)), (max(one, last + 1), two)) if a <= b]
    return [(None if a == lowest else a, None if b == highest else b) for a, b in kept]


@dataclass(frozen=True, eq=False)
class By:
    """A number whose domain depends on another argument or field: the subject
    of a specialty is a spell or a creature by the kind of the specialty.
    `cases` tells for each name of the other one."""
    selector: str
    cases: dict
    other: object = None
    of: object = None       # the domain of the other one, unless that is a text

    def __post_init__(self):
        assert self.of is None or self.cases.keys() <= self.of.names.keys(), self.cases.keys() - self.of.names.keys()

    def domain(self, choice):
        return self.cases.get(choice, self.other)


@dataclass(frozen=True, eq=False)
class Pairs:
    """A list that goes by twos, such as a creature and how many."""
    first: object
    second: object = None


domains = {}


def _value(text, known):
    """What an initializer says, or nothing if it takes more to read it."""
    tokens = re.findall(r"\w+|\S+", text)
    words = [str(known.get(t)) if t in known else re.sub(r"(?i)(?<=\d)[ul]+$", "", t) for t in tokens]
    if all(re.fullmatch(r"-?\d+|0[xX][0-9a-fA-F]+|<<|[-+|()]", w) for w in words):
        return eval(" ".join(words), {})
    return None


@cache
def _enums(path):
    """The enumerations of a header with the values that can be read."""
    text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", path.read_text(encoding="latin-1"), flags=re.S)
    out, known = {}, {}
    for found in re.finditer(r"\benum\s+(\w+)?\s*\{([^}]*)\}", text):
        members, value = {}, -1
        for part in filter(None, (p.strip() for p in found[2].split(","))):
            name, equals, given = (p.strip() for p in part.partition("="))
            if equals:
                value = _value(given, known)
            elif value is not None:
                value += 1
            members[name] = known[name] = value
        out[found[1]] = members
    return out


def _plain(word):
    """The Luau name for the words of an enumerator."""
    parts = word.split("_")
    if word == word.upper():
        parts = [p.capitalize() for p in parts]
    word = "".join(p[:1].upper() + p[1:] for p in parts)
    return word[0].lower() + word[1:]


def _add(domain, ends=True):
    assert domain.name not in domains, domain.name
    domains[domain.name] = domain
    # The ends of the list, for a loop or a limit.
    numbers = [n for call, n in domain.names.items() if n >= 0 and call not in ("none", "nothing", "invalid")]
    if ends and not domain.measure and len(set(numbers)) > 3 and "first" not in domain.names:
        domain.names.update(first=min(numbers), last=max(numbers))
        if min(numbers) == 0:
            domain.names["count"] = max(numbers) + 1
        domain.ends = {"first", "last", "count"}
    return domain


def _show(domain, words):
    """The names that the game shows in place of the engine's: `decay=implosion`.
    All change at once, for some of them trade places."""
    calls = dict(pair.split("=") for pair in words.split())
    assert calls.keys() <= domain.names.keys(), calls.keys() - domain.names.keys()
    names = {calls.get(word, word): number for word, number in domain.names.items()}
    assert len(names) == len(domain.names), domain.name
    domain.names = names
    domain.cpp = {calls.get(word, word): enumerator for word, enumerator in domain.cpp.items()}
    domain.shown.update((call, word) for word, call in calls.items())


def _follow(domain, other, *tails):
    """The same for names of another domain that are made from these, such as
    the pictures of the spells."""
    _show(other, " ".join(f"{word}{tail}={call}{tail}" for call, word in domain.shown.items() for tail in tails
                          if word + tail in other.names))


def missing(domain):
    """The names that C++ gets from here, by number. They keep the engine's words."""
    names = [(n, domain.shown.get(call, call)) for call, n in domain.names.items()
             if call not in domain.cpp and call not in domain.ends]
    return sorted(names, key=lambda pair: pair[0])


def _words(text, start=0):
    """`attack defense power` counts from `start`. `a=5 b` goes on with 6."""
    names, value = {}, start
    for word in text.split():
        name, equals, given = word.partition("=")
        value = int(given) if equals else value
        assert name not in names, name
        names[name] = value
        value += 1
    return names


def engine(name, header, enum, patterns, doc, *, shift=0, bits=False, last=None, more="", prefer="", shown="", measure=False, open=False):
    """A domain whose names come from an enumeration of the engine. The star of
    a pattern stands for the name, and a pattern with `!` leaves some out.
    `more` names what the enumeration lacks, `prefer` the usual one of several
    names for a number, `shown` those that the game calls otherwise. `bits`
    numbers the flags."""
    domain = Domain(name, doc, origin=f"{enum} in include/{header}", measure=measure, open=open, shift=shift)
    members = _enums(INCLUDE / header)[enum]
    wanted = [p for p in patterns.split() if p[0] != "!"]
    unwanted = [p[1:] for p in patterns.split() if p[0] == "!"]
    for word, value in members.items():
        if any(fnmatchcase(word, p) for p in (*BOUNDS, *unwanted)) or last is not None and value > last:
            continue
        for pattern in wanted:
            if fnmatchcase(word, pattern):
                head, _, tail = pattern.partition("*")
                call = _plain(word[len(head):len(word) - len(tail)])
                break
        else:
            continue
        if call[0].isdigit():
            call = "digit" + call
        if call in RESERVED:
            call += name
        if value is None:
            raise ValueError(f"the value of {word} in {header} cannot be read")
        if bits:
            value = value.bit_length() - 1
        if domain.names.setdefault(call, value + shift) != value + shift:
            raise ValueError(f"{enum} would call two numbers {call}")
        domain.cpp.setdefault(call, word)
    for call, value in _words(more).items():
        if call in domain.names:
            raise ValueError(f"{enum} has a name for {call} already")
        domain.names[call] = value
    domain.names = {**{call: domain.names[call] for call in prefer.split()}, **domain.names}
    _show(domain, shown)
    return _add(domain)


def own(name, doc, words, *, start=0, measure=False):
    """A domain that only the rules know."""
    return _add(Domain(name, doc, _words(words, start), measure=measure))


def described(name, doc, words=""):
    """A domain whose names every rule gives itself, apart from a few."""
    return _add(Domain(name, doc, _words(words), open=True))


# ------------------------------------------------------ things of the game

RESOURCE = engine("Resource", "Game/armygrp.h", "EGameResource", "const_* * !RES_* !ABANDONED",
                  "A resource.", more="mithril=7")
SKILL = engine("Skill", "Game/secondaryskill.h", "TSecondarySkill", "eSecSkill*", "A secondary skill.",
               shown="siegeBallistics=ballistics schoolOfFireMagic=fireMagic schoolOfAirMagic=airMagic "
               "schoolOfWaterMagic=waterMagic schoolOfEarthMagic=earthMagic magicScholar=scholar battleTactics=tactics "
               "battlefieldBallistics=artillery defense=armorer magicResistance=resistance")
CREATURE_ROWS = _enums(INCLUDE / "Game/armygrp.h")["TCreatureType"]["kMaxCreatureRows"]
CREATURE = engine(
    "Creature", "Game/armygrp.h", "TCreatureType", "eCreature*", "A creature. The commanders come twice, for the attacker "
    "and for the defender.", more="notUsed1=122 notUsed2=124 notUsed3=126 notUsed4=128 "
    "paladinA=174 hierophantA templeGuardianA succubusA soulEaterA bruteA ogreLeaderA shamanA astralSpiritA "
    "paladinD=183 hierophantD templeGuardianD succubusD soulEaterD bruteD ogreLeaderD shamanD astralSpiritD",
    shown="lightCrossbowman=archer heavyCrossbowman=marksman eliteCentaur=centaurCaptain treefolk=dendroidGuard "
    "briarTreefolk=dendroidSoldier apprenticeGremlin=gremlin caliph=masterGenie nagaSentinel=naga nagaGuardian=nagaQueen "
    "lesserTitan=giant greaterTitan=titan singleHornedDemon=demon dualHornedDemon=hornedDemon pitFoe=pitLord efreet=efreeti "
    "zombie=walkingDead zombieLord=zombie nosferatu=vampireLord blackLord=dreadKnight goblinWolfRider=wolfRider "
    "hobgoblinWolfRider=wolfRaider cyclopsLord=cyclopsKing youngBehemoth=behemoth primitiveLizardman=lizardman "
    "advancedLizardman=lizardWarrior copperGorgon=gorgon bronzeGorgon=mightyGorgon")
ITEM = engine(
    "Item", "Game/artifact_type.h", "TArtifact", "eArtifact*", "An artifact.",
    more="highlightedSlot=144 artifactLock mithrilMail=147 swordOfSharpness helmOfImmortality pendantOfSorcery bootsOfHaste "
    "bowOfSeeking dragonEyeRing hardenedShield slavasRingOfPower blankSword=162 blankHornedRing=164 blankGemmedRing "
    "blankNeckBroach blankArmor blankSurcoat blankBoots blankHorn",
    shown="spellbook=spellBook holyGrail=grail helmOfTheChaos=helmOfChaos crownOfDragonTooth=crownOfDragontooth "
    "pendantOfAgitation=pendantOfNegativity inexhaustableCartOfOre=inexhaustibleCartOfOre "
    "inexhaustableCartOfLumber=inexhaustibleCartOfLumber hipsOfLegion=loinsOfLegion")
SPELL = engine("Spell", "Game/spell_type.h", "SpellID", "eSpell*", "A spell, or from 70 on an effect that only creatures cause.",
               more="lastAdventureSpell=9 lastCombatSpell=69",
               shown="skuttleBoat=scuttleBoat identify=visions flight=fly dimensionWalk=dimensionDoor portal=townPortal "
               "stoneWall=forceField magicBolt=magicArrow iceRay=iceBolt decay=implosion spontaneousCombustion=fireball "
               "fireblast=inferno sacredBreath=destroyUndead firestorm=armageddon backlash=magicMirror bloodLust=bloodlust "
               "toughSkin=stoneSkin disruptiveRay=disruptingRay tailWind=haste muckAndMire=slow counterstroke=counterstrike "
               "acidBreathDefense=acidBreath")
EFFECT = engine("Effect", "Game/spelleffect_type.h", "TSpellEffectID", "eSpellEffect*", "A picture effect of a battle.")
_follow(SPELL, EFFECT, "", "Ray", "Burst")
HERO = engine("Hero", "Game/heroid.h", "THeroID", "eHero*", "A hero.",
              shown="gier=orrin rislav=valeska desslock=edric cuthbert=sylvia sirChristian=christian hester=cuthbert "
              "galdwyn=adelaide engle=caitlin alagar=jenova elleshar=kyrre clova=uland kyrre=elleshar kyriell=malcom "
              "jenova=alagar rugard=josephine neelam=neela khem=iona fion=fiona aragorn=rashka xyron=octavia rashka=xyron "
              "skullreaver=tamika galThran=galthran viDomina=vidomina wystan=oris oris=wystan")
PROFESSION = engine("Profession", "Game/heroclass.h", "THeroClass", "eClass*", "A hero class.", more="none=-1",
                    shown="pagan=demoniac")
SPECIALTY = engine("Specialty", "Game/herospec.h", "THeroAbilityKind", "eHeroAbility*", "The kind of a hero's specialty.",
                   more="none=-1", shown="woG=wog")
# What a rule offers for a new level.
SKILL_OFFER = _add(Domain("SkillOffer", "A secondary skill for a new level, or whose draw it is.",
                          dict(SKILL.names, drawn=-2), SKILL.cpp, SKILL.origin, ends=SKILL.ends, shown=SKILL.shown))
PRIMARY = engine("Primary", "Game/primaryskill.h", "TPrimarySkill", "ePriSkill*", "A primary skill.", more="none=-1")
PLACE = engine("Place", "Game/artifact.h", "TArtifactSlot", "eArtifactSlot* !eArtifactSlotAny",
               "A place on the body of a hero, one more than the engine counts.", shift=1)
FACTION = engine("Faction", "Game/town_type.h", "TTownType", "eTown*", "A faction.")
TERRAIN = engine("Terrain", "Game/terrain_type.h", "TTerrainType", "eTerrain*", "The ground of a square or a battle.", last=9)
STEP = _add(Domain("Step", "What a hero walks over: a ground, or a road over it.",
                   dict(TERRAIN.names, dirtRoad=10, gravelRoad=11, cobblestoneRoad=12), TERRAIN.cpp, TERRAIN.origin,
                   ends=TERRAIN.ends))
BUILDING = engine("Building", "Game/town.h", "type_building_id", "*_ID const_*",
                  "A building of a town. Those that only one faction has share a number with those of the others.",
                  more="none=-1",
                  prefer="fort citadel castle villageHall townHall cityHall capitolHall shipyard resourceSilo",
                  shown="capitolHall=capitol dockWithBoat=shipyardWithBoat holyGrail=grail")
_follow(CREATURE, BUILDING, "Generator", "Horde")
OBJECT = engine("Object", "Game/adventureobjecttype.h", "TAdventureObjectType", "*", "A kind of object on the map.",
                more="unused1=1 unused40=40",
                shown="blackBox=pandorasBox borderTent=keymastersTent cloverField=swanPond cloverField2=cloverField "
                "deadGuy=corpse defenseTower=marlettoTower dragonCity=dragonUtopia holyGrail=grail "
                "lithOnewayEntrance=oneWayEntrance lithOnewayExit=oneWayExit lithTwoway=twoWayMonolith "
                "magicSchool=schoolOfMagic mercCamp=mercenaryCamp powerSchool=starAxis seer=seerHut sepulcher=crypt "
                "trainingGrounds=learningStone undergroundGate=subterraneanGate warSchool=schoolOfWar "
                "warriorTomb=warriorsTomb")
# Two places of Horn of the Abyss use numbers of the scenery (era_abyss.h).
for _word, _kind in (("Warehouse", 142), ("AbyssPlace", 144)):
    OBJECT.names = {_plain(_word): _kind, **OBJECT.names}
    OBJECT.cpp[_plain(_word)] = _word
GROUND = engine("Ground", "Game/armygrp.h", "TSpecialTerrainType", "MAGIC_TERRAIN_*", "The magical ground of a battle.")
PICTURE = engine(
    "Picture", "Game/armygrp.h", "EGameResource", "RES_* * !const_* !ABANDONED",
    "The kind of a picture in a dialog. A number goes with it: an amount, or which spell, artifact or building.",
    more="none=-1 mithril=7 smallWood=38 smallMercury smallOre smallSulfur smallCrystal smallGems smallGoldCoin smallMithril",
    shown="artifactWText=namedArtifact buildingTt0=castleBuilding buildingTt1=rampartBuilding buildingTt2=towerBuilding "
    "buildingTt3=infernoBuilding buildingTt4=necropolisBuilding buildingTt5=dungeonBuilding buildingTt6=strongholdBuilding "
    "buildingTt7=fortressBuilding buildingTt8=confluxBuilding")
KEY = engine(
    "Key", "Game/inputmgr.h", "EKeyCodes", "KEYCODE_* !KEYCODE_ASCII_DEL !KEYCODE_NUMBER_ROW_2", "A key.",
    more="none=0 digit3=4 digit6=7 digit7 digit9=10 digit0 minus equals backspace y=21 leftBracket=26 rightBracket "
    "control=29 g=34 j=36 x=45 keypadStar=55 capsLock=58 f9=67 numLock=69 scrollLock keypadMinus=74 keypadPlus=78 "
    "insert=82 sysRq=84 unused1 unused2")
MASTERY = engine("Mastery", "Game/secondaryskill.h", "TSkillMastery", "eMastery*",
                 "The rank of a secondary skill, and how well a spell is cast.", more="master=4 grandmaster")
SIDE = engine("Side", "Game/armygrp.h", "ECombatSide", "COMBAT_*", "A side of a battle.", more="none=-1")
DIFFICULTY = engine("Difficulty", "Game/difficulty.h", "EGameDifficulty", "GAME_DIFFICULTY_*", "The difficulty of the game.")
WEEKDAY = engine("Weekday", "Game/game.h", "EDayOfWeek", "DAY_OF_WEEK_*", "A day of the week.",
                 more="tuesday=2 wednesday thursday saturday=6")
VICTORY = engine("Victory", "Game/conditiontype.h", "TVictoryConditionType", "eVC*", "The special victory condition of a map.")
FORT = engine("Fort", "Game/cmbtmgr.h", "TFortificationLevel", "eFortification*", "The walls of a town.")
SCHOOL = engine("School", "Game/spellschool.h", "TSpellSchool", "const_*_school eSchool*",
                "A school of magic. A spell of several schools has their sum.")
KEY_COLOR = engine("KeyColor", "Game/keycolor.h", "EKeyColor", "KEY_*", "The color of a Keymaster's Tent and its gates.")
EVENT_TEXT = engine("EventText", "Game/events.h", "EAdventureEventText", "ADV_EVENT_TEXT_*", "A row of advevent.txt.")
PHRASE = engine("Phrase", "ResourceManager/textresource.h", "EGeneralTextIndex", "GENERAL_TEXT_*", "A row of the game's general texts.")
TEXT_COLOR = engine("TextColor", "ResourceManager/font.h", "TColor", "*", "A color of a text.", more="ink=23 red=27")
BANK = engine(
    "Bank", "Game/creature_bank.h", "type_creature_bank_type", "const_*_bank !const_first_*",
    "A kind of creature bank, a subtype of `C.object.creatureBank`. The first ten have objects of their own as well.",
    more="huntingLodge=11 snowGrotto martialSpirit pacification magicians legends transylvanianTavern homeOfTheBat lostBottle "
    "grotto sanctuary mansion=24 spit redTower blackTower ivoryTower churchyard shop picket", shown="sepulcher=crypt")
CAMPAIGN = engine("Campaign", "Game/savegame.h", "ECampaignOrdinal", "CAMPAIGN_* !CAMPAIGN_NONE", "A campaign.", more="none=-1")
GARRISON = engine("Garrison", "Game/advmgr_objects.h", "EGarrisonType", "GARRISON_*", "A kind of garrison.")
MINE = engine("Mine", "Game/armygrp.h", "EGameResource", "* !RES_* !const_*", "A kind of mine, by what it brings.", last=7)
STANCE = engine("Stance", "Game/quickinfowindow.h", "TDisposition", "*", "What a band would do when a hero comes.")

TRAIT = engine("Trait", "Game/creature_flags.h", "creatureFlags", "creature*", "What a creature is or can do.", bits=True)
for _word, _bit in _enums(INCLUDE / "Game/era_battle_hooks.h")["StackTrait"].items():
    if _word != "TraitEnd":
        TRAIT.names[_plain(_word[5:])], TRAIT.cpp[_plain(_word[5:])] = _bit, _word

def _rows(path, table, pattern):
    """What stands in the rows of a table of the engine, one after the other."""
    text = (INCLUDE.parent / path).read_text(encoding="latin-1")
    rows = re.sub(r"//[^\n]*", "", text[text.index(table + "[") + len(table):].partition("= {")[2].partition("\n};")[0])
    return re.findall(pattern, rows)


def _creatures(path, table):
    """The engine's words for the creatures in a table of numbers or enumerators."""
    numbered = {str(value): CREATURE.shown.get(call, call) for call, value in reversed(CREATURE.names.items())}
    return [numbered.get(word) or _plain(word.removeprefix("eCreature")) for word in _rows(path, table, r"\w+")]


def _numbered(calls):
    """The second row of one name gets a 2."""
    names = {}
    for value, call in enumerate(calls):
        same = 1
        while (call if same == 1 else f"{call}{same}") in names:
            same += 1
        names[call if same == 1 else f"{call}{same}"] = value
    return names


DWELLING = _add(Domain(
    "Dwelling", "A dwelling on the map, a subtype of `C.object.creatureGenerator1`, by the creature that lives there.",
    {**_numbered(_creatures("src/Game/creaturetype.cpp", "TCreatureType gCreatureGenerator1Types")
                 + _creatures("src/Game/era_rule_roster.inc", "int dwellings")), "none": -1}))
_follow(CREATURE, DWELLING, "", "2")
SHARED_DWELLING = own("SharedDwelling", "A map dwelling with up to four slots.",
                      "elementalConflux golemFactory")
OBSTACLE = _add(Domain(
    "Obstacle", "An obstacle of the battlefield, by the file of its picture without the Ob.",
    _numbered(_plain(word) for word in _rows("src/Game/cmbtmgr.cpp", "::ObstacleInfo", r'"(?i:ob)(\w+)\.def"'))))

# ------------------------------------------------- what the rules made of it

FATE = engine(
    "Fate", "Game/era_fate.h", "Fate", "* !FateKinds",
    "A timed blessing or curse on a hero. The one of a place keeps the hero away from it.",
    more="waterWheelForbidden=22 dwellingForbidden arenaForbidden powerSchoolForbidden gardenOfRevelationForbidden "
    "trainingGroundsForbidden libraryForbidden defenseTowerForbidden mercCampForbidden magicSchoolForbidden "
    "universityForbidden warSchoolForbidden witchHutForbidden undergroundGateForbidden treasureChestForbidden "
    "mysticalGardenForbidden resourceForbidden thievesDenForbidden fountainOfYouthForbidden sepulcherForbidden "
    "hillFortForbidden shrineForbidden lighthouseForbidden landCartographerForbidden undergroundCartographerForbidden "
    "waterCartographerForbidden blackMarketForbidden lithOnewayForbidden obeliskForbidden pillarOfFireForbidden "
    "tradingPostForbidden pyramidForbidden prisonForbidden observatoryForbidden sanctuaryForbidden stablesForbidden=58 "
    "treeOfKnowledgeForbidden tavernForbidden magicWellForbidden whirlpoolForbidden",
    shown="lithOnewayForbidden=oneWayMonolithForbidden")
_follow(OBJECT, FATE, "Forbidden")
SCOPE = engine("Scope", "Game/era_store.h", "Scope", "Scope*", "What a saved number belongs to.")
SHARING = engine("Sharing", "Game/era_store.h", "Sharing", "Share*", "What becomes of a number of troops when stacks join.")
SPARE = engine("Spare", "Game/era_relics.h", "SpareCopies", "Spare*", "Whose second copy of an artifact goes into the backpack.")
RECIPIENT = engine("Recipient", "Game/era_magic.h", "SpellRecipientNames", "SpellRecipient*", "On whom a spell works.")
TRAP = engine("Trap", "Game/era_magic.h", "SpellTrapNames", "SpellTrap*", "How a trap works.")
REPLY = engine("Reply", "Game/era_battle_hooks.h", "Reply", "*Reply Reply*", "Whether a stack strikes back.")

FLAG = own("Flag", "A yes or no that is kept or answered as a number.", "no yes")
COLOR = own("Color", "The color of a player.", "none=-1 red blue tan green orange purple teal pink")
TEAM = own("Team", "A team of players, any number from 0.", "none=-1", measure=True)
LAYER = own("Layer", "A layer of the map.", "surface underground")
HALL = own("Hall", "The hall of a town.", "none village town city capitol")
TOWN_LOOK = own("TownLook", "How a town looks on the map.", "whole scratched damaged ruined haunted")
QUALITY = own("Quality", "The class of an artifact.", "special treasure minor major relic")
WEAR = own("Wear", "Where a kind of artifact is worn.",
           "none head shoulders neck rightHand leftHand torso finger feet misc warMachine1 warMachine2 warMachine3 "
           "warMachine4 spellbook")
STAT = own("Stat", "A number of a stack.", "attack defense speed health minDamage maxDamage shots casts replies")
BOOST = own("Boost", "A number of a creature that a week or a rule raises.",
            "attack defense minDamage maxDamage health speed growth shots casts worth")
SUBJECT = own("Subject", "Of a specialty of WoG's own kind. For the others a skill, a creature, a resource or a spell.",
              "none=-1 darkness=1 towns")
MOOD = own("Mood", "The temper of a band, from 0 to 10.", "joins=0 fights=10", measure=True)
TEXT_SIZE = own("TextSize", "The size of the letters of a text.", "small=1 medium large")
WEEK = own("MagicWeek", "A week of magic of the Advanced Classes.",
           "quiet earth air water fire criticalChance criticalDamage weaker discount doubleArrow stronger implosion "
           "earthAgain tripleArrow airAgain quintupleArrow waterAgain lightning fireAgain iceBolt quietAgain fireball "
           "quietAfterwards freeFire freeAir freeEarth freeWater summons block slow haste blessed bloodlust stoneSkin "
           "extraCast artifactPower manaDamage repeatFire repeatWater repeatEarth repeatAir extraCasts power schools "
           "startingMana level strength")

# ------------------------------------- amounts and numbers of single things

AMOUNT = own("Amount", "A number that measures something, where the packer would take it for a name.", "", measure=True)
SAVED = own("Saved", "A saved number that nobody has written.", "none=0", measure=True)
ID = own("Id", "The number of one town, stack, object or set, which has no name.", "none=-1", measure=True)
HEX = own("Hex", "A hex of the battlefield.", "none=-1", measure=True)
ROW = own("Row", "A place in a list, from 1.", "none=0", measure=True)
ARMY_PLACE = own("ArmyPlace", "The place of a stack in its army, 1 to 7. Machines, summons, clones and officers have none.", "none=0",
                 measure=True)
FRAME = own("Frame", "A frame of a .def file.", "none=-1", measure=True)
DEADLINE = own("Deadline", "Days that a player can last without a town.", "usual=-1", measure=True)
PATROL = own("Patrol", "How many squares a hero of the computer may go.", "anywhere=-1", measure=True)
RANSOM = own("Ransom", "The gold to let a hero go.", "none=-1", measure=True)
CHARGE = own("Charge", "The charge of the battery in percent.", "none=-1", measure=True)

# The picture of a specialty is a frame of un44.def. The file starts with
# those of the heroes, by their numbers.
SPECIALTY_PICTURE = own("SpecialtyPicture", "A frame of un44.def.", "none=-1", measure=True)

TOWN_DWELLING = own("TownDwelling", "A dwelling of a town by its tier, then the upgraded ones.",
                    "tier1 tier2 tier3 tier4 tier5 tier6 tier7 upgraded1 upgraded2 upgraded3 upgraded4 upgraded5 upgraded6 "
                    "upgraded7")
LANDMARK = own(
    "Landmark", "A scripted map location. Use Site.place with its name. The four Sphinxes ask a riddle.",
    "none=-1 pyramid=0 venus=2 dwelling merchant=8 tower firstSphinx secondSphinx thirdSphinx fourthSphinx air chamber "
    "water=18 altar=20 stones shrine earth alms fire=29 hydromel academy=32 palace berserker=48 well skull market workshop "
    "cave=57 school=62 sacrifice=65 mirror")
CHEST = own("Chest", "A kind of treasure chest, a subtype of `C.object.treasureChest`. The stones strengthen a Commander.",
            "ordinary=0 trapped deed=5 magicStone=7 attackStone defenseStone speedStone")

SHRINE = own("Shrine", "A kind of the first shrine, a subtype of `C.object.shrine1`. WoG adds two for higher levels.",
             "usual=0 fourthLevel=3 fifthLevel")
SCREEN_SIDE = own("ScreenSide", "A half of the screen where two heroes meet.", "left right")

TEXT_ROW = described("TextRow", "A row of a table of texts.")
TEXT_COLUMN = described("TextColumn", "A column of a table of texts.", "first=0")
ROW_OF_FILE = By("file", {"advevent.txt": EVENT_TEXT}, TEXT_ROW)
WINDOW = described("WindowNumber", "A window in the file of a layout.")
CONTROL = engine("Control", "Game/winmgr.h", "EDialogReturnType", "DIALOG_RETURN_*",
                 "An item of a window that a file has laid out. The file numbers its own, these are the usual buttons.", open=True)
ANSWER = described("Answer", "What a person chose, counted from 1 in the order in which the rule offered it.", "none=0")
SUBTYPE = described("Subtype", "Which one of a kind of object, if that has no names of its own here.", "any=-1 usual")

# ------------------------------------------- parts, and what follows from what

# What the game's numbering groups. A set of one mod is a function of that mod.
CREATURE.part("original", "pikeman..troll", "A creature of the game itself, neutral ones included.")
CREATURE.part("placeholder", "notUsed1 notUsed2 notUsed3 notUsed4", "A number between the elementals that no creature uses.")
CREATURE.part("neutralDragon", "azureDragon..rustDragon", "The Azure, Crystal, Faerie and Rust Dragon, which no town breeds.")
CREATURE.part("machine", "catapult..ammoCart", "Catapult, Ballista, First Aid Tent and Ammo Cart.")
CREATURE.part("siege", "catapult..arrowTower", "A piece of a siege: a war machine or the arrow tower of a castle.")
CREATURE.part("eighthLevel", "supremeArchangel..sacredPhoenix", "The strongest creature of a faction, which WoG added. Each has one.")
CREATURE.part("emissary", "emissaryOfWar..emissaryOfLore", "The Emissaries of War, Peace, Mana and Lore.")
CREATURE.part("commander", "paladinA..astralSpiritD", "A Commander of either side.")
CREATURE.part("soldier", "pikeman..dracolich !notUsed1 !notUsed2 !notUsed3 !notUsed4 !catapult..arrowTower "
              "!emissaryOfWar..emissaryOfLore !paladinA..astralSpiritD",
              "The troops of an army: neither a placeholder nor a piece of a siege, an Emissary or a Commander.")
CREATURE.part("angel", "angel archangel supremeArchangel", "Angels of three levels.")
CREATURE.part("devil", "devil archDevil hellBaron", "Devils of three levels.")
CREATURE.part("drainsLife", "vampireLord bloodDragon ghost", "Feeds on its victims. A Ghost grows by those it kills.")
CREATURE.part("deathCloud", "lich powerLich dracolich", "Its shot is a cloud that kills the living around the target.")
CREATURE.part("burstingShot", "magog lich powerLich dracolich", "Its shot also hits the troops around the target.")
CREATURE.relation("eighthOf", "supremeArchangel + faction", "The creature of the eighth level of a faction.", faction=FACTION)
CREATURE.relation("eighthFaction", "id - supremeArchangel", "The faction of a creature of the eighth level.", of=FACTION, id=CREATURE)
CREATURE.relation("commanderOf", "paladinA + 9 * side + faction", "The Commander of a faction. Without a side the attacker's, "
                  "which looks the same.", faction=FACTION, side=(SIDE, 0))
CREATURE.relation("commanderFaction", "(id - paladinA) % 9", "The faction of a Commander of either side.", of=FACTION, id=CREATURE)
CREATURE.relation("commanderSide", "(id - paladinA) // 9", "The side that a Commander fights on.", of=SIDE, id=CREATURE)
CREATURE.relation("native", "14 * faction + place", "A creature of a town from Castle to Fortress. They stand in rows of "
                  "fourteen, and an upgraded one follows its basic form: places 0 and 1 are the first level, 12 and 13 the "
                  "seventh.", faction=FACTION, place=None)

SPELL.part("adventure", "firstAdventureSpell..lastAdventureSpell", "A spell of the adventure map.")
SPELL.part("combat", "firstCombatSpell..lastCombatSpell", "What a hero can cast in a battle, Titan's Lightning Bolt included.")
SPELL.part("ofHeroes", "firstAdventureSpell..lastCombatSpell", "Any spell of a hero.")
SPELL.part("ofCreatures", "stoneGaze..acidBreath", "What only creatures cause, from the gaze of a Medusa to the acid of a "
           "Rust Dragon.")
SPELL.part("atTroops", "magicArrow..clone", "Works on troops, all but Remove Obstacle. Those before them change the field or its "
           "walls, and those behind them call elementals.")
SPELL.part("strike", "magicArrow..armageddon", "Strikes with damage as it is cast. Titan's Lightning Bolt belongs to an artifact and "
           "is none of them.")
SPELL.part("fieldWide", "deathRipple..armageddon", "Strikes all over the field: Death Ripple, Destroy Undead and Armageddon.")
SPELL.part("lightning", "lightningBolt chainLightning titansLightningBolt", "Lightning Bolt, Chain Lightning and Titan's Lightning Bolt.")
SPELL.part("protection", "protectionFromAir..protectionFromEarth", "Protection from one of the four schools.")
SPELL.part("elemental", "summonFireElemental..summonAirElemental", "Calls elementals.")

SKILL.part("machine", "ballistics artillery firstAid", "The skills of the war machines: Ballistics, Artillery "
           "and First Aid.")
SKILL.part("school", "fireMagic..earthMagic", "Fire, Air, Water and Earth Magic.")
PRIMARY.part("might", "..defense", "Attack and Defense. The other two serve magic.")

ITEM.part("special", "..firstAidTent", "The spell book, a spell scroll, the Grail and the war machines, or no artifact at all.")
ITEM.part("tradable", "centaursAxe.. !highlightedSlot !artifactLock", "Can change hands. Two numbers of the game are only marks "
          "for the places of a hero.")
ITEM.part("ofWog", "axeOfSmashing..", "An artifact that WoG added.")
ITEM.part("regalia", "blankHelmet..", "The last ten of them, which the advanced classes make into their regalia.")
ITEM.part("commanderGear", "axeOfSmashing..slavasRingOfPower", "What only a Commander can wear, from the Axe of Smashing to Slava's Ring.")
ITEM.part("income", "everflowingCrystalCloak..endlessPurseOfGold cornucopia", "Brings resources every day.")
PLACE.part("kit", "warMachine1..spellbook", "A place of a war machine or of the spell book.")

BUILDING.part("mageGuild", "mageGuild1..mageGuild5", "One of the five stages of a mage guild.")
BUILDING.part("fortification", "fort..castle", "Fort, Citadel and Castle.")
BUILDING.part("hall", "villageHall..capitol", "From the Village Hall to the Capitol.")
BUILDING.part("plainDwelling", "dwelling0..dwelling6", "A dwelling before its upgrade.")
BUILDING.relation("guildFor", "mageGuild1 + level - 1", "The stage of the mage guild with spells up to a level from 1 to 5.", level=None)
BUILDING.relation("dwelling", "dwelling0 + number", "The building of a dwelling on the town's own list.", number=TOWN_DWELLING)

TOWN_DWELLING.part("upgraded", "upgraded1..upgraded7", "A dwelling after its upgrade.")

HERO.part("ofCampaign", "sirMullich..", "The heroes of the campaigns, who stand behind all others.")
SPECIALTY.part("leadsCreatures", "creature creatureUniversal creatureUpgrade", "Makes one line of creatures stronger.")
FACTION.part("good", "castle..tower", "Castle, Rampart and Tower.")
FACTION.part("evil", "inferno..dungeon", "Inferno, Necropolis and Dungeon.")
RESOURCE.part("material", "wood..gems", "Wood, ore and the rare resources. Gold and mithril stand behind them.")
TERRAIN.part("land", "..lava", "Every ground but water and rock.")
OBJECT.part("shrine", "shrine1..shrine3", "One of the three kinds of shrines.")
LANDMARK.part("sphinx", "firstSphinx..fourthSphinx", "One of the four Sphinxes.")
BANK.part("emissaryCamp", "martialSpirit..legends", "The camps of Emissaries: Martial Spirit, Pacification, Magicians and Legends.")
CHEST.part("powerStone", "magicStone..speedStone", "A stone that strengthens a Commander.")

# What the numbers beside a kind are.
ABOUT_SPECIALTY = By("kind", {
    "secondarySkill": SKILL, "creature": CREATURE, "creatureUniversal": CREATURE, "creatureUpgrade": CREATURE,
    "resource": RESOURCE, "spell": SPELL, "wog": SUBJECT, "speed": AMOUNT}, SUBJECT, SPECIALTY)
OWN_SPECIALTY = By("specialty", ABOUT_SPECIALTY.cases, SUBJECT, SPECIALTY)
ABOUT_PICTURE = By("kind", {
    "artifact": ITEM, "namedArtifact": ITEM, "spell": SPELL, "monster": CREATURE, "hero": HERO, "color": COLOR, "townIcon": FRAME,
    **{PICTURE.called(PICTURE.names["castleBuilding"] + town)[0]: BUILDING for town in range(9)}}, of=PICTURE)
_subtypes = {
    "creatureBank": BANK, "creatureGenerator1": DWELLING, "garrison": GARRISON, "garrison2": GARRISON, "mine": MINE, "abandonedMine": MINE,
    "pyramid": LANDMARK, "treasureChest": CHEST, "shrine1": SHRINE,
    "resource": RESOURCE, "warehouse": RESOURCE, "artifact": ITEM,
    "monster": CREATURE, "borderGuard": KEY_COLOR, "keymastersTent": KEY_COLOR,
    "borderGate": KEY_COLOR, "town": FACTION, "hero": HERO, "prison": HERO}
ABOUT_OBJECT = By("kind", _subtypes, SUBTYPE, OBJECT)
ABOUT_SITE = By("site", _subtypes, SUBTYPE, OBJECT)
# A place of an army with a count of 0 is empty, whatever the creature is.
FOR_COUNT = By("count", {"0": AMOUNT}, CREATURE)
PICTURES = Pairs(PICTURE, ABOUT_PICTURE)
TROOPS = Pairs(CREATURE)
