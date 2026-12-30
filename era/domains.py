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
* This file for the rest. The generated header era_choices.h gives it to the
  engine: `C.quality.relic` is `CatalogQualityRelic`.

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

    @property
    def table(self):
        return self.name[0].lower() + self.name[1:]

    def called(self, value):
        """The names of a number, the usual one first."""
        return [name for name, number in self.names.items() if number == value]


@dataclass(frozen=True, eq=False)
class By:
    """A number whose domain depends on another argument or field: the subject
    of a specialty is a spell or a creature by the kind of the specialty.
    `cases` tells for each name of the other one."""
    selector: str
    cases: dict
    other: object = None
    of: object = None       # the domain of the other one, unless that is a text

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


def missing(domain):
    """The names that C++ gets from here, by number."""
    names = [(n, call) for call, n in domain.names.items() if call not in domain.cpp and call not in domain.ends]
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


def engine(name, header, enum, patterns, doc, *, shift=0, bits=False, last=None, more="", prefer="", measure=False, open=False):
    """A domain whose names come from an enumeration of the engine. The star of
    a pattern stands for the name, and a pattern with `!` leaves some out.
    `more` names what the enumeration lacks, `prefer` the usual one of several
    names for a number. `bits` numbers the flags."""
    domain = Domain(name, doc, origin=f"{enum} in include/{header}", measure=measure, open=open)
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
SKILL = engine("Skill", "Game/secondaryskill.h", "TSecondarySkill", "eSecSkill*", "A secondary skill.")
CREATURE = engine(
    "Creature", "Game/armygrp.h", "TCreatureType", "eCreature*", "A creature. The commanders come twice, for the attacker "
    "and for the defender.", more="notUsed1=122 notUsed2=124 notUsed3=126 notUsed4=128 "
    "paladinA=174 hierophantA templeGuardianA succubusA soulEaterA bruteA ogreLeaderA shamanA astralSpiritA "
    "paladinD=183 hierophantD templeGuardianD succubusD soulEaterD bruteD ogreLeaderD shamanD astralSpiritD")
ITEM = engine(
    "Item", "Game/artifact_type.h", "TArtifact", "eArtifact*", "An artifact.",
    more="highlightedSlot=144 artifactLock mithrilMail=147 swordOfSharpness helmOfImmortality pendantOfSorcery bootsOfHaste "
    "bowOfSeeking dragonEyeRing hardenedShield slavasRingOfPower blankSword=162 blankHornedRing=164 blankGemmedRing "
    "blankNeckBroach blankArmor blankSurcoat blankBoots blankHorn")
SPELL = engine("Spell", "Game/spell_type.h", "SpellID", "eSpell*", "A spell, or from 70 on an effect that only creatures cause.",
               more="lastAdventureSpell=9 lastCombatSpell=69")
EFFECT = engine("Effect", "Game/spelleffect_type.h", "TSpellEffectID", "eSpellEffect*", "A picture effect of a battle.")
HERO = engine("Hero", "Game/heroid.h", "THeroID", "eHero*", "A hero, by the working name of the original game.")
PROFESSION = engine("Profession", "Game/heroclass.h", "THeroClass", "eClass*", "A hero class.", more="none=-1")
SPECIALTY = engine("Specialty", "Game/herospec.h", "THeroAbilityKind", "eHeroAbility*", "The kind of a hero's specialty.",
                   more="none=-1")
# What a rule offers for a new level.
SKILL_OFFER = _add(Domain("SkillOffer", "A secondary skill for a new level, or whose draw it is.",
                          dict(SKILL.names, drawn=-2), SKILL.cpp, SKILL.origin, ends=SKILL.ends))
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
                  prefer="fort citadel castle villageHall townHall cityHall capitolHall shipyard resourceSilo")
OBJECT = engine("Object", "Game/adventureobjecttype.h", "TAdventureObjectType", "*", "A kind of object on the map.",
                more="unused1=1 unused40=40")
# Two places of Horn of the Abyss use numbers of the scenery (era_abyss.h).
for _word, _kind in (("Warehouse", 142), ("AbyssPlace", 144)):
    OBJECT.names = {_plain(_word): _kind, **OBJECT.names}
    OBJECT.cpp[_plain(_word)] = _word
GROUND = engine("Ground", "Game/armygrp.h", "TSpecialTerrainType", "MAGIC_TERRAIN_*", "The magical ground of a battle.")
PICTURE = engine(
    "Picture", "Game/armygrp.h", "EGameResource", "RES_* * !const_* !ABANDONED",
    "The kind of a picture in a dialog. A number goes with it: an amount, or which spell, artifact or building.",
    more="none=-1 mithril=7 smallWood=38 smallMercury smallOre smallSulfur smallCrystal smallGems smallGoldCoin smallMithril")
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
    "grotto sanctuary mansion=24 spit redTower blackTower ivoryTower churchyard shop picket")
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
    """The names of the creatures in a table of numbers or enumerators."""
    numbered = {str(value): call for call, value in reversed(CREATURE.names.items())}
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
    "treeOfKnowledgeForbidden tavernForbidden magicWellForbidden whirlpoolForbidden")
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
    "Landmark", "A building that WoG adds to the map, a subtype of `C.object.pyramid`. The four Sphinxes ask a riddle.",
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

# What the numbers beside a kind are.
ABOUT_SPECIALTY = By("kind", {
    "secondarySkill": SKILL, "creature": CREATURE, "creatureUniversal": CREATURE, "creatureUpgrade": CREATURE,
    "resource": RESOURCE, "spell": SPELL, "woG": SUBJECT, "speed": AMOUNT}, SUBJECT, SPECIALTY)
OWN_SPECIALTY = By("specialty", ABOUT_SPECIALTY.cases, SUBJECT, SPECIALTY)
ABOUT_PICTURE = By("kind", {
    "artifact": ITEM, "artifactWText": ITEM, "spell": SPELL, "monster": CREATURE, "hero": HERO, "color": COLOR, "townIcon": FRAME,
    **{f"buildingTt{i}": BUILDING for i in range(9)}}, of=PICTURE)
_subtypes = {
    "creatureBank": BANK, "creatureGenerator1": DWELLING, "garrison": GARRISON, "garrison2": GARRISON, "mine": MINE, "abandonedMine": MINE,
    "pyramid": LANDMARK, "treasureChest": CHEST, "shrine1": SHRINE,
    "resource": RESOURCE, "warehouse": RESOURCE, "artifact": ITEM,
    "monster": CREATURE, "borderGuard": KEY_COLOR, "borderTent": KEY_COLOR,
    "borderGate": KEY_COLOR, "town": FACTION, "hero": HERO, "prison": HERO, "spellScroll": SPELL}
ABOUT_OBJECT = By("kind", _subtypes, SUBTYPE, OBJECT)
ABOUT_SITE = By("site", _subtypes, SUBTYPE, OBJECT)
# A place of an army with a count of 0 is empty, whatever the creature is.
FOR_COUNT = By("count", {"0": AMOUNT}, CREATURE)
PICTURES = Pairs(PICTURE, ABOUT_PICTURE)
TROOPS = Pairs(CREATURE)
