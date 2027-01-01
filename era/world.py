"""The game a rule reads and commands.

A hook hands a script handles to the things involved: a hero, a town, a
player. A handle has properties to read, some of them writable, and
commands. Every access goes through one gate into the game, which checks
it. This table is the whole interface. The game's dispatch, the runtime's
handles and the Luau declarations are generated from it.
"""
from dataclasses import dataclass
from pathlib import Path

from domains import (
    ABOUT_OBJECT, ABOUT_PICTURE, ABOUT_SITE, ABOUT_SPECIALTY, ANSWER, ARMY_PLACE, BOOST, BUILDING, CAMPAIGN, CHARGE, COLOR, CONTROL,
    CREATURE, DEADLINE, DIFFICULTY, DWELLING, EFFECT, FACTION, FATE, FORT, FOR_COUNT, FRAME, GROUND, HALL, HERO, HEX, ID,
    ITEM, KEY, KEY_COLOR, LAYER, MASTERY, MOOD, OBJECT, OBSTACLE, OWN_SPECIALTY, PATROL, PHRASE, PICTURE, PICTURES, PLACE,
    PRIMARY, PROFESSION, QUALITY, RANSOM, RECIPIENT, RESOURCE, ROW, ROW_OF_FILE, SCHOOL, SCOPE, SHARING, SIDE, SKILL, SPARE, SPECIALTY,
    SHARED_DWELLING, SPECIALTY_PICTURE, SPELL, STAT, TEAM, TERRAIN, TEXT_COLOR, TEXT_COLUMN, TEXT_SIZE, TOWN_DWELLING, TOWN_LOOK,
    TRAIT, TRAP, TROOPS, VICTORY, WEAR, WEEK, WEEKDAY, WINDOW, By, Domain, Pairs)

# A plain INT measures something. A number that names something says so with
# its domain, see era/domains.py.
INT, BOOL, TEXT = "int", "bool", "text"


def is_number(t):
    return t == INT or isinstance(t, (Domain, By))


@dataclass(frozen=True)
class Ref:
    """A handle, or nothing when the game has none to give. With `always`
    the member cannot come back empty, so a script need not check. An
    `optional` argument may be left out."""
    entity: str
    always: bool = False
    optional: bool = False   # an argument that may be left out


@dataclass(frozen=True)
class List:
    """Numbers or handles, up to `results` of them. The game faults on more.
    As an argument up to 64 numbers, or the rows of a list as texts. Numbers
    may be left out, texts only if they are `optional`."""
    item: object
    optional: bool = False


@dataclass(frozen=True)
class Member:
    entity: str
    name: str
    args: tuple      # ((name, type), ...); empty for a property
    result: object   # None for a command that only succeeds or is refused
    kind: str        # "get", "set", "query" or "command"
    doc: str

    @property
    def op(self):
        stem = self.name[0].upper() + self.name[1:]
        return self.entity + stem + ("Set" if self.kind == "set" else "")

    @property
    def function(self):
        stem = self.op[len(self.entity):]
        head = self.entity.lower() if self.entity.isupper() else self.entity[0].lower() + self.entity[1:]
        return head + stem


@dataclass(frozen=True)
class Entity:
    name: str
    cpp: str         # the game's type, empty for a singleton
    doc: str


@dataclass(frozen=True)
class Setting:
    name: str
    low: int
    high: int
    start: int
    doc: str
    switch: bool


entities = {}
members = []
settings = []
# The room for a list the game returns. Every object of one kind on the
# largest map fits.
results = 4096


def entity(name, cpp, doc):
    assert name not in entities
    entities[name] = Entity(name, cpp, doc)


def _add(entity_name, name, args, result, kind, doc):
    assert entity_name in entities, entity_name
    assert not any(m.entity == entity_name and m.name == name and m.kind == kind for m in members), name
    assert len(args) <= 8
    members.append(Member(entity_name, name, tuple(args), result, kind, doc))


def get(entity_name, name, result, doc):
    """A property a script can read: `hero.level`."""
    _add(entity_name, name, (), result, "get", doc)


def var(entity_name, name, result, doc):
    """A property a script can read and assign: `hero.mana = 10`."""
    assert result in (INT, BOOL, TEXT) or is_number(result)
    _add(entity_name, name, (), result, "get", doc)
    _add(entity_name, name, (("value", result),), None, "set", doc)


def query(entity_name, name, args, result, doc):
    """A question with arguments. Allowed everywhere: `hero:skill(id)`."""
    _add(entity_name, name, args, result, "query", doc)


def command(entity_name, name, args, doc, result=None):
    """A change to the game. Returns false when the game refuses it.
    Not available while the game only asks for a hint or an estimate."""
    _add(entity_name, name, args, result, "command", doc)


def switch(name, doc, start=False):
    """A part of the engine that is off until a feature turns it on."""
    settings.append(Setting(name, 0, 1, int(start), doc, True))
    var("Rules", name, BOOL, doc)


def limit(name, low, high, start, doc):
    """A number the engine works with."""
    settings.append(Setting(name, low, high, start, doc, False))
    var("Rules", name, INT, f"{doc} {low} to {high}.")


# ---------------------------------------------------------------- the game

entity("Game", "", "The running scenario.")
get("Game", "day", INT, "Days since the start, from 1.")
get("Game", "weekday", WEEKDAY, "1 to 7.")
get("Game", "week", INT, "1 to 4.")
get("Game", "month", INT, "From 1.")
query("Game", "hasPicture", [("name", TEXT)], BOOL, "Whether the game or a mod has a .pcx file of this name.")
get("Game", "seed", INT, "A number drawn once for this game. It gives a rule the same choice after loading.")
get("Game", "difficulty", DIFFICULTY, "0 easy to 4 impossible.")
var("Game", "magicWeek", WEEK, "The week of magic that the advanced classes announced, 0 for an ordinary one, up to 46.")
get("Game", "current", Ref("Player"), "The player whose turn it is.")
get("Game", "fastBuilding", BOOL, "With WoG's trainer the towns of the player build as often as they like.")
query("Game", "rankName", [("rank", MASTERY)], TEXT, "What the game calls a rank 1 to 5 of a secondary skill.")
get("Game", "network", BOOL, "Some of the players sit at other computers. A question to one of them must not decide what happens in the game.")
get("Game", "campaign", BOOL, "The scenario belongs to a campaign.")
get("Game", "size", INT, "The side of the map in squares.")
get("Game", "layers", INT, "1, or 2 with an underground.")
get("Game", "bands", List(Ref("Object")), "The bands that wander over the map.")
get("Game", "roamers", INT, "How many bands wander over the map. The game keeps track of 48.")
query("Game", "resourceName", [("id", RESOURCE)], TEXT, "What the game calls a resource, 0 wood to 7 mithril.")
query("Game", "canAlly", [("teams", List(TEAM))], BOOL,
      "Whether the map can be won with these teams, one for each color from red on, -1 to keep one: a person must "
      "not be allied with the player to beat, and at least two teams have to fight.")
command("Game", "setTeams", [("teams", List(TEAM))], "Put every color on a team. Refused as in `canAlly`.")
get("Game", "vacancy", Ref("Player"), "The last color that is vacant, nothing if all play.")
get("Game", "maxHeroes", INT, "How many heroes a player can have on the map.")
get("Game", "players", List(Ref("Player")), "The players still in the game, by color.")
get("Game", "towns", List(Ref("Town")), "Every town, by number.")
get("Game", "heroes", List(Ref("Hero")), "Every hero, also those in the pool, in prison and dead.")
get("Game", "battle", Ref("Battle"), "The battle being fought.")
get("Game", "rules", Ref("Rules", always=True), "The switches and limits of the engine.")
command("Game", "save", [("name", TEXT)],
        "Save the game under a name of letters, digits, spaces, - and _. A campaign adds its own ending to the name. "
        "Refused in a battle, when nobody is watching, or if the file cannot be written.")
query("Game", "kept", [("name", TEXT), ("missing", INT)], INT,
      "A number from the player's profile, which outlives the game, or `missing` if nothing was kept under the name.")
command("Game", "keep", [("name", TEXT), ("value", INT)],
        "Keep a number in the player's profile under a name of letters, digits, points and _.")
get("Game", "campaignFile", TEXT, "The file name of the campaign, nothing for a single scenario.")
get("Game", "campaignNumber", CAMPAIGN, "0 to 19 for a campaign of the game, 20 for any other, -1 for a single scenario.")
get("Game", "chapter", ROW, "The scenario's number within the campaign from 1, 0 for a single scenario.")
query("Game", "player", [("color", COLOR)], Ref("Player"), "The player of a color, 0 red to 7 pink.")
query("Game", "hero", [("id", HERO)], Ref("Hero"), "A hero by number.")
query("Game", "town", [("id", ID)], Ref("Town"), "A town by number.")
query("Game", "object", [("x", INT), ("y", INT), ("z", LAYER)], Ref("Object"),
      "What stands on a map square, nothing for bare ground.")
query("Game", "objects", [("kind", OBJECT)], List(Ref("Object")),
      "Every object of a kind, level by level and row by row. One under a hero or a boat counts.")
query("Game", "creature", [("id", CREATURE)], Ref("Creature"),
      "A creature, nothing if this game lacks it and for war machines.")
query("Game", "machine", [("id", CREATURE)], Ref("Creature"),
      "The Catapult, Ballista, First Aid Tent or Ammo Cart, by its number among the creatures.")
query("Game", "square", [("x", INT), ("y", INT), ("z", LAYER)], Ref("Square"), "A square of the map, nothing beyond its edge.")
get("Game", "generated", BOOL, "The map comes from the random map generator.")
get("Game", "sailable", BOOL, "The map has a shore with more water than a single square, so that boats have somewhere to go.")
get("Game", "victory", VICTORY, "The map's special victory condition: 0 an artifact, 1 creatures, 2 a resource, 3 a town "
    "upgrade, 4 the Grail, 5 a hero, 6 a town, 7 a band, 8 every dwelling, 9 every mine, 10 a delivery, -1 none.")
query("Game", "artifact", [("id", ITEM)], Ref("Artifact"), "An artifact, nothing if this game lacks it.")
query("Game", "factionName", [("faction", FACTION)], TEXT, "The name of a faction, 0 Castle to 8 Conflux.")
query("Game", "skill", [("id", SKILL)], Ref("Skill"), "A secondary skill.")
query("Game", "spell", [("id", SPELL)], Ref("Spell"), "A spell.")
query("Game", "creatureSpell", [("id", SPELL)], Ref("Spell"), "An effect that only creatures cause, 70 to 80.")
query("Game", "primaryName", [("stat", PRIMARY)], TEXT, "The name of a primary skill, 0 attack to 3 knowledge.")
query("Game", "phrase", [("row", PHRASE), ("values", List(TEXT))], TEXT,
      "A row of the game's general texts. The values take the places of its %s and %d in turn.")
query("Game", "cell", [("file", TEXT), ("row", ROW_OF_FILE), ("column", TEXT_COLUMN), ("values", List(TEXT, True))], TEXT,
      "A cell of a text table of the game or a mod, such as `znpc00.txt`. Rows and columns count from 0. Values take the "
      "places of its %s and %d in turn. Nothing if there is no such table or cell.")
query("Game", "wording", [("place", TEXT)], TEXT,
      "A text of the chosen translation by its place, such as `wnd.level_up_dlg.skip_hint`, or `dialogs.52` for a row of "
      "the texts of WoG's windows. Nothing if no file has it.")
query("Game", "crowd", [("count", INT)], TEXT, "How the game tells a number of creatures without counting: Pack (5-9).")
query("Game", "roll", [("low", INT), ("high", INT)], INT,
      "A number from the game's saved random stream, both ends included.")
# These tables are for a rule on Configuring, which comes again when a saved
# game is loaded.
command("Game", "setBiography", [("hero", HERO), ("text", TEXT)],
        "The story that a click on the portrait of a hero tells. Refused outside of Configuring.")
get("Game", "bandAhead", BOOL, "The fight that a handler of HeroFights is told about is against a band of the map.")
command("Game", "lead", [("hero", Ref("Hero")), ("level", INT), ("boost", INT), ("spells", List(SPELL))],
        "A likeness of a free hero leads the band in the coming fight, with the opening skills of the class and `boost` "
        "more of each, the first spell and these. The hero stays free. Refused without a band ahead.")
command("Game", "drawArtifact", [("quality", QUALITY)],
        "Draw from the game's pool, 1 treasure to 4 relic. Each artifact comes once until its class is used up, and "
        "a class without any gives way to the others. Nothing when the map bans them all.", result=ITEM)
command("Game", "gossip", [], "Draw a line of tavern talk.", result=TEXT)
command("Game", "setSale", [("divisor", INT)],
        "All creatures cost only one part of their gold from now on: 2 for half of it, 1 for the full price.")
query("Game", "ware", [("slot", INT)], ITEM,
      "The artifact that the merchants of all towns offer in a slot 0 to 6, -1 for an empty one.")
command("Game", "setWare", [("slot", INT), ("artifact", ITEM)], "Fill a slot of the towns' merchants, -1 empties it.")
# Saved numbers. Scripts use them through era/rules/api/state.luau, which
# gives each field a name, a scope and a type.
query("Game", "stored", [("name", TEXT), ("scope", SCOPE), ("owner", INT)], INT,
      "A saved number, zero if never written.")
command("Game", "store", [("name", TEXT), ("scope", SCOPE), ("owner", INT), ("value", INT)],
        "Save a number with the game. Refused only when the saved game is full.")
command("Game", "share", [("name", TEXT), ("way", SHARING), ("limit", INT), ("upgrade", INT)],
        "Say what becomes of a number of troops when stacks join and part: 0 they share the average, 1 it adds up and "
        "is divided, 2 it adds up and stays with the rest of a stack, 3 the first one counts. Refused if the field "
        "was declared in another way.")

# The engine carries these mechanics and leaves them off. A feature sets
# them in its definition, {"definitions": {"rules": {"tavernPreview": true}}}.
# Where the value depends on the scenario, a handler of `Configuring` assigns
# it. Values are not saved: every load starts from the definitions again.
entity("Rules", "", "The switches and limits of the engine for this scenario.")
# Players, heroes, skills
limit("townlessDays", 0, 127, 7, "How many days a player without a town stays in the game, 0 for any time.")
limit("heroes", 1, 8, 8, "Heroes a player may have on the map.")
limit("skills", 8, 28, 8, "Secondary skills a hero may learn. From 10 on the hero screen shows ten at once.")
limit("skillPages", 0, 4, 0, "Pages of secondary skills on the hero screen.")
limit("skillRanks", 3, 5, 3, "Ranks of a secondary skill. Above 3 needs a career system.")
limit("skillSpecialty", 0, 25, 5, "Percent that a specialty for a secondary skill adds to it with every level.")
limit("grailNecromancy", 0, 100, 20, "Percent that the Grail of a Necropolis adds to Necromancy.")
limit("orbPower", 0, 200, 50, "Percent that an orb of an element adds to the damage of its spells.")
limit("levelCap", 0, 74, 0, "Highest level of a hero, 0 for the scenario's own.")
switch("levelCapNotice", "The game tells only once that a hero has reached the highest level.")
limit("machines", 1, 1000000, 1, "How many of each war machine a hero may own. Above 1 the screens count them.")
limit("extraMachines", 0, 1000, 0, "Machines of one kind that an officer may add in a battle.")
limit("ballistaPrice", 0, 1000000, 0, "The gold for a Ballista, 0 for the game's own price.")
limit("cartPrice", 0, 1000000, 0, "The gold for an Ammo Cart, 0 for the game's own price.")
limit("tentPrice", 0, 1000000, 0, "The gold for a First Aid Tent, 0 for the game's own price.")
switch("eagleEye", "Heroes learn spells with Eagle Eye during a battle.", True)
limit("expertResistance", 0, 100, 20, "Percentage for Expert Resistance.")
# Morale, luck and speed
limit("goodMorale", 0, 24, 3, "Highest morale of a stack.")
limit("badMorale", 0, 12, 3, "Lowest morale of a stack, as a positive number.")
limit("goodLuck", 0, 24, 3, "Highest luck of a stack.")
limit("badLuck", 0, 12, 3, "Lowest luck of a stack, as a positive number.")
limit("moraleTop", 0, 24, 0, "Highest morale that counts against that die.")
limit("moraleRoll", 0, 100, 0, "The die for good morale, which strikes on a roll up to the morale. 0 for the game's own.")
limit("badMoraleRoll", 0, 100, 0, "The die for bad morale, 0 for the game's own.")
limit("badLuckRoll", 0, 100, 0, "The die for bad luck, which strikes on a roll up to the bad luck. 0 for none.")
limit("badLuckPenalty", 0, 100, 0, "Percent of the damage that a stroke of bad luck costs.")
switch("sharedLuck", "Troops without a hero can be lucky too, and one roll of luck holds for all that a blow strikes.")
switch("doubledBonus", "Luck and a critical hit double a blow with all its bonuses, not only its base.")
switch("hourglassSpares", "The Hourglass of the Evil Hour takes only good luck away.")
limit("armorFloor", 0, 100, 0, "The least percentage of damage that the Armorer skill lets through, 0 for the game's own.")
limit("leastStacks", 0, 1, 1, "How many stacks a hero has to keep, as well as a town that sends its hero out.")
# Screens and dialogs
switch("tavernPreview", "A click on a hero in the tavern opens the hero screen.")
switch("artifactInfo", "A right click on an artifact of the map describes it.")
switch("exchangeSets", "A right click in the exchange window puts a set of artifacts together or takes it apart.")
switch("spellBar", "Ten spells of the player's choice beside the battle field, with the keys 1 to 0.")
switch("spaceConfirms", "The space bar presses the OK button of a dialog, in the menus as well.")
switch("singleSlot", "An assembled artifact does not lock the places of its parts, and it cannot be taken apart.")
switch("mapLabels", "Holding a key on the adventure map names the objects in sight.")
switch("movementHint", "The line below the map tells what movement a hero has left.")
switch("artifactSkills", "The description of an artifact tells what it adds to the skills of its hero.")
switch("artifactParts", "The description of an artifact lists the other parts of its set.")
switch("wallpapers", "Every scenario draws its backgrounds anew.")
switch("classMedia", "Pictures of classes come from the class system.")
limit("levelWindows", 0, 255, 0, "From how many levels at once the player may skip the windows, 0 for never.")
limit("doubleClick", 0, 5000, 0, "Milliseconds in which a second click takes a skill in the level window.")
switch("levelSpace", "The space bar takes the marked skill in the level window.")
switch("attackDigits", "In a battle the keys 1, 2 and 3 choose between melee, shooting and the creature's spell.")
switch("bankGuardList", "The question before a creature bank names the guards.")
switch("bankPictures", "The question before a creature bank shows the guards.")
switch("lairPictures", "The question before a den shows the guards. An empty one asks nothing.")
switch("levelPortrait", "A click on the portrait in the level window opens the hero screen.")
switch("levelCtrl", "Ctrl with a click on a skill in the level window describes it.")
switch("levelFirst", "The first level that is taken without a window still shows it.")
# Economy and map
switch("mithril", "The game has an eighth resource, Mithril.")
switch("captureSites", "Mills, water wheels, mystical gardens and warehouses fly the flag of an owner, see `object:claim`.")
switch("upgradeLoops", "A hero may train a creature into one that a town trains back into it.", True)
switch("manyCapitols", "Every town of a player may have a capitol.")
switch("extensionHeroes", "The special heroes of the extension wait in the taverns of a standalone map.")
switch("coverOfDarkness", "The Cover of Darkness of a Necropolis hides the land around it.", True)
switch("rivalDoors", "The heroes of the computer cast Dimension Door.", True)
switch("cheats", "The game accepts cheat codes.", True)
limit("dwellingGoal", 0, 80, 0, "In a campaign: a kind of dwelling from 1 that wins the scenario only if the player owns them all himself.")
command("Rules", "general", [("profession", PROFESSION), ("female", BOOL), ("sprite", TEXT)],
        "Draw the heroes of a class with another .def file in battles. Refused without the file.")
command("Rules", "repaint", [("sprite", TEXT), ("frame", FRAME), ("picture", TEXT)],
        "Show a .pcx picture in place of a frame of a .def file for this scenario. Refused without the picture.")
query("Rules", "bred", [("faction", FACTION), ("dwelling", TOWN_DWELLING)], Ref("Creature"),
      "The creature that the towns of a faction breed in a dwelling 0 to 13, the upgraded ones from 7 on.")
command("Rules", "breed", [("faction", FACTION), ("dwelling", TOWN_DWELLING), ("creature", CREATURE)],
        "Let that dwelling breed another creature for this scenario. The creature belongs to the faction then.")
command("Rules", "randomTowns", [("factions", List(FACTION))],
        "During Configuring, narrow the choices for neutral random towns and unlinked random dwellings. "
        "If the list has no faction in common with the map, the map takes precedence.")
command("Rules", "stockDwelling", [("dwelling", DWELLING), ("name", TEXT), ("creature", CREATURE)],
        "During Configuring, set the name and recruits of this kind of outdoor dwelling before guards and growth.")
command("Rules", "stockSharedDwelling", [("dwelling", SHARED_DWELLING), ("name", TEXT), ("units", List(CREATURE))],
        "The name and one to four creatures for this kind of outdoor dwelling during Configuring.")
command("Rules", "nameProfession", [("profession", PROFESSION), ("name", TEXT)],
        "Set the display name for this hero class during Configuring, up to 19 characters.")
command("Rules", "nameFaction", [("faction", FACTION), ("name", TEXT)],
        "Set the display name for this faction during Configuring, up to 19 characters.")
command("Rules", "describeDwelling", [("faction", FACTION), ("dwelling", TOWN_DWELLING), ("name", TEXT), ("info", TEXT)],
        "Set the name and description of a dwelling during Configuring, up to 39 and 300 characters.")
query("Rules", "dwellingName", [("faction", FACTION), ("dwelling", TOWN_DWELLING)], TEXT,
      "The name of a town dwelling in this scenario.")
query("Rules", "dwellingText", [("faction", FACTION), ("dwelling", TOWN_DWELLING)], TEXT,
      "The description of a town dwelling in this scenario.")
# How a hero begins, by number. The heroes have no handles yet.
command("Rules", "initialPrimary", [("profession", PROFESSION), ("attack", INT), ("defense", INT),
                                    ("power", INT), ("knowledge", INT)],
        "Starting primary skills for this class, each 0 to 127. Map settings take precedence.")
command("Rules", "openProfession", [("hero", HERO), ("profession", PROFESSION), ("female", BOOL)],
        "Default class and sex of a hero during Configuring. The map can override the sex.")
command("Rules", "openName", [("hero", HERO), ("name", TEXT)],
        "The default name for a hero, up to 12 characters. A name given on the map takes precedence.")
command("Rules", "openPortrait", [("hero", HERO), ("small", TEXT), ("large", TEXT)],
        "The default .pcx files for a hero, 48 by 32 and 58 by 64 pixels. Refused without the files.")
command("Rules", "openSkills", [("hero", HERO), ("first", SKILL), ("firstRank", MASTERY), ("second", SKILL),
                                ("secondRank", MASTERY)],
        "The two secondary skills with their ranks 1 to 3, -1 and 0 for none.")
command("Rules", "openBook", [("hero", HERO), ("book", BOOL), ("spell", SPELL)],
        "Whether the hero begins with a spell book, and the spell in it. -1 leaves the spell as it is.")
command("Rules", "clearStartingSpell", [("hero", HERO)],
        "Remove the spell this hero normally knows at the start. The choice of spell book is independent.")
command("Rules", "openTroops", [("hero", HERO), ("place", INT), ("creature", CREATURE), ("low", INT), ("high", INT)],
        "The troops in a place 1 to 3 and how many there may be. The second one can hold a war machine.")
command("Rules", "admit", [("hero", HERO)], "The taverns may offer a hero who belongs to another edition or to a campaign.")
command("Rules", "describeSpecialty", [("kind", SPECIALTY), ("subject", ABOUT_SPECIALTY), ("text", TEXT)],
        "What the hero screen says about a specialty, see `hero.specialty`. With a subject of -1 it holds for all of the kind.")
query("Rules", "buildingText", [("faction", FACTION), ("building", BUILDING)], TEXT,
      "What the game says about a building that only this faction has, 17 to 27.")
command("Rules", "setBuildingText", [("faction", FACTION), ("building", BUILDING), ("text", TEXT)], "Write another text for it.")
command("Rules", "readSpells", [("file", TEXT), ("classes", BOOL), ("last", SPELL)],
        "Take the names and descriptions of the spells up to a number from a table with the columns of sptraits.txt: "
        "one of Advanced Classes, or one of the ERA scripts. Refused without the file.")
command("Rules", "readRumours", [("file", TEXT)], "Take the talk in the taverns from a table of Advanced Classes.")
command("Rules", "addSet", [("artifact", ITEM), ("parts", List(ITEM))],
        "These artifacts can be joined into another one. Refused if they do not fit on a body, if one belongs to "
        "another set, and after four new sets.")
command("Rules", "setLine", [("faction", FACTION), ("tier", INT), ("basic", CREATURE), ("upgraded", CREATURE)],
        "The towns of a faction breed other creatures in a tier 1 to 7, which stay with their own faction. Refused outside "
        "of Configuring.")
command("Rules", "slowCastle", [("faction", FACTION), ("tier", INT), ("less", INT)],
        "A castle adds so many fewer to the weekly growth of a tier. Refused outside of Configuring.")
command("Rules", "speed", [("creature", CREATURE), ("hexes", INT)], "Give a creature another speed for this scenario.")
command("Rules", "trait", [("creature", CREATURE), ("trait", TRAIT), ("on", BOOL)],
        "Give a creature a trait of the catalog or take it away for this scenario.")
command("Rules", "skillPower", [("skill", SKILL), ("rank", MASTERY), ("amount", INT)],
        "What a rank 1 to 5 of a secondary skill gives for this scenario, in hundredths: 2500 is 25 percent, or 25 points, "
        "gold or squares.")
command("Rules", "specialty", [("hero", HERO), ("kind", SPECIALTY), ("subject", ABOUT_SPECIALTY), ("other", CREATURE),
                               ("into", CREATURE), ("attack", INT), ("defense", INT), ("damage", INT)],
        "Give the hero of a number another specialty for this scenario, as `Hero.specialize` does for good. Kind -1 is none, "
        "4 gives the creature `subject` fixed bonuses of -20 to 50, for which other kinds have 0. Refused for what this "
        "game lacks and for a hero who got one for good.")
command("Rules", "specialtyText", [("hero", HERO), ("title", TEXT), ("text", TEXT)],
        "Describe the specialty of a hero for this scenario. An empty text keeps the old one. Refused as in `specialty`.")
command("Rules", "specialtyPicture", [("hero", HERO), ("frame", SPECIALTY_PICTURE)],
        "Show another frame of un44.def for the specialty of a hero, -1 for the game's own.")
command("Rules", "aura", [("creature", CREATURE), ("kind", TEXT), ("amount", INT)],
        "Let a kind of creature lift the `morale` or `luck` of its own side, or sap the `enemyMorale` or `enemyLuck`, "
        "by 0 to 5. Refused for a creature this game lacks.")
# Computer players
limit("searchDistance", 0, 65535, 32000, "How far the computer looks for its next goal.")
# Repairs of the game's own oversights
switch("combinedArtifacts", "Artifacts combine on maps of the older editions as well.")
switch("swapBounds", "Clicks beside the exchange window do nothing.")
switch("tacticsPhase", "The hero with more Tactics arranges the troops before a battle.", True)
switch("skipTactics", "The tactics phase begins without its message.")
limit("primaryTop", 99, 249, 99, "The highest primary skill that counts.")
switch("attackButton", "The battle window has a button that changes the kind of attack.")
switch("mapPictures", "Mods can give a hero and a town on the map other pictures, and rivers and roads lie over patches of ground.")
switch("mapHints", "With Alt held the line below the map tells of the way, and a resource shows its income there.")
switch("resourceBar", "The resource bar separates the thousands, and the kingdom overview shows Mithril.")
switch("artifactPicker", "The middle mouse button on a place of a hero shows what fits there.")
switch("backpackArrows", "Both arrows of the backpack answer a click even if it is empty.")
switch("shortMessages", "No message for creatures that join for free, and the same question at every guarded mine.")
switch("engineRepairs", "Mistakes of the game itself are corrected, see `engineRepairs` in era_repairs.h for the list.")
switch("battleRepairs", "Mistakes of the game in battle are corrected. Every volley and every shot at a wall needs ammunition, a "
       "stack that falls while it strikes does nothing more, a blow that is held off wakes nobody, clones give no "
       "life to a Vampire Lord, and an Enchanter looks at every stack for a target.")
switch("originalRepairs", "Mistakes that the original ERA and WoG still have are corrected where the engine makes them, see "
       "`originalRepairs` in era_repairs.h for the list and era/FIXES.md for all others.")
switch("buildingHints", "Marks beside the list of towns show which can still build.")
switch("multiplayerCheats", "Hot seat games accept cheat codes as well.")
limit("combatSpeed", 0, 9, 0, "Highest speed setting of battles, 0 for no limit.")
limit("replaySpeed", 0, 4, 0, "Slowest hero speed at which the moves of the others are shown, 0 for the game's own.")

query("Game", "note", [("text", TEXT)], BOOL, "Write a line to era.log, to see what a rule does.")

entity("Player", "playerData", "A color in the scenario.")
get("Player", "color", COLOR, "0 red to 7 pink.")
get("Player", "name", TEXT, "The player's name.")
get("Player", "colorName", TEXT, "The name of the color.")
get("Player", "banner", TEXT, "What the game writes on this player's property, such as `Owned by the Red Player`.")
get("Player", "vacant", BOOL, "Nobody plays this color and nothing on the map is theirs. A rule can bring it into the game.")
command("Player", "enter", [("days", DEADLINE), ("ally", Ref("Player", optional=True))],
        "Bring a vacant color into the game as a computer player without a stock, on the team of an ally or on one of "
        "its own. It may last some days without a town, or with -1 the seven days that the game gives everybody. Refused "
        "if the color is not vacant.")
var("Player", "deadline", DEADLINE, "How many days the player can still last without a town. At -1 the game has not begun to count and gives a week.")
get("Player", "human", BOOL, "Played by a person.")
get("Player", "present", BOOL, "A person plays this color at this computer.")
get("Player", "alive", BOOL, "Still in the game.")
get("Player", "team", TEAM, "Players of one team are allies.")
get("Player", "towns", List(Ref("Town")), "The towns of this player.")
get("Player", "selected", Ref("Hero"), "The hero whom the player moves.")
get("Player", "heroes", List(Ref("Hero")), "The heroes of this player on the map.")
get("Player", "allHeroes", List(Ref("Hero")), "Every hero of this player by number, also those inside a town.")
get("Player", "tavern", List(Ref("Hero")), "The heroes in the taverns of this player.")
query("Player", "worth", [("resource", RESOURCE)], INT,
      "What 10000 of a resource are worth to the computer, in its own measure.")
query("Player", "resource", [("id", RESOURCE)], INT, "The stock of one resource.")
query("Player", "income", [("resource", RESOURCE)], INT,
      "What towns, mines, heroes and artifacts bring of a resource on an ordinary day.")
query("Player", "sees", [("square", Ref("Square"))], BOOL, "Whether the player has explored a square.")
command("Player", "shroud", [("center", Ref("Square")), ("radius", INT)],
        "Hide the land around a square from every other team. Any radius will do, a large one hides the whole layer.")
query("Player", "allied", [("other", Ref("Player"))], BOOL, "On the same team.")
query("Player", "passage", [("color", KEY_COLOR)], BOOL,
      "Whether the player visited the Keymaster's Tent of a color, the subtype of a border guard.")
command("Player", "give", [("resource", RESOURCE), ("amount", INT)],
        "Add to a resource. Refused if the stock would pass the engine's limit.")
command("Player", "take", [("resource", RESOURCE), ("amount", INT)],
        "Take from a resource. Refused if the player has less.")
command("Player", "reveal", [("center", Ref("Square")), ("radius", INT)],
        "Show the land around a square to the player and the allies. Any radius will do, a large one shows the whole layer.")

# What a person sees outside the own turn, such as a hero who learns from a
# defense. During the own turn the dialogs of `ui` do the same.
command("Player", "message", [("text", TEXT), ("pictures", PICTURES)],
        "Show this person a message and wait for OK. False when nobody plays the color at this computer.")
command("Player", "ask", [("text", TEXT), ("pictures", PICTURES)],
        "Ask this person a yes or no question. False also when nobody can answer.")
command("Player", "choose", [("text", TEXT), ("pictures", PICTURES)],
        "Let this person choose one of two pictures, 1 or 2. Nothing when nobody answers.", result=ANSWER)

command("Player", "window", [("width", INT), ("height", INT)],
        "Open a window of your own for this person, as `ui:window` does during the own turn. Nothing when nobody plays "
        "the color at this computer.", result=Ref("Window"))

entity("Town", "town", "A town on the map.")
get("Town", "id", ID, "The town's number.")
get("Town", "name", TEXT, "Its name.")
get("Town", "faction", FACTION, "0 Castle to 8 Conflux.")
get("Town", "owner", Ref("Player"), "Nothing for a neutral town.")
get("Town", "hall", HALL, "1 village hall to 4 capitol, 0 without one. Such a town can build nothing but a village hall.")
get("Town", "fort", FORT, "0 none to 3 castle.")
get("Town", "visitor", Ref("Hero"), "The hero at the gate.")
get("Town", "garrison", Ref("Hero"), "The hero inside.")
get("Town", "x", INT, "Column of the entrance.")
get("Town", "y", INT, "Row of the entrance.")
get("Town", "z", LAYER, "0 on the surface, 1 underground.")
get("Town", "goal", BOOL, "The map's victory condition depends on this town, or may depend on any town.")
get("Town", "square", Ref("Square", always=True), "The entrance.")
get("Town", "named", BOOL, "A condition of victory or defeat names this very town.")
get("Town", "decisive", BOOL, "Losing or taking this very town ends the scenario.")
command("Town", "capture", [("player", Ref("Player"))], "Take the town for a player as in a conquest. Its troops are gone.")
command("Town", "station", [("hero", Ref("Hero"))],
        "Put a hero from the pool at the gate, in the service of the town's owner. Refused if somebody stands there "
        "or the owner has too many heroes.")
command("Town", "transfer", [("player", Ref("Player", optional=True))],
        "Hand the town over with its troops, the hero inside and the visitor, or to nobody, which dismisses both "
        "heroes. Refused if the player has no room.")
command("Town", "abandon", [],
        "The owner gives the town up. The visitor stays at the gate and a hero inside goes there. Refused if he cannot, "
        "because somebody stands there or the owner has too many heroes.")
var("Town", "look", TOWN_LOOK, "How damaged it looks on the map: 0 not at all, 1 to 3 more and more, 4 a haunted house.")
var("Town", "closed", BOOL, "Nobody gets through the gate.")
get("Town", "army", Ref("Army", always=True), "The troops stationed there without a hero.")
get("Town", "threatened", BOOL, "The computer sees an enemy hero who could attack the town.")
command("Town", "hireHero", [("hero", Ref("Hero")), ("gold", INT)],
        "The owner hires a hero of the tavern for an amount of gold. Refused without the gold, a tavern, an empty gate "
        "or a free place among the owner's heroes.")
query("Town", "room", [("creature", CREATURE)], INT,
      "How many of a creature fit into the garrison. Untrained stacks of one kind join to make room.")
query("Town", "quarters", [("stacks", INT)], BOOL,
      "Whether that many new kinds of troops fit into the garrison, after untrained stacks of one kind have joined.")
command("Town", "hire", [("dwelling", TOWN_DWELLING), ("count", INT)],
        "The owner buys recruits of a dwelling 0 to 13 into the garrison. Refused without enough of them, room or resources.")
query("Town", "built", [("building", BUILDING)], BOOL, "Whether a building stands.")
query("Town", "has", [("building", BUILDING)], BOOL,
      "Whether the town has the use of a building, also as a part of a larger one. A castle has a citadel, and "
      "a horde building the dwelling it stands on.")
query("Town", "title", [("building", BUILDING)], TEXT, "What this town calls a building.")
query("Town", "explain", [("building", BUILDING)], TEXT, "What a right click on a building says.")
query("Town", "allowed", [("building", BUILDING)], BOOL, "Whether the map lets the town have a building.")
query("Town", "possible", [("building", BUILDING)], BOOL,
      "Whether the town can build it some day: the map allows it and all that it requires.")
query("Town", "ready", [("building", BUILDING)], BOOL,
      "Whether the town could build it today if its owner had the price.")
query("Town", "price", [("building", BUILDING), ("resource", RESOURCE)], INT, "What a building costs in one resource.")
command("Town", "buy", [("building", BUILDING)],
        "The owner on the move pays for a building, as in the hall. Refused if the town is not ready for it or the owner "
        "lacks the price.")
command("Town", "become", [("faction", FACTION)],
        "Turn it into a town of another faction. It keeps what the new builders know, its bans and its troops, and "
        "draws the spells of its guild anew. A town screen that is open shows the change the next time.")
command("Town", "forbid", [("building", BUILDING)],
        "Take a building from the town's plans. Refused if it stands or was forbidden before.")
command("Town", "build", [("building", BUILDING), ("shown", BOOL)],
        "Put up a building at once, for free and without what it requires. With `shown` a person in the town screen sees "
        "it rise. Refused if it stands or the faction "
        "has none, and for a second capitol or a shipyard without water.")
command("Town", "permit", [("building", BUILDING)],
        "Let the town have a building that the map forbids. Refused if its faction has none.")
query("Town", "scrolls", [("level", INT)], INT,
      "How many scrolls lie on a floor 1 to 5 of the mage guild, 0 if the floor does not stand.")
query("Town", "scroll", [("level", INT), ("place", INT)], SPELL,
      "The spell of a scroll by its floor and its place from 1, also before the floor stands. The last place of a floor, "
      "7 less its number, holds what a Library would show. -1 for none.")
command("Town", "setScroll", [("level", INT), ("place", INT), ("spell", SPELL)],
        "Exchange a scroll for another spell of the same level.")
command("Town", "withhold", [("level", INT), ("place", INT), ("on", BOOL)],
        "Keep a scroll from every hero until it is released again.")
query("Town", "withheld", [("level", INT), ("place", INT)], BOOL, "Whether a rule withholds the scroll.")
query("Town", "suits", [("spell", SPELL)], BOOL,
      "Whether the guild can get the spell: the faction knows it, and neither the map nor an option forbids it there.")
query("Town", "demands", [("spell", SPELL)], BOOL, "Whether the map wants the spell in this guild. Known on the first day.")
command("Town", "drawSpells", [], "Fill all floors of the guild with new scrolls, as at the start of a map.")
command("Town", "instruct", [], "The heroes in the town learn what the guild teaches them.")
command("Town", "layGround", [("kind", OBJECT)],
        "Lay magical ground around the gate. Sieges and battles near the town are fought on it.")
command("Town", "demolish", [("building", BUILDING)],
        "Take a building away. The one it was built over stands again, and recruits leave a dwelling.")
get("Town", "income", INT, "The gold it brings in a day.")
# A town has 14 dwellings: 0 to 6 by tier, 7 to 13 the upgraded ones.
query("Town", "unit", [("dwelling", TOWN_DWELLING)], CREATURE, "The creature of a dwelling 0 to 13, -1 if this game lacks it.")
query("Town", "recruits", [("dwelling", TOWN_DWELLING)], INT, "How many wait for hire in a dwelling 0 to 13.")
command("Town", "setRecruits", [("dwelling", TOWN_DWELLING), ("count", INT)], "Change how many wait. Refused above 32767.")
query("Town", "growth", [("dwelling", TOWN_DWELLING)], INT, "How many a dwelling breeds in a week, 0 if it does not stand.")
var("Town", "vortex", BOOL, "The Mana Vortex is charged. It is once a week.")
query("Town", "training", [("creature", CREATURE)], Ref("Creature"),
      "What the town trains a creature into today, nothing if it cannot.")
var("Town", "busy", BOOL, "It has built today and takes no other order. A rule that assigns false allows one more.")
command("Town", "rename", [("name", TEXT)],
        "Give the town another name of 1 to 63 characters. Refused for a blank name or one with a percent sign.")
var("Town", "row", ROW, "Its row in the owner's list on the adventure map, from 1. Assignment moves it there, "
    "the others keep their order. 0 for a neutral town.")

# A hero who exists for one battle only, such as the leader of a band, has a
# handle of its own until HeroFought, and the number of the hero it is like.
entity("Hero", "hero", "A hero.")
get("Hero", "id", HERO, "The hero's number.")
get("Hero", "name", TEXT, "The hero's name.")
get("Hero", "owner", Ref("Player"), "Nothing for a prisoner or a hero in the pool.")
get("Hero", "level", INT, "Experience level.")
get("Hero", "experience", INT, "Experience points.")
get("Hero", "profession", PROFESSION, "The hero class, 0 knight to 17 elementalist.")
get("Hero", "title", TEXT, "The name of the class, as the screens show it.")
var("Hero", "mana", INT, "Spell points. Assignment accepts 0 to 32767.")
get("Hero", "maxMana", INT, "The spell points a rested hero has. A hero may hold more.")
get("Hero", "nightMana", INT, "The spell points that a night outside a Mage Guild brings back.")
get("Hero", "dailyMovement", INT, "Movement points of a whole day.")
get("Hero", "lastStep", INT, "The movement that the last step on the map cost.")
get("Hero", "cursedGround", BOOL, "Stands on Cursed Ground.")
var("Hero", "movement", INT, "Movement points left today. Assignment accepts 0 upward.")
var("Hero", "moraleBonus", INT, "Morale from events that lasts until the next battle, -128 to 127.")
get("Hero", "luck", INT, "The luck that the hero gives to the troops, with skill, artifacts and all bonuses and without a limit.")
var("Hero", "luckBonus", INT, "Luck from events that lasts until the next battle, -128 to 127.")
var("Hero", "book", BOOL, "Carries a spell book. The learned spells stay with the hero.")
query("Hero", "rawPrimary", [("stat", PRIMARY)], INT,
      "A primary skill as the game keeps it, artifacts included, without the limits that `primary` applies.")
get("Hero", "levelStep", INT, "Experience between this level and the next.")
get("Hero", "experienceWorth", INT, "What 10000 points of experience are worth to the computer, in its own measure.")
get("Hero", "experienceRoom", INT, "Experience the hero can still gain before the level limit of the map.")
query("Hero", "experienceFrom", [("amount", INT)], INT, "What the hero gains from a lesson of so many points, with Learning.")
query("Hero", "spellWorth", [("spell", SPELL)], INT, "What learning a spell is worth to a computer's hero, 0 for one it cannot use.")
query("Hero", "primary", [("stat", PRIMARY)], INT, "Attack 0, defense 1, power 2, knowledge 3, with all bonuses.")
get("Hero", "unused", BOOL, "A hero of the extensions that this map neither places nor names.")
query("Hero", "recruitable", [("player", Ref("Player"))], BOOL, "Whether the taverns of a player may offer the hero now.")
get("Hero", "idle", BOOL, "The map allows the hero, who has not served anybody yet and waits in no tavern.")
command("Hero", "enlist", [("player", Ref("Player")), ("square", Ref("Square"))],
        "Put a hero who serves nobody on clear land in the service of a player, with the troops the hero has and a "
        "day's movement. Refused for a hero in a tavern or without room for another one.")
command("Hero", "rest", [], "Give the hero the movement of a whole day, with the troops and artifacts of now.")
command("Hero", "renew", [], "Let somebody new of level 1 take the place of a hero who serves nobody, with new troops and "
        "without skills, spells or war machines. What rules kept for the hero is forgotten.")
command("Hero", "specialize", [("kind", SPECIALTY), ("subject", ABOUT_SPECIALTY), ("other", CREATURE), ("into", CREATURE)],
        "Give the hero another specialty for good, with the kinds and subjects of `specialty`. Kind 6 lets the creatures "
        "`subject` and `other` train `into` a third one, otherwise these two are -1. `HeroText` puts it into words. "
        "Refused for what this game lacks.")
command("Hero", "offer", [("player", Ref("Player"))], "Leave an unused hero to the taverns of this player alone.")
get("Hero", "decisive", BOOL, "Losing or beating this very hero ends the scenario.")
get("Hero", "guest", BOOL, "Leads one side of a single battle and is gone after it, such as the leader of a band.")
get("Hero", "standsFor", Ref("Hero"), "The hero of the map for whom a guest leads the army, see `appoint`. Nothing for others.")
command("Hero", "appoint", [("name", TEXT), ("likeness", Ref("Hero")), ("profession", PROFESSION), ("level", INT), ("female", BOOL)],
        "Let a stranger with the portrait of another hero lead the hero's army in the fight ahead: a guest of a class and "
        "a level with a spell book and a Catapult, whom other commands give skills, spells and mana. The hero stays on "
        "the map and earns nothing. Only a handler of `Engaging` can do that, for an attacker with the own army.",
        result=Ref("Hero"))
get("Hero", "captive", BOOL, "Waits in a prison on the map.")
get("Hero", "available", BOOL, "May appear in a tavern.")
get("Hero", "authored", BOOL, "The map's author chose the secondary skills.")
get("Hero", "specialty", SPECIALTY, "The kind of specialty: 0 a skill, 1, 4 and 6 a creature, 2 a resource, "
    "3 a spell, 5 speed, 7 dragons, 8 one of WoG's own: 1 darkness, 2 the building of towns.")
get("Hero", "specialtySubject", OWN_SPECIALTY, "The skill, creature, resource or spell of the specialty.")
get("Hero", "specialtyTitle", TEXT, "What the hero screen calls the specialty.")
get("Hero", "specialtyText", TEXT, "What a click on the specialty explains.")
get("Hero", "army", Ref("Army", always=True), "The hero's troops.")
query("Hero", "machines", [("creature", CREATURE)], INT, "How many of a war machine the hero brings, by its creature.")
command("Hero", "setMachines", [("creature", CREATURE), ("count", INT)],
        "Set the number of Ballistas, Ammo Carts or First Aid Tents, 0 to lose them. "
        "No more than `game.rules.machines`.")
query("Hero", "wears", [("artifact", ITEM)], BOOL, "Whether the hero wears an artifact.")
query("Hero", "canWear", [("artifact", ITEM)], BOOL, "Whether the hero has a free place for an artifact and may use it.")
get("Hero", "bargain", INT, "How many percent the hero saves in the prices of teachers and merchants on the map.")
query("Hero", "afflicted", [("kind", FATE)], BOOL, "Whether a timed blessing or curse lies on the hero.")
get("Hero", "sight", INT, "How many squares the hero sees around.")
query("Hero", "sees", [("object", Ref("Object"))], BOOL, "Whether something lies within the hero's sight.")
query("Hero", "identifies", [("object", Ref("Object"))], BOOL, "Whether the hero's Visions tell all about it.")
command("Hero", "setSkill", [("id", SKILL), ("rank", MASTERY), ("beyond", BOOL)],
        "Set the rank of a secondary skill, 0 to forget it. Refused if no place is free. With `beyond` the hero learns it "
        "all the same, and the hero screen has no place to show it.")
command("Hero", "equip", [("artifact", ITEM), ("assemble", BOOL)],
        "Give an artifact, worn if its place is free. Refused if the pack is full. With `assemble` it can complete a "
        "combination, as one that a hero picks up.")
command("Hero", "giveScroll", [("spell", SPELL)],
        "Give a scroll with a spell, worn if a place is free. Refused if the pack is full.")
get("Hero", "worn", List(Ref("Piece")), "The artifacts the hero wears, by their places on the body.")
get("Hero", "outfit", List(ITEM), "The numbers of the artifacts that `worn` lists, for a rule that needs them all.")
get("Hero", "pack", List(Ref("Piece")), "The artifacts in the backpack, from the first to the last.")
get("Hero", "packRoom", INT, "Free places in the backpack.")
command("Hero", "stow", [("artifact", ITEM)], "Put an artifact into the backpack. Refused if it is full.")
var("Hero", "disguise", MASTERY, "The rank of the spell Disguise that hides the hero's troops from the other players today, 0 to 3, -1 without it.")
get("Hero", "concealed", INT,
    "For how many more days the other teams do not see the hero on the map, today included.")
command("Hero", "conceal", [("days", INT)],
        "Hide the hero from the other teams for so many days, today included. 0 ends it.")
command("Hero", "afflict", [("kind", FATE), ("value", INT), ("days", INT), ("more", BOOL)],
        "Lay one of the 65 timed blessings and curses on the hero. A second one of a kind renews the first, or adds to it "
        "with `more`.")
query("Hero", "base", [("stat", PRIMARY)], INT, "A primary skill without worn artifacts.")
query("Hero", "primaryRoom", [("stat", PRIMARY)], INT, "How much a primary skill can still rise.")
command("Hero", "setPrimary", [("stat", PRIMARY), ("value", INT)], "Set a primary skill without the help of artifacts, 0 to 127.")
command("Hero", "improve", [("stat", PRIMARY), ("amount", INT)],
        "Raise a primary skill for good, or lower it with a negative amount. Refused beyond the limits of the game.")
command("Hero", "adjust", [("stat", PRIMARY), ("amount", INT)],
        "Add to a primary skill what something that the hero wears gives, or take it off again with a negative amount. "
        "The skill can fall below the least that counts, so that the way back leads to the same number.")
query("Hero", "skill", [("id", SKILL)], MASTERY, "Learned rank of a secondary skill, 0 for none to 3 expert.")
get("Hero", "necromancy", INT, "Percent of the fallen that rise for the hero, with all bonuses.")
get("Hero", "freeSkills", INT, "How many more secondary skills the hero can learn.")
query("Hero", "rank", [("id", SKILL)], MASTERY,
      "Effective rank of a secondary skill. Rules can raise an expert to 4 and 5.")
get("Hero", "ranks", List(MASTERY), "The effective ranks of all secondary skills by number, see `rank`. The first is skill 0.")
query("Hero", "equipped", [("artifact", ITEM)], INT,
      "How many copies of an artifact the hero wears. An assembled one hides its parts.")
query("Hero", "mayLearn", [("id", SKILL)], BOOL,
      "Whether a new level may offer a secondary skill: a better rank, or a new skill that the map allows and that the "
      "hero has a place for. Of the joined machine skills only one.")
get("Hero", "bareSkills", List(MASTERY), "The learned ranks of all secondary skills by number, without the help of worn "
    "artifacts. The first is skill 0.")
command("Hero", "retrain", [("skill", SKILL), ("into", SKILL)],
        "Trade a learned secondary skill for one that the hero lacks, at the same rank and apart from the help of worn "
        "artifacts. The joined machine skills go together. Refused if that is not so.")
command("Hero", "hasten", [("points", INT), ("days", INT)],
        "More movement on each of the next mornings. Several gifts add up. Refused when too many effects are at work.")
get("Hero", "haste", INT, "The movement points that the gifts of `hasten` add this morning.")
query("Hero", "packed", [("artifact", ITEM)], INT, "How many copies of an artifact lie in the backpack.")
query("Hero", "canCast", [("spell", SPELL)], BOOL, "Has a spell in the book or from an item.")
query("Hero", "mastery", [("spell", SPELL)], MASTERY, "How well the hero casts a spell here, 0 to 3 expert.")
query("Hero", "spellCost", [("spell", SPELL)], INT, "The spell points a spell takes on the map.")
query("Hero", "summons", [("spell", SPELL)], TROOPS,
      "What an elemental spell of this hero calls: the creature and how many.")
query("Hero", "knows", [("spell", SPELL)], BOOL, "Has learned a spell. Spells an item lends do not count.")
command("Hero", "forget", [("spell", SPELL)], "Strike a spell from the book. Refused if the hero does not know it.")
command("Hero", "lend", [("spell", SPELL)],
        "Let the hero cast a spell until the battle is over. Only a handler of `HeroFights` can do that.")
command("Hero", "cast", [("spell", SPELL)],
        "Cast a spell of the adventure map for free, as well as the hero knows it. A person chooses its target. "
        "The computer can only fly and walk on water.")
command("Hero", "teach", [("spell", SPELL)], "Write a spell into the book for good. Refused if the hero knows it.")
get("Hero", "x", INT, "Column on the map.")
get("Hero", "y", INT, "Row on the map.")
get("Hero", "z", LAYER, "0 on the surface, 1 underground.")
get("Hero", "square", Ref("Square"), "Where the hero stands, or stood last. Nothing for one who was never on the map.")
command("Hero", "addExperience", [("amount", INT), ("tellCap", BOOL)],
        "Award experience. Level-ups follow as usual. With `tellCap` a person learns why a hero cannot rise further.")
get("Hero", "sailing", BOOL, "Aboard a boat.")
command("Hero", "townPortal", [("town", Ref("Town", optional=True))],
        "Travel to an own or allied town as with expert Town Portal, without its price. "
        "A person chooses the town unless one is given. False if nobody travelled.")
command("Hero", "offerTroops", [("creature", CREATURE), ("count", INT)],
        "Creatures ask to join. A person makes room for them in a dialog, the computer decides itself.")
command("Hero", "winOver", [("army", Ref("Army")), ("counts", List(INT)), ("text", TEXT)],
        "Let a part of another army come over, as many of each of its seven places as `counts` tells. A person makes room "
        "in a window with the text above it and can leave some behind. Refused if nobody would stay, and for a computer "
        "without room.")
command("Hero", "teleport", [("square", Ref("Square"))],
        "Put the hero on another square, as a spell does. Refused if nobody can stand there.")
query("Hero", "distance", [("square", Ref("Square"))], INT,
      "The movement it takes to reach an explored square, nothing when no way leads there.")
command("Hero", "show", [], "Open the hero screen for as long as the right button is down.")
command("Hero", "open", [("page", TEXT)],
        "Open a panel of the engine about the hero: `screen` for the whole hero screen without its orders.")
command("Hero", "select", [], "Make this the hero whom the player moves. Refused for a hero of another player.")
command("Hero", "dismiss", [], "Send the hero away for good. Refused for a prisoner or a free hero, and for the one selected.")
command("Hero", "patrol", [("radius", PATROL)],
        "Keep a hero of the computer within so many squares of where the hero stands, or let the hero go anywhere with -1.")
query("Hero", "blessed", [("object", OBJECT)], BOOL,
      "Whether the hero still carries the effect of a visit to a kind of map object, such as the Stables "
      "until the week ends or a Magic Well until the day ends.")
get("Hero", "skillOrder", List(SKILL),
    "The secondary skills as the hero screen shows them. Joined skills count once.")
command("Hero", "arrangeSkills", [("skills", List(SKILL))],
        "Show the secondary skills in another order. Names each skill of `skillOrder` once. The game remembers ten places.")
get("Hero", "trains", BOOL, "A click on the experience icon of the hero screen offers training.")
command("Hero", "showSkill", [("skill", SKILL)],
        "Let one of the skills that a feature joins stand for all of them on the hero screen. Refused if the hero has "
        "not learned them.")
command("Hero", "rename", [("name", TEXT)],
        "Give the hero another name of 1 to 12 characters. Refused for a blank name or one with a percent sign.")
var("Hero", "row", ROW, "The row in the owner's list on the adventure map, from 1. Assignment moves the hero there, "
    "the others keep their order. 0 for a hero who is not in the list.")
get("Hero", "female", BOOL, "A woman.")
get("Hero", "portrait", TEXT, "The file of the large picture of the hero, 58 by 64 pixels.")
command("Hero", "portray", [("small", TEXT), ("large", TEXT)],
        "Show the hero with two other .pcx pictures for as long as the scenario runs. Refused without the files.")
command("Hero", "meet", [("object", Ref("Object"))],
        "Deal with an object as if the hero had stepped on it, such as a band beside the way. The handler waits for all "
        "that comes of it. The hero may serve nobody afterwards. Refused outside the turn of his player.")
command("Hero", "fight", [("creature", CREATURE), ("count", INT)],
        "Fight a band where the hero stands, also from the town screen. The handler waits for the battle. "
        "True if the hero won and still serves the same player.")

entity("Piece", "hero", "An artifact that a hero wears or carries. It names a place, not the artifact.")
get("Piece", "artifact", ITEM, "The artifact there, -1 once the place is empty.")
get("Piece", "spell", SPELL, "The spell of a scroll, -1 for other artifacts.")
get("Piece", "name", TEXT, "What the game calls it, with the spell of a scroll.")
get("Piece", "description", TEXT, "What a right click on it explains.")
get("Piece", "worn", BOOL, "On the body, not in the backpack.")
get("Piece", "place", PLACE, "Its place on the body, 1 to 19, or in the backpack, 1 to 64. War machines and the spell book have 14 to 18.")
command("Piece", "remove", [], "Take it from the hero. Refused if the place is empty.")
command("Piece", "stow", [], "Take it off into the backpack. Refused for a full one, the spell book and war machines.")
command("Piece", "wear", [("place", PLACE)],
        "Take it out of the backpack and wear it. What lay in that place goes into the backpack. Refused if it does "
        "not fit.")
command("Piece", "become", [("artifact", ITEM)],
        "Another artifact takes its place on the body. Refused if it does not fit there, if this game has only one of "
        "it and that is spoken for, and in the backpack.")
command("Piece", "pass", [("hero", Ref("Hero"))],
        "Hand it to a hero of the same player or of the pool, who wears it if a place is free. Refused for a full "
        "backpack and the spell book.")

entity("Object", "NewmapCell", "Something on the adventure map, named by its square.")
get("Object", "kind", OBJECT, "The kind of object, see the catalog. A hero or a boat hides what it stands on.")
get("Object", "site", OBJECT, "The kind beneath a hero or a boat, otherwise the same as `kind`.")
get("Object", "subtype", ABOUT_OBJECT, "Which one of that kind.")
get("Object", "x", INT, "Column on the map.")
get("Object", "y", INT, "Row on the map.")
get("Object", "z", LAYER, "0 on the surface, 1 underground.")
command("Object", "markKnown", [("player", Ref("Player"))], "The player knows from now on what it offers. Refused for a kind that keeps no "
        "record of visitors.")
get("Object", "id", ID, "Its number, the owner of a saved field.")
get("Object", "square", Ref("Square", always=True), "The square it was named by.")
get("Object", "quest", BOOL, "A seer or a quest guard who still wants something.")
get("Object", "goal", BOOL, "The victory condition or a quest depends on it.")
get("Object", "custom", BOOL, "It has guards, a message, a price or a treasure of its own.")
# One set of names for what the kinds of objects hold.
var("Object", "amount", INT, "How much it holds: the gold of a pile or a chest, the units of another pile, a campfire "
    "or a windmill, or the size of a band, which can pass the 4,000 the map counts to. "
    "A water wheel, a mystical garden and a warehouse can only be read.")
query("Object", "holds", [("resource", RESOURCE)], INT, "How much of a resource lies in a pile, a fire, a chest, flotsam, a wagon, "
      "a lean-to or a mill, a garden or a warehouse for the hero who comes.")
query("Object", "visitedBy", [("hero", Ref("Hero"))], BOOL, "Whether a hero has been to a place that teaches everybody "
      "once: a school, a camp, a tower, a library, an arena, a Garden of Revelation or a Learning Stone.")
query("Object", "experience", [("hero", Ref("Hero"))], INT, "What a Learning Stone gives a hero now, 0 after the visit.")
var("Object", "resource", RESOURCE, "What a pile, a campfire, a mine, a mill or another weekly site gives, -1 for other objects. "
    "A campfire, a windmill and a mine can give something else.")
get("Object", "yield", INT, "What a mine brings its owner today, with the week and its improvements.")
get("Object", "name", TEXT, "What the game calls it.")
command("Object", "close", [], "Shut a mine for good. It loses its owner, and a sign bars the entrance.")
var("Object", "artifact", ITEM, "The artifact lying there, hidden in a chest, a wagon, a tomb or under a skeleton, with a "
    "survivor or carried by a band, -1 for none.")
var("Object", "lesson", SKILL, "The secondary skill that a Witch Hut or a scholar teaches, -1 for none.")
var("Object", "talent", PRIMARY, "The primary skill that a scholar teaches, -1 for none.")
var("Object", "spell", SPELL, "The spell of a scroll, a shrine, a scholar or a guarded pyramid, -1 for none. A shrine and a scroll on the ground can be given another.")
var("Object", "mood", MOOD, "The temper of a band, 0 joins to 10 always fights.")
var("Object", "steadfast", BOOL, "A band that never flees.")
var("Object", "grows", BOOL, "A band that grows every week.")
command("Object", "become", [("creature", CREATURE)],
        "Turn a band into another creature. It keeps its number, temper, treasure and companions.")
# The treasure of a creature bank. The guards are its `guards`.
var("Object", "emptied", BOOL, "A creature bank that has been cleared. Assign false to open it again for everybody.")
get("Object", "grade", ROW, "Which of its four stocks a creature bank has drawn, from 1. 0 once its goods are others.")
get("Object", "ambush", BOOL, "A creature bank whose guards surround the visitor, as they do in all but the Black Tower.")
query("Object", "prize", [("resource", RESOURCE)], INT, "The goods in a creature bank.")
command("Object", "setPrize", [("resource", RESOURCE), ("amount", INT)], "Change the goods in a creature bank.")
get("Object", "prizeCreature", CREATURE, "The creature that joins the victor over a bank, -1 for none.")
var("Object", "prizeCount", INT, "How many of them, 0 to 127.")
get("Object", "prizeArtifacts", List(ITEM), "The artifacts in a creature bank.")
command("Object", "addArtifact", [("artifact", ITEM)], "Add an artifact to the treasure of a creature bank.")
command("Object", "clearPrize", [], "Take all goods, creatures and artifacts out of a creature bank.")
get("Object", "posted", INT, "How many creatures guard an artifact on the ground, 0 for none.")
command("Object", "post", [("creature", CREATURE), ("count", INT)],
        "Let up to 16383 creatures guard an artifact on the ground. Refused if the map's author gave it guards or a message.")
command("Object", "restock", [], "Draw new guards and a new treasure for a creature bank, as on the first day.")
query("Object", "fits", [("kind", OBJECT), ("subtype", ABOUT_OBJECT)], BOOL,
      "Whether another object could stand here with the same entrance, covering only ground that is closed now.")
command("Object", "replace", [("kind", OBJECT), ("subtype", ABOUT_OBJECT)],
        "Put another object in its place, with the same entrance. The handle then names the new object. It starts empty, "
        "except for a dwelling or a bank, which the game stocks. Refused if it does not fit, and for kinds the game "
        "keeps a record for, such as a mine or a town.")
query("Object", "roomForTown", [("faction", FACTION)], BOOL,
      "Whether a town of a faction could stand here, with its gate at the entrance or on a square beside it.")
command("Object", "foundTown", [("owner", Ref("Player")), ("faction", FACTION), ("name", TEXT), ("guild", INT), ("fort", FORT)],
        "Raise a town in place of the object, with a tavern, a guild of so many floors and a fort 0 none to 3 castle. "
        "Nothing without room, after 48 towns, or if the owner can hold no more.", result=Ref("Town"))
command("Object", "remove", [("taken", BOOL)],
        "Take it off the map. With `taken` it fades with a sound, as something that a hero picks up. "
        "Refused for heroes, boats and towns.")
get("Object", "owner", Ref("Player"), "The player whose flag flies there. Nothing for an object without a flag.")
get("Object", "town", Ref("Town"), "The town, if the object is one.")
get("Object", "guards", Ref("Army"),
    "The troops that hold a mine, dwelling, garrison, bank, town, event or Pandora's Box, or that make up a band. "
    "A pile, a scroll or an artifact can have guards of the map's author.")

get("Object", "sprite", TEXT, "The DEF file of the site, even under a hero or boat. Empty when it has no picture.")
get("Object", "variant", ABOUT_SITE, "Like `subtype`, but of the `site` below a hero or a boat.")
query("Object", "known", [("player", Ref("Player"))], BOOL, "Whether a player knows what it offers, such as the spell of a shrine.")
command("Object", "peek", [("hero", Ref("Hero"))],
        "Show a hero what a university teaches, beside the mouse for as long as the right button is down.")
query("Object", "course", [("slot", INT)], SKILL, "The skill a university teaches in a slot 0 to 3, -1 for none.")
command("Object", "setCourse", [("slot", INT), ("skill", SKILL)], "Let a university teach another skill in a slot 0 to 3.")
command("Object", "fill", [("resource", RESOURCE), ("amount", INT)],
        "Put other goods into a campfire, a windmill, a water wheel, a mystical garden or a warehouse, or Mithril into a pile. "
        "A pile of Mithril can turn into anything as a hero picks it up. "
        "Refused for a pile with guards or a message, and for goods the object cannot hold.")
get("Object", "canLight", BOOL, "A shipyard with room for a lighthouse on its left.")
command("Object", "light", [], "Build a lighthouse beside a shipyard, under the same flag.")
command("Object", "claim", [("player", Ref("Player", optional=True))],
        "Fly a player's flag over a mine, dwelling, garrison, lighthouse, shipyard or a mill of Harvest Sites, or no "
        "flag at all. Refused for other objects.")
command("Object", "collect", [("player", Ref("Player"))],
        "Give what waits in a windmill, water wheel, mystical garden or warehouse to a player and leave it empty. "
        "Refused if nothing waits.")
command("Object", "roam", [], "Let a band wander over the map from now on. Refused if there are too many.")
get("Object", "roamer", ROW, "The number of a band that wanders, from 1. It keeps the number wherever it goes, 0 if it stays.")
command("Object", "marchTo", [("destination", Ref("Square")), ("turn", Ref("Player"))],
        "Send a wandering band to open land or up to a map entrance on the same level. Each day it steps once in "
        "this player's turn and waits if blocked. Upon arrival it stands still and raises `BandArrived` once. "
        "A new `marchTo` or `pursue` replaces this order. A band that reaches an entrance never attacks it.")
command("Object", "pursue", [("sight", INT), ("hero", Ref("Hero", optional=True)), ("player", Ref("Player", optional=True))],
        "Send a wandering band after a hero, after all heroes of a player or after whoever is nearest, whom it looks for "
        "within so many squares. It attacks when it stands beside its prey, see `BandStrikes`. Without its prey it goes "
        "after the nearest hero.")
# A dwelling on the map breeds up to four kinds of creatures, a refugee
# camp has one.
command("Object", "resettle", [("dwelling", DWELLING), ("creature", CREATURE)],
        "Turn a dwelling into another kind with the same entrance and owner, where one creature lives. A new week's "
        "recruits and guards are there. Refused if it does not fit.")
command("Object", "populate", [("slot", INT), ("creature", CREATURE), ("count", INT)],
        "Let another creature live in a slot of a dwelling or a camp.")
query("Object", "unit", [("slot", INT)], CREATURE, "The creature in a slot 0 to 3 of a dwelling, -1 for none.")
query("Object", "recruits", [("slot", INT)], INT, "How many wait for hire in a slot 0 to 3 of a dwelling.")
command("Object", "setRecruits", [("slot", INT), ("count", INT)], "Change how many wait. Refused above 32767.")
query("Object", "ware", [("slot", INT)], ITEM, "The artifact of a black market in a slot 0 to 6, -1 for an empty one.")
command("Object", "setWare", [("slot", INT), ("artifact", ITEM)], "Fill a slot of a black market, -1 empties it.")

# These tell about the site beneath a hero or a boat. The game's switch lifts
# the visitor for the call.
beneath = {"goal", "custom", "amount", "resource", "artifact", "lesson", "spell", "emptied", "ambush", "grade", "prize",
           "setPrize", "prizeCreature", "prizeCount", "prizeArtifacts", "addArtifact", "clearPrize", "restock", "known",
           "markKnown"}

entity("Square", "NewmapCell", "A square of the map, with or without an object.")
get("Square", "id", ID, "Its number, the owner of a saved field.")
get("Square", "x", INT, "Column.")
get("Square", "y", INT, "Row.")
get("Square", "z", LAYER, "0 on the surface, 1 underground.")
get("Square", "terrain", TERRAIN, "The ground, see the catalog.")
get("Square", "water", BOOL, "Open water.")
get("Square", "tile", INT, "Which picture of its ground it has. It never changes.")
get("Square", "magic", OBJECT, "The kind of magical ground on it, among the catalog's objects, 0 for none.")
get("Square", "blocked", BOOL, "Nobody can enter it.")
get("Square", "entrance", BOOL, "The entrance of an object.")
get("Square", "open", BOOL, "Ground without an object or an entrance. A hero who stands there does not count.")
get("Square", "clear", BOOL, "Dry land with nothing on it that a hero could step on.")
get("Square", "object", Ref("Object"), "What covers it.")
command("Square", "ignite", [], "Set fire to the trees up to three squares away. They burn for some days.")
command("Square", "gate", [("upright", BOOL), ("warded", BOOL)],
        "Close a pass with a garrison that nobody holds. Its entrance is this square. An upright gate closes a way that "
        "runs from west to east, and no magic works in a warded one.")
command("Square", "place", [("kind", OBJECT), ("subtype", ABOUT_OBJECT)],
        "Put an object on open ground, its lower right corner on this square. A band or a pile needs this square alone. "
        "Refused if something is in the way, and for a kind that the game keeps a record for, such as a mine, a dwelling, "
        "a shipyard or a town. A bank is stocked at its entrance. Dwellings and banks can `replace` an object that covers as much.")
command("Square", "lay", [("kind", OBJECT), ("subtype", ABOUT_OBJECT)],
        "The same for magical ground that may run under what stands beside it. Cannot place a bank.")

query("Hero", "holds", [("place", PLACE)], Ref("Piece"), "What the hero wears in a place 1 to 19.")
query("Hero", "fits", [("artifact", ITEM), ("place", PLACE)], BOOL,
      "Whether a place 1 to 19 is made for an artifact and not locked by a set or a curse. Something may lie there.")
command("Hero", "forgetVisits", [], "Every place that teaches a hero only once does so again.")
command("Hero", "detach", [("taken", TROOPS)],
        "Let the person take troops out of the army, in the window for creatures that join. `taken` lies in the other "
        "row at first: the creature and the number of each stack. What is there at the end, in the same form. It has "
        "left the army.", result=TROOPS)
command("Hero", "giveWay", [("other", Ref("Hero"))],
        "A free hero of the same faction takes over the place on the map with all artifacts. Refused for a hero whom "
        "the map's author placed, on a boat, or if the other one has no troops.")

entity("Army", "armyGroup", "Seven places for troops: a hero's, a town's or the guards of a map object.")
get("Army", "troops", List(Ref("Troop")), "The occupied places, from left to right.")
query("Army", "count", [("creature", CREATURE)], INT, "How many of a creature.")
query("Army", "room", [("creature", CREATURE)], BOOL, "Whether there is a stack of the creature or a free place.")
command("Army", "add", [("creature", CREATURE), ("count", INT)],
        "Add troops to a stack of their kind or to a free place. Refused without room or if this game lacks the creature.")

command("Army", "set", [("slot", INT), ("creature", FOR_COUNT), ("count", INT)],
        "Fill a place, 1 to 7, with fresh troops. A count of 0 clears it. More of the same creature join the stack. "
        "Refused if this game lacks the creature.")

entity("Troop", "armyGroup", "One of the seven places of an army.")
get("Troop", "id", ID, "The number of the place, the owner of a saved field.")
get("Troop", "slot", INT, "The place, 1 to 7.")
get("Troop", "hero", Ref("Hero"), "The hero in whose army it stands, nothing in any other army.")
get("Troop", "creature", CREATURE, "The creature, -1 for an empty place.")
get("Troop", "free", BOOL,
    "Nothing would be lost if it were dismissed: it carries no number that belongs to a stack as a whole.")
var("Troop", "count", INT, "How many. Assign 0 to dismiss the stack. Newcomers bring none of the numbers that rules keep.")
command("Troop", "moveTo", [("army", Ref("Army"))],
        "Join another army with the numbers that rules keep. Refused without room there, for the last troop of a "
        "hero and for a band of the map.")
query("Troop", "parted", [("field", TEXT), ("there", BOOL)], INT,
      "Only for `Splitting`: what a number that rules keep would be after the split, for the troops that stay or, "
      "with `there`, for the others.")
command("Troop", "become", [("creature", CREATURE)],
        "Turn the stack into another creature. It keeps its count and the numbers that rules keep.")
command("Troop", "train", [("creature", CREATURE)],
        "Train the stack into a better creature, as in a town but without its price. The rules that keep numbers with "
        "the troops may lower them.")
command("Troop", "join", [("other", Ref("Troop")), ("count", INT)],
        "Send some of its creatures to a stack of another army. They become what that stack is and bring the numbers "
        "that rules keep. Refused for a band of the map.")

# Rows of the game's tables. On Configuring a rule writes the rows of this
# scenario: numbers, prices, traits and texts. Nothing of it is saved, for
# Configuring comes again after a load. Later the commands `improve`,
# `raiseCost`, `grant` and the few properties that say so change a row for
# good: that is saved, and undone when the game ends.
entity("Creature", "TCreatureTypeTraits", "A kind of creature.")
get("Creature", "id", CREATURE, "The creature's number.")
get("Creature", "sprite", TEXT, "The DEF file used for this creature in battle.")
var("Creature", "name", TEXT, "One of them, up to 39 characters.")
var("Creature", "plural", TEXT, "Several of them, up to 39 characters.")
var("Creature", "ability", TEXT, "What its window says about its abilities, up to 511 characters.")
var("Creature", "faction", FACTION, "0 Castle to 8 Conflux, -1 neutral.")
var("Creature", "tier", INT, "1 to 7, more for the strongest creatures of the extensions.")
get("Creature", "upgrade", Ref("Creature"), "What it can be trained into, nothing for the best of its line.")
query("Creature", "trainingCost", [("into", CREATURE), ("resource", RESOURCE)], INT,
      "What it costs to train one of them into another creature, in one resource.")
get("Creature", "townUpgrade", Ref("Creature"), "The upgraded form of a town's basic creature, nothing for others.")
var("Creature", "attack", INT, "Attack skill.")
var("Creature", "defense", INT, "Defense skill.")
get("Creature", "living", BOOL, "Neither undead nor a construct or an elemental.")
var("Creature", "minDamage", INT, "Least damage.")
var("Creature", "maxDamage", INT, "Most damage.")
var("Creature", "health", INT, "Hit points, 1 to 1000000. Can be assigned at any time.")
var("Creature", "speed", INT, "Hexes per turn.")
get("Creature", "nativeUpgrade", Ref("Creature"),
    "Its upgrade in the game itself, whatever an extension trains it into. Nothing for the best of a kind.")
get("Creature", "goal", BOOL, "The victory condition or a quest asks for it.")
get("Creature", "ordinary", BOOL, "Common troops, no figure of the extensions such as an emissary or a commander.")
command("Creature", "boost", [("stat", BOOST), ("amount", INT)],
        "Add to attack 0, defense 1, least damage 2, most damage 3, health 4, speed 5 or growth 6 until the week ends.")
command("Creature", "improve", [("stat", BOOST), ("amount", INT)],
        "Add for good to a stat of `boost`, to shots 7, to spells 8 or to its worth for the computer 9.")
command("Creature", "grant", [("trait", TRAIT), ("on", BOOL)],
        "Give a trait of the catalog to all of its kind for good, or take it away. Refused for traits of a single "
        "stack. Size, shooting, `dragon`, `king1` and `returns` can change on Configuring only.")
command("Creature", "entitle", [("title", TEXT), ("note", TEXT)],
        "Put a title before its name and a note below its description. Empty texts bring back the game's own. "
        "The game forgets both when it is saved, so a rule says them again on `Ready`.")
get("Creature", "favored", BOOL, "The running week makes it stronger.")
get("Creature", "ranged", BOOL, "Whether it shoots.")
var("Creature", "fightValue", INT, "The game's estimate of its strength in battle.")
get("Creature", "wanders", BOOL, "The game has a picture for a band of them on the map.")
var("Creature", "bandLow", INT, "The smallest band that wanders the map.")
var("Creature", "bandHigh", INT, "The largest band that wanders the map.")
var("Creature", "shots", INT, "Shots in a battle.")
var("Creature", "casts", INT, "Spells in a battle.")
var("Creature", "worth", INT, "What the computer thinks of it in all.")
get("Creature", "usualGrowth", INT, "How many a dwelling breeds in a week, without what the running week adds.")
query("Creature", "cost", [("resource", RESOURCE)], INT, "The price of one.")
query("Creature", "usualCost", [("resource", RESOURCE)], INT, "The price of one on a day without a sale.")
var("Creature", "hordeGrowth", INT, "How many more a building for hordes adds to that.")
command("Creature", "setCost", [("resource", RESOURCE), ("amount", INT)], "Set the price of one on Configuring, up to 1000000.")
command("Creature", "raiseCost", [("resource", RESOURCE), ("amount", INT)],
        "Add to the price of one, or take off it. A day of sales halves the new price. Refused below 0 and above 1000000.")
query("Creature", "is", [("trait", TRAIT)], BOOL, "Whether it has a trait of the catalog.")
command("Creature", "trainInto", [("creature", CREATURE)],
        "It can become another creature wherever troops are upgraded. Refused outside of Configuring.")
command("Creature", "retrain", [("creature", CREATURE), ("free", BOOL)],
        "Only a Hill Fort makes it another creature. Refused if it has an upgrade, and outside of Configuring.")
var("Creature", "growth", INT, "How many a dwelling breeds in a week, 0 to 1000. Can be assigned at any time.")

entity("Artifact", "TArtifactTraits", "An artifact.")
get("Artifact", "id", ITEM, "The artifact's number.")
var("Artifact", "name", TEXT, "Its name, up to 63 characters.")
var("Artifact", "description", TEXT, "What a right click on it explains, up to 639 characters.")
get("Artifact", "goal", BOOL, "The victory condition or a quest asks for it, or for a set it belongs to.")
get("Artifact", "banned", BOOL, "The map forbids it.")
command("Artifact", "ban", [],
        "Keep it out of everything that the game draws from now on. Refused if the victory condition or a quest asks for it, "
        "and for the last one that could be drawn.")
var("Artifact", "price", INT, "What it is worth in gold.")
get("Artifact", "places", INT, "How many places on the body are made for it.")
query("Artifact", "goesOn", [("place", PLACE)], BOOL, "Whether it can be worn in a place on the body, see `Piece.place`.")
get("Artifact", "set", ID, "The number of the set that it is, -1 for others.")
get("Artifact", "whole", ITEM, "The combination artifact that it can become part of, -1 for none.")
get("Artifact", "parts", List(ITEM), "What a combination artifact is assembled from, nothing for all others.")
get("Artifact", "part", ID, "The number of the set that it belongs to, -1 for none.")
query("Artifact", "offer", [("resource", RESOURCE)], INT, "How much of a resource a black market asks for it.")
get("Artifact", "finished", BOOL, "False for the last three artifacts of the original game, which do nothing and are never found. "
    "A mod can make something of them, such as the Gold Tower Arrow. True for all others.")
var("Artifact", "quality", QUALITY, "0 special, 1 treasure, 2 minor, 3 major, 4 relic. Can be assigned at any time.")
# What an artifact can do for its bearer beside its row. For Configuring. The
# first three also change on MapPrepared, where a rule can draw them for the
# map, and on Ready, where it gives them again after a load. The bearers in
# a saved game have the bonus already.
var("Artifact", "disabled", BOOL, "The game never draws it.")
var("Artifact", "kind", WEAR, "Where it is worn: 1 head, 2 shoulders, 3 neck, 4 right hand, 5 left hand, 6 torso, 7 a finger, 8 feet, "
    "9 one of the places for other items, 10 to 14 the places of the war machines and the spell book.")
command("Artifact", "strengthen", [("stat", PRIMARY), ("amount", INT)],
        "It adds more to a primary skill, see `hero:primary`. All such gifts together reach from -20 to 20.")
command("Artifact", "lend", [("spell", SPELL)], "Its bearer can cast a spell without knowing it.")
var("Artifact", "freeAttack", BOOL, "Nobody strikes back at the army of its bearer.")
var("Artifact", "packIncome", BOOL, "It brings its daily resources in the backpack too.")
var("Artifact", "spare", SPARE, "Whether a second copy goes to the backpack and not to another place: 0 never, 1 for people, 2 for everybody.")

entity("Skill", "const TSSkillTraits", "A secondary skill.")
get("Skill", "id", SKILL, "The skill's number.")
get("Skill", "banned", BOOL, "No hero of this map learns it.")
command("Skill", "ban", [], "Let nobody learn it from now on who does not know it. Refused if fewer than four others are left.")
var("Skill", "name", TEXT, "Its name, up to 39 characters.")
query("Skill", "text", [("rank", MASTERY)], TEXT, "What the game says about a rank 1 to 5.")
command("Skill", "setText", [("rank", MASTERY), ("text", TEXT)], "Write another text for a rank 1 to 5, up to 511 characters.")

# Like the other rows, those of the spells are written on Configuring.
entity("Spell", "TSpellTraits", "A spell.")
get("Spell", "id", SPELL, "The spell's number.")
get("Spell", "name", TEXT, "Its name.")
get("Spell", "shortName", TEXT, "Its name where there is little room.")
get("Spell", "text", TEXT, "What the game says about it, for a hero without the skill of its school.")
query("Spell", "described", [("mastery", MASTERY)], TEXT, "What the game says about it for a mastery, 0 to 3 expert.")
var("Spell", "level", INT, "1 to 5, 0 for some effects of creatures.")
get("Spell", "banned", BOOL, "The map forbids it.")
command("Spell", "ban", [], "Forbid it from now on. Spell books keep it. Refused for the last spell of a level.")
get("Spell", "sold", BOOL, "Shops, schools and scrolls may offer it. Neither the map nor an option of this game forbids it.")
get("Spell", "barred", BOOL, "An option keeps it out of scrolls and shrines, whether or not the map forbids it.")
query("Spell", "effect", [("mastery", MASTERY)], INT, "The number in the spell table for a mastery, 0 to 3.")
var("Spell", "force", INT, "What the spell table adds to that for each point of the caster's Power.")
get("Spell", "helpful", BOOL, "Meant for friends.")
get("Spell", "hostile", BOOL, "Meant for enemies.")
var("Spell", "damaging", BOOL, "It deals damage.")
get("Spell", "area", BOOL, "Aimed at a hex and not at a stack.")
query("Spell", "mana", [("mastery", MASTERY)], INT, "The spell points it costs at a mastery, 0 to 3.")
var("Spell", "schools", SCHOOL, "The sum of its schools: 1 air, 2 fire, 4 water, 8 earth.")
var("Spell", "adventure", BOOL, "Heroes can cast it on the map.")
command("Spell", "setMana", [("mastery", MASTERY), ("points", INT)], "Set the spell points it costs at a mastery, 0 to 1000.")
command("Spell", "setEffect", [("mastery", MASTERY), ("number", INT)], "Set the number in the spell table for a mastery.")
command("Spell", "setWorth", [("mastery", MASTERY), ("value", INT)], "What the computer thinks of it at a mastery.")
command("Spell", "setOdds", [("faction", FACTION), ("weight", INT)],
        "How often the guilds of a faction teach it, 0 to 100 compared with the other spells of its level.")
var("Spell", "ward", ITEM, "An artifact that keeps the spell off the troops of its bearer, -1 for none.")
var("Spell", "victims", RECIPIENT, "On whom it works: 0 anybody, 1 the living, 2 the undead, 3 all but the living.")
var("Spell", "trap", TRAP, "For a trap: 0 it lies open, 1 it works only as long as the enemy cannot see it, 2 it can "
    "also harm enemies who see it.")
var("Spell", "resistible", BOOL, "A target can resist it when a creature casts it.")
command("Spell", "mixSummons", [("warn", BOOL)],
        "One side can call more than one kind of creature with it. With `warn` a person hears when the field is full.")
var("Spell", "renews", BOOL, "A second cast makes it last longer.")
var("Spell", "amountShown", BOOL, "The spell book tells how much it does, if the game has the lines for it.")
var("Spell", "scrollNote", TEXT, "What a right click on a scroll with it explains, empty for the game's own text.")
get("Spell", "enchants", BOOL, "Lies on a stack for a number of rounds.")
get("Object", "hero", Ref("Hero"), "The hero who stands there.")
get("Object", "entrance", Ref("Square"), "The square a visitor steps on.")
get("Object", "inscription", TEXT, "What a sign or an ocean bottle says, or a band to those who come near. Nothing for any other object.")
command("Object", "inscribe", [("text", TEXT)],
        "Write a new text on a sign or into an ocean bottle, or give a band something to say. An empty one brings back "
        "the game's own line. Refused if too many bands have something to say.")

# A battle side is 0 for the attacker and 1 for the defender. A hex is a
# number from 0 to 186, see era/rules/api/hex.luau.
entity("Battle", "combatManager", "The battle being fought.")
get("Battle", "round", INT, "From 1. Nothing has begun at 0, during setup and tactics.")
get("Battle", "attempt", INT, "1, and one more each time the battle is fought again.")
get("Battle", "placement", BOOL, "The tactics phase is on.")
get("Battle", "quick", BOOL, "Fought without pictures.")
get("Battle", "automatic", BOOL, "The computer plays for a person who watches.")
get("Battle", "terrain", TERRAIN, "The ground of the field, see the catalog.")
get("Battle", "ground", GROUND, "The magical ground, see the catalog. -1 for ordinary ground.")
get("Battle", "ships", BOOL, "Fought on the decks of two ships.")
get("Battle", "fort", FORT, "The defender's walls: 0 none to 3 castle.")
get("Battle", "surrounded", BOOL, "The guards of a creature bank stand around the attacker.")
get("Battle", "machines", BOOL, "The field has room for war machines.")
get("Battle", "town", Ref("Town"), "The town under siege.")
get("Battle", "place", Ref("Object"), "The map square of the battle.")
get("Battle", "maySurrender", BOOL, "The side whose turn it is could offer the enemy gold to be let go.")
get("Battle", "ransom", RANSOM, "The gold that takes, -1 if the enemy hears of none.")
get("Battle", "late", BOOL, "The stacks that waited have their turns now.")
query("Battle", "mastery", [("side", SIDE), ("spell", SPELL), ("target", Ref("Stack"))], MASTERY,
      "How well the hero of a side would cast a spell on a stack now, 0 to 3 expert. -1 if the hero does not know "
      "it, cannot pay for it or cannot aim it there.")
command("Battle", "offerRematch", [],
        "Let the player fight this battle again from the window of its results. Only a handler of `BattleEnded` can "
        "offer it. Refused if no person at this computer took part or the battle is part of another one.")
get("Battle", "arranged", BOOL, "The troops were arranged in a tactics phase, which has cost the spells on them a round.")
query("Battle", "spent", [("side", SIDE)], BOOL, "The hero of a side has cast the spell of this round.")
query("Battle", "wall", [("hex", HEX)], HEX, "The hex on which the Force Field that covers this hex was laid. Nothing without one.")
get("Battle", "control", SIDE, "The side that gives the current order.")
get("Battle", "active", Ref("Stack"), "The stack whose turn it is.")
query("Battle", "hero", [("side", SIDE)], Ref("Hero"), "The hero of a side.")
query("Battle", "player", [("side", SIDE)], Ref("Player"), "The player of a side, nothing for wild monsters.")
query("Battle", "human", [("side", SIDE)], BOOL, "A person plays this side.")
query("Battle", "stacks", [("side", SIDE)], List(Ref("Stack")), "The stacks of a side, the fallen included.")
query("Battle", "stack", [("id", ID)], Ref("Stack"), "The stack with this number, nothing when it is gone.")
query("Battle", "at", [("hex", HEX)], Ref("Stack"), "The living stack on a hex.")
query("Battle", "free", [("hex", HEX)], BOOL, "No stack, obstacle, wall or moat on this hex.")
command("Battle", "arrange", [("places", Pairs(ID, HEX))],
        "Let stacks stand elsewhere when the battle begins: the number of a stack, its hex, the next stack and so on. A wide "
        "one has its front hex before it. They move at once, so they can change places. For a handler of `BattleSetup`. "
        "Refused if two would share a hex or one is not free.")
command("Battle", "obstruct", [("kind", OBSTACLE), ("hex", HEX)],
        "Lay an obstacle of the game's list, its lower left corner on this hex. For a handler of `FieldLaid`.")
command("Battle", "show", [("effect", EFFECT), ("stacks", List(ID))],
        "Play a picture effect of the catalog on several stacks at once, named by their numbers.")
get("Battle", "magic", BOOL, "Heroes can cast: no garrison against magic and no Orb of Inhibition.")
query("Battle", "allows", [("side", SIDE), ("spell", SPELL)], BOOL,
      "Neither the map nor a rule forbids a spell to the hero of a side.")
query("Battle", "targets", [("side", SIDE), ("spell", SPELL)], List(Ref("Stack")),
      "The living stacks that the hero of a side could aim a spell at.")
command("Battle", "castAsHero", [("side", SIDE), ("spell", SPELL), ("hex", HEX)],
        "The hero of a side casts a spell with all skill and power, whether or not it is in the book. It costs nothing and "
        "is not the hero's spell of this round.")
command("Battle", "recast", [("side", SIDE)], "The hero of a side may cast one more spell in this round.")
command("Battle", "castScroll", [("side", SIDE), ("spell", SPELL), ("hex", HEX), ("landing", HEX)],
        "A scroll that the hero of a side carries casts its spell, with the skill and the power of the hero and for free. "
        "`landing` is where Teleport sends the stack on the hex, -1 for any other spell. Refused if the spell has no target "
        "there or nothing lets scrolls work here.")
query("Battle", "spellCost", [("side", SIDE), ("spell", SPELL)], INT,
      "The spell points that a spell takes from the hero of a side in this battle.")
command("Battle", "showAt", [("effect", EFFECT), ("hex", HEX)], "Play a picture effect of the catalog at a hex.")
command("Battle", "summon", [("side", SIDE), ("creature", CREATURE), ("count", INT), ("hex", HEX)],
        "Put a new stack on a free hex. It does not stay in the army. "
        "Refused when the hex is taken or the side has no slot left.", result=Ref("Stack"))
command("Battle", "landing", [("side", SIDE), ("creature", CREATURE)],
        "Draw a free hex for a stack that is called to a side, near its edge of the field as for an elemental. "
        "Nothing without room.", result=HEX)
query("Battle", "overheard", [("side", SIDE)], List(SPELL),
      "The spells that the hero of a side has caught with Eagle Eye and learns after a victory.")
command("Battle", "cast", [("side", SIDE), ("spell", SPELL), ("hex", HEX), ("rank", MASTERY), ("power", INT)],
        "An artifact of the hero of a side casts a spell with this rank and power. Refused without a hero or a target.")

entity("Stack", "army", "A stack in the battle. It keeps its handle while it lies fallen.")
get("Stack", "id", ID, "The number of this stack. No other stack of the battle gets it.")
get("Stack", "name", TEXT, "The creature's name, singular for one creature.")
command("Stack", "rename", [("one", TEXT), ("many", TEXT)],
        "Call its creatures by another name in this battle, one of them and several.")
var("Stack", "powers", TEXT, "What the creature window says about its abilities.")
get("Stack", "creature", CREATURE, "What it is made of.")
get("Stack", "tier", INT, "The creature's level, 1 to 7.")
get("Stack", "side", SIDE, "The side it belongs to.")
get("Stack", "control", SIDE, "The side that commands it. Hypnotize changes that.")
get("Stack", "owner", Ref("Hero"), "The hero it belongs to.")
get("Stack", "hero", Ref("Hero"), "The hero who commands it.")
get("Stack", "slot", ARMY_PLACE, "Its place in the army, 1 to 7. 0 for machines, summons, clones and officers.")
get("Stack", "troop", Ref("Troop"),
    "The place in an army that its creatures come from and go home to. Nothing for machines, summons, clones and officers, "
    "and for a band.")
get("Stack", "alive", BOOL, "At least one creature stands.")
get("Stack", "disabled", BOOL, "Blinded, petrified or paralyzed.")
get("Stack", "hex", HEX, "Where it stands.")
get("Stack", "front", HEX, "The hex before it that a wide creature fills as well, else the same hex.")
get("Stack", "native", BOOL, "It fights on its home ground, which adds one to attack, defense and speed.")
get("Stack", "life", INT, "The health of all its creatures together.")
var("Stack", "morale", INT, "-3 to 3. The game works it out again with the next turn of any stack, see `StackNumber`.")
var("Stack", "luck", INT, "-3 to 3. Like the morale.")
get("Stack", "rawLuck", INT, "Its luck without the limits of the game.")
get("Stack", "mirror", INT, "The chance in percent that it throws an enemy's spell back.")
get("Stack", "effects", List(SPELL), "The spells on it.")
var("Stack", "count", INT, "How many creatures stand. Assignment accepts 1 to the initial number.")
var("Stack", "initial", INT, "How many there were. Resurrection stops there.")
var("Stack", "wound", INT, "The health that the first creature has lost.")
var("Stack", "borrowed", INT, "How many of its creatures were raised for this battle only.")
# The numbers of one creature, with the hero's skills and without spells.
# An assignment lasts for the rest of the battle.
var("Stack", "attack", INT, "Attack skill.")
var("Stack", "defense", INT, "Defense skill.")
var("Stack", "speed", INT, "Hexes per turn.")
get("Stack", "pace", INT, "Hexes per turn with all spells.")
var("Stack", "health", INT, "Health of one creature.")
var("Stack", "minDamage", INT, "Least damage of one creature.")
var("Stack", "maxDamage", INT, "Most damage of one creature.")
var("Stack", "shots", INT, "Shots left.")
var("Stack", "casts", INT, "Spells left.")
var("Stack", "replies", INT, "How often it can still strike back this round.")
query("Stack", "fits", [("creature", CREATURE)], BOOL, "Whether that creature has room where the stack stands.")
query("Stack", "is", [("trait", TRAIT)], BOOL, "Whether it has a trait of the catalog.")
query("Stack", "effect", [("spell", SPELL)], INT, "Rounds left of a spell on it, 0 without it.")
query("Stack", "effectRank", [("spell", SPELL)], MASTERY, "The rank of a spell on it, 0 to 3.")
query("Stack", "accepts", [("spell", SPELL), ("side", SIDE)], BOOL,
      "Whether a side may aim a spell at it: right kind of target and not immune.")
query("Stack", "resistance", [("spell", SPELL), ("side", SIDE)], INT,
      "The chance in percent that a spell of the hero of a side fails on it.")
command("Stack", "resist", [("spell", SPELL), ("side", SIDE)],
        "Try its immunities and magic resistance against a spell of a side. True if it resists.")
command("Stack", "damage", [("amount", INT), ("source", TEXT)],
        "Deal damage that can be blocked like a blow. The log names the source, nothing if it is empty. "
        "How many died, nothing if the stack has already fallen.", result=INT)
command("Stack", "lose", [("health", INT), ("effect", EFFECT)],
        "Take health that nothing can block, with a picture effect of the catalog or -1. How many died.", result=INT)
command("Stack", "heal", [("amount", INT)], "Close the wound of its first creature. How much was healed.", result=INT)
command("Stack", "raise", [("health", INT), ("lasting", BOOL)],
        "Heal it and bring back creatures up to its initial number, for this battle or for good. "
        "How many rose.", result=INT)
command("Stack", "mend", [("health", INT)],
        "Heal it and bring back creatures up to its initial number for good, without a picture or a word. How many rose.",
        result=INT)
command("Stack", "affect", [("spell", SPELL), ("rounds", INT), ("rank", MASTERY), ("caster", Ref("Hero", optional=True))],
        "Put the effect of a spell on it, without a cast and without resistance. One of the map does nothing there, but "
        "its number shows it and nothing lifts it. "
        "A caster adds what a specialist's spell gains.")
command("Stack", "imbue", [("spell", SPELL), ("rounds", INT), ("rank", MASTERY), ("percent", INT)],
        "As `affect`, with a share of its own for a Shield or an Air Shield, which let so much of the damage through, and "
        "for a Fire Shield, which throws so much of it back. A stack that has the spell already keeps its old share.")
command("Stack", "dispel", [("spell", SPELL)], "Take a spell off it. Refused if it has none.")
command("Stack", "change", [("stat", STAT), ("amount", INT), ("rounds", INT)],
        "Add to a stat of the catalog for some rounds, this one included, or for the battle with 0.")
command("Stack", "mark", [("trait", TRAIT), ("on", BOOL)], "Give it a trait or take it away for this battle.")
# Beside what its kind can do, a stack can cast one spell by order, as often as
# `casts` tells.
var("Stack", "spell", SPELL, "The spell that a rule lets it cast by order, -1 for none.")
var("Stack", "spellRank", MASTERY, "The rank of that spell, 0 to 3 expert.")
var("Stack", "spellPower", INT, "The spell power of that spell.")
var("Stack", "spellEffect", INT, "What that spell does in place of the number in the game's table, 0 for the table.")
command("Stack", "badge", [("sprite", TEXT), ("frame", FRAME), ("words", List(TEXT))],
        "Show a small picture above its `powers` in the creature window: a frame of a .def file with a hint and an "
        "explanation. A third text is the letter that stands for it in brackets in `powers`, and goes when the picture shows.")
command("Stack", "cast", [("spell", SPELL), ("hex", HEX), ("rank", MASTERY), ("power", INT)],
        "It casts a spell at a hex, outside its own turn. False if the target is missing, immune or resists.")
command("Stack", "trap", [("spell", SPELL), ("hex", HEX)],
        "Hide Quicksand or a Land Mine on a hex, known to its side alone. Refused if something is there.")
command("Stack", "strike", [("target", Ref("Stack"))], "One more blow at a neighbor, without an answer.")
get("Stack", "armed", BOOL, "It could shoot now: it has ammunition and its wits, and no enemy stands beside it.")
query("Stack", "forecast", [("target", Ref("Stack")), ("count", INT), ("percent", INT), ("ranged", BOOL)], INT,
      "The average damage of `count` of its creatures to another stack, at a percentage of their strength.")
command("Stack", "volley", [("target", Ref("Stack")), ("count", INT), ("percent", INT)],
        "A shot of `count` of its creatures at a percentage of their strength. It counts as an order, "
        "costs no ammunition and is never lucky.")
command("Stack", "bombard", [("target", Ref("Stack")), ("damage", INT)],
        "A shot that does just this much damage before the rules about blows. It is no order, costs no ammunition and is "
        "never lucky.")
command("Stack", "blast", [("spell", SPELL), ("hex", HEX), ("damage", INT), ("spare", BOOL)],
        "It casts a damaging spell that does just this much before resistances, outside its own turn. With `spare` the "
        "spell reaches enemies alone, and all of them surely. Refused without a target.")
command("Stack", "splash", [("target", Ref("Stack")), ("base", INT), ("ranged", BOOL)],
        "Its blow or shot reaches one more stack. The base damage gains and loses like any other.")
get("Stack", "awaits", BOOL, "It is this stack's turn and the player at this computer is to give it an order.")
command("Stack", "wait", [],
        "Let the stack wait on its turn. Refused unless the player at this computer is to give it an order.")
command("Stack", "defend", [], "Let the stack defend on its turn. Refused like `wait`.")
command("Stack", "shoot", [("target", Ref("Stack"))], "One more shot. It costs ammunition.")
command("Stack", "move", [("hex", HEX)], "Go to a hex within its reach.")
command("Stack", "dismiss", [], "Take it off the field. It is gone for good, and nobody counts it among the fallen.")
command("Stack", "activate", [], "Its turn comes next. For a handler of `RoundStarted`.")
command("Stack", "become", [("creature", CREATURE), ("count", INT)],
        "Take another shape. Refused if that does not fit where it stands.")
command("Stack", "settle", [("creature", CREATURE), ("count", INT), ("initial", INT)],
        "Say what of it goes home and what it had been, for casualties, experience and necromancy. "
        "Only while the battle ends, for the fallen too.")
command("Stack", "show", [("effect", EFFECT)], "Play a picture effect of the catalog on it.")
command("Stack", "play", [("sprite", TEXT)], "Play a .def file of the game or a mod at its feet. Refused without the file.")
command("Stack", "fade", [], "Make it a copy that vanishes with its first wound.")

# Pictures are pairs of a kind and a number: a kind of the catalog's `picture`
# list, such as a resource with its amount, an artifact, a spell, or a
# creature, whose number is its id plus 65536 times the count. A caption takes
# the place of the game's own text below a picture, unless it is empty.
entity("UI", "", "Dialogs for the person at this computer during their turn.")
command("UI", "message", [("text", TEXT), ("pictures", PICTURES), ("captions", List(TEXT, True))],
        "Show a message and wait for OK. False when nobody is watching.")
command("UI", "ask", [("text", TEXT), ("pictures", PICTURES), ("captions", List(TEXT, True))],
        "Ask a yes or no question. False also when nobody can answer.")
command("UI", "choose", [("text", TEXT), ("pictures", PICTURES), ("cancel", BOOL)],
        "Let the player mark one of up to eight pictures. Its number from 1. Nothing after Cancel, "
        "which the dialog offers only with `cancel`.", result=ANSWER)
command("UI", "flag", [("text", TEXT), ("nobody", TEXT), ("colors", List(COLOR))],
        "Offer the flags of players, and a neutral one unless its name is empty. The color, -1 for nobody, nothing "
        "after Cancel.", result=COLOR)
command("UI", "pick", [("title", TEXT), ("rows", List(TEXT))],
        "Offer a list. The row from 1, nothing after Cancel.", result=ANSWER)
command("UI", "radio", [("title", TEXT), ("rows", List(TEXT)), ("start", ANSWER)],
        "Offer up to twelve rows of which one is marked, `start` at first. The row from 1.", result=ANSWER)
command("UI", "check", [("title", TEXT), ("rows", List(TEXT)), ("marked", List(ANSWER))],
        "Offer up to twelve rows with check marks, `marked` at first. The marked rows, from 1.",
        result=List(ANSWER))
command("UI", "amount", [("text", TEXT), ("prompt", TEXT), ("low", INT), ("high", INT)],
        "Ask for a number from `low` to `high`, with `prompt` above the line. Nothing after Cancel.", result=INT)
command("UI", "input", [("text", TEXT), ("prompt", TEXT), ("limit", INT)],
        "Ask for a line of up to `limit` characters, at most 63, with `prompt` above it. Nothing after Cancel.",
        result=TEXT)
command("UI", "numbers", [("text", TEXT), ("prompt", TEXT), ("values", List(INT)), ("high", INT)],
        "Ask for one to four numbers from 0 to `high` in a line that starts with `values`. Nothing after Cancel or "
        "for any other answer.", result=List(INT))
query("UI", "glyph", [("font", TEXT), ("number", INT)], TEXT,
      "The text that draws one letter of a font, for the pictures that have no key. Nothing if the font lacks it.")
command("UI", "popup", [("text", TEXT), ("pictures", PICTURES), ("captions", List(TEXT, True))],
        "Show a text beside the mouse for as long as the right button is down.")
command("UI", "creature", [("creature", CREATURE), ("count", INT)],
        "Show a creature beside the mouse with its price and how many there are, for as long as the right button is down.")
command("UI", "shop", [("hero", Ref("Hero")), ("offers", TROOPS)],
        "Open the recruitment window for a hero. Offers are up to four pairs of a creature and how many there are. "
        "The person can choose no more than the player can pay at the price of the creature. Nothing is bought yet: "
        "the answer is the chosen number of each.", result=List(INT))
command("UI", "sound", [("name", TEXT)], "Play a sound of the game or a mod, such as `CHAT.wav` or `pickup01.82m`.")
command("UI", "log", [("text", TEXT)], "Add a line to the battle log. False outside of a battle.")
command("UI", "found", [("text", TEXT), ("resource", RESOURCE), ("amount", INT)],
        "Show goods with a line of text in the corner of the adventure map, as for a pile that a hero picks up.")
command("UI", "chat", [("text", TEXT)], "Show a line where the chat of the adventure map appears.")
get("UI", "clock", TEXT, "The time of day where the player sits, such as 09:41:07.")
get("UI", "battery", CHARGE, "The charge of the computer's battery in percent, -1 without one.")
query("UI", "pressed", [("key", KEY)], BOOL, "Whether a key of the catalog is held down.")
command("UI", "turnPage", [("step", INT)], "Turn the pages of skills on the open hero screen forwards by 1 or back by -1.")
get("UI", "held", ITEM, "The artifact that hangs on the mouse pointer, -1 for none.")
command("UI", "release", [], "Take the artifact off the mouse pointer. It is gone. Refused if none hangs there.")
command("UI", "look", [("square", Ref("Square")), ("time", INT)],
        "Move the view of the adventure map to a square and stay there for a time in milliseconds, 0 to 5000.")
command("UI", "refresh", [], "Draw the screen in front again after a rule changed what it shows.")
command("UI", "open", [("panel", TEXT)],
        "Open a panel of the engine: `load` to choose a saved game, or `townMenu` in a town. False if it is not at hand.")
command("UI", "button", [("name", TEXT), ("sprite", TEXT), ("x", INT), ("y", INT)],
        "Add a button to the hero, town or battle screen that is opening, drawn by a .def file. `Clicked` names it. "
        "In the town menu it is a row with a `caption`, without a place of its own. Nothing without the file.",
        result=Ref("Button"))
command("UI", "shortcut", [("button", TEXT), ("key", KEY)],
        "Let a key of the catalog stand for the button of that name while Alt is held, on the screen that is opening. "
        "It works without the button as well.")
command("UI", "row", [("name", TEXT), ("caption", TEXT)],
        "Add a row to the System Options window that is opening. `Clicked` names it.", result=Ref("Button"))
command("UI", "window", [("width", INT), ("height", INT)],
        "Open a window of your own. Put items into it, then wait for clicks. "
        "It closes with `close`, or when the handler ends.", result=Ref("Window"))
command("UI", "layout", [("file", TEXT), ("number", WINDOW), ("flat", BOOL)],
        "Open a window that a mod has laid out in a table: the name of the file and the number of the window in it. "
        "Its items answer to their numbers in the file, see `window:part`. A change that does not fit the kind of an "
        "item is left out. A flat one casts no shadow. Of two buttons with one key the last one in the file takes it, as "
        "everywhere in the game. Refused if the file is not installed.", result=Ref("Window"))

# A window is laid out in pixels from its upper left corner. The player sees
# it from the first `wait`, and every change of an item with the next one.
#
#     local w = ui:window(320, 180)
#     local note = w:text(20, 20, 280, 60, "Nobody was here yet.")
#     local more = w:label(20, 90, 280, "Count")
#     w:okay(128, 130)
#     while w:wait() == more do note.text = "..." end
entity("Window", "ScriptWindow", "A window a rule opened.")
_item = Ref("Item", always=True)
get("Window", "width", INT, "Width in pixels.")
get("Window", "height", INT, "Height in pixels.")
command("Window", "text", [("x", INT), ("y", INT), ("width", INT), ("height", INT), ("text", TEXT)],
        "A text in the middle of its rectangle. Every line needs 20 pixels, or it is not drawn.", result=_item)
command("Window", "picture", [("x", INT), ("y", INT), ("name", TEXT)],
        "A picture: a .pcx file, or a .def file with `frame` to choose the frame. Nothing without the file.",
        result=Ref("Item"))
command("Window", "icon", [("x", INT), ("y", INT), ("kind", PICTURE), ("number", ABOUT_PICTURE)],
        "One picture of the kinds that dialogs show, without its name.", result=Ref("Item"))
command("Window", "button", [("x", INT), ("y", INT), ("name", TEXT), ("key", KEY)],
        "A button drawn by a .def file, pressed with a click or a key of the catalog, 0 for no key. "
        "Nothing without the file.", result=Ref("Item"))
command("Window", "label", [("x", INT), ("y", INT), ("width", INT), ("text", TEXT)],
        "A button with a text, 22 pixels high.", result=_item)
command("Window", "okay", [("x", INT), ("y", INT)], "The OK button, 64 by 30 pixels, with the Enter key.",
        result=_item)
command("Window", "cancel", [("x", INT), ("y", INT)], "The Cancel button, 64 by 30 pixels, with the Escape key.",
        result=_item)
command("Window", "list", [("x", INT), ("y", INT), ("width", INT), ("height", INT), ("rows", List(TEXT))],
        "Rows of 20 pixels to click, with a slider when they need more room.", result=_item)
command("Window", "entry", [("x", INT), ("y", INT), ("width", INT), ("limit", INT)],
        "A line to write in, 20 pixels high. Its `text` is what the player typed.", result=_item)
command("Window", "outline", [("x", INT), ("y", INT), ("width", INT), ("height", INT)],
        "A thin frame.", result=_item)
command("Window", "creature", [("x", INT), ("y", INT), ("creature", CREATURE)],
        "A creature that moves before the scenery of its town, 100 by 130 pixels.", result=_item)
command("Window", "hintLine", [("x", INT), ("y", INT), ("width", INT)],
        "The line that shows the `hint` of what lies under the mouse, 18 pixels high.", result=_item)
get("Window", "doubled", BOOL, "The click that ended the last `wait` came right after another one on the same item.")
command("Window", "wait", [],
        "Show the window until the player clicks a button, a row of a list or another item with `clickable`. "
        "Nothing after Escape in a window without a Cancel button.", result=Ref("Item"))
get("Window", "right", BOOL, "The item that `wait` gave was clicked with the right button.")
query("Window", "part", [("number", CONTROL)], Ref("Item"),
      "The item of a layout with this number, nothing if there is none or its picture is missing. Several can "
      "share one and then answer together: `text` means the one with a text, `frame` and `picture` the picture.")
command("Window", "show", [], "Draw the window, for a dialog on top of it before the first `wait`.")
command("Window", "peek", [],
        "Show the window beside the mouse for as long as the right button is down, in place of `wait`.")
command("Window", "close", [], "Take the window away.")

entity("Button", "ScreenButton", "A button that a rule adds to a screen while it opens.")
get("Button", "name", TEXT, "The name that `Clicked` tells.")
var("Button", "caption", TEXT, "The text on it.")
var("Button", "hint", TEXT, "The line below the screen while the mouse is over it.")
var("Button", "help", TEXT, "What a right click on it explains.")
var("Button", "key", KEY, "A key of the catalog that presses it, 0 for none.")
var("Button", "covers", TEXT, "A label of the hero screen that the button hides: `questLog` or `dismiss`.")
var("Button", "beside", BOOL, "Only there while the town menu has its place beside the town.")

entity("Item", "WindowItem", "Something in a window a rule opened.")
var("Item", "text", TEXT, "The text of a text, a label or a line to write in. The rows of a list, one per line. "
    "In a text `{~Red}` to `{~}` colors a part, with the names that WoG's texts use.")
var("Item", "frame", FRAME, "The frame of a .def file.")
var("Item", "picture", TEXT, "The file of a picture or button. A new one has to be of the same type and keeps the size.")
var("Item", "x", INT, "Left edge in the window.")
var("Item", "y", INT, "Upper edge in the window.")
var("Item", "width", INT, "Its width. A list keeps the one it has.")
var("Item", "height", INT, "Its height. A list keeps the one it has.")
var("Item", "centered", BOOL, "Whether a text stands in the middle of its rectangle, as at first, or at the left.")
var("Item", "color", TEXT_COLOR, "The color of a text: 1 white, 2 yellow, or another of the game's text colors.")
var("Item", "size", TEXT_SIZE, "The size of the letters of a text: 1 small, 2 as at first, 3 large.")
var("Item", "visible", BOOL, "Drawn and clickable.")
var("Item", "enabled", BOOL, "A disabled button is gray and dead.")
var("Item", "clickable", BOOL, "Whether a click ends `wait`. At first true for buttons, labels and lists.")
var("Item", "inspectable", BOOL, "Whether a right click ends `wait` too, see `window.right`.")
var("Item", "row", ROW, "The marked row of a list from 1, 0 for none.")
var("Item", "help", TEXT, "What a right click on it explains.")
var("Item", "pictured", BOOL, "Whether that explanation shows the picture of the item above its text.")
var("Item", "hint", TEXT, "What the hint line of the window says about it.")
var("Item", "flush", BOOL, "Whether a text ends at the right edge of its rectangle.")
var("Item", "flag", COLOR, "The player whose colors a .pcx picture takes on, -1 as at first for the colors of the file.")
command("Item", "press", [("key", KEY)], "Let one more key of the catalog stand for a click on it.")


# ------------------------------------------------------------- generators

def _shape(t):
    if t is None:
        return "v"
    if is_number(t):
        return "i"
    if t == BOOL:
        return "b"
    if t == TEXT:
        return "t"
    if isinstance(t, Ref):
        return "r"
    if isinstance(t, List):
        return "L" if isinstance(t.item, Ref) else "T" if t.item == TEXT else "l"
    if isinstance(t, Pairs):
        return "l"
    raise TypeError(t)


def _target(t):
    """The entity a handle result or argument refers to."""
    if isinstance(t, Ref):
        return t.entity
    if isinstance(t, List) and isinstance(t.item, Ref):
        return t.item.entity
    return None


# A guest leads one side of a battle and is not in the game's list of heroes.
# These would look the hero up there and change somebody else.
resident = {"hasten", "townPortal", "offerTroops", "detach", "teleport", "select", "dismiss", "patrol", "row", "portray",
            "fight", "appoint", "enlist", "renew", "specialize", "offer", "giveWay", "addExperience",
            "winOver"}


def _guests(m):
    """What a command checks before it does something to a hero of the map."""
    out = ""
    if m.kind in ("command", "set"):
        if m.entity == "Hero" and m.name in resident:
            out += "if (c.id >= kNumHeroes) return guest(c); "
        if m.entity in ("Game", "Town", "Object", "Piece", "Hero"):
            out += "".join(f"if (c.args[{i}] >= kNumHeroes) return guest(c); "
                           for i, (_, t) in enumerate(m.args) if _target(t) == "Hero")
    return out


def shared_header():
    """Ids and the call record. The game, the DLL and the linker share it."""
    out = ["// Generated by era/world.py. One gate carries every read and command.",
           "#ifndef ERA_WORLD_H", "#define ERA_WORLD_H", "#pragma pack(push, 4)",
           "namespace Era {", "namespace World {",
           "enum Kind { " + ", ".join("Kind" + name for name in entities) + ", KindCount };",
           "enum Op {"]
    out.extend(f"    {m.op}," for m in members)
    out.extend(["    OpCount", "};",
                "// The script's feature is borrowed for the call. `reply` carries a text",
                "// result, or the reason when the game refuses or faults.",
                "struct Call {",
                "    int op, id;",
                "    int args[8];",
                "    int argc;",
                "    const char* text;",
                "    const char* more;",
                "    int list[64];",
                "    int listc;",
                "    const char* feature;",
                "    int preview;",
                "    char reply[4096];",
                "    int outc;",
                f"    int out[{results}];   // only the first outc mean anything",
                "};",
                "enum Answer { Fault = -1, Refused = 0, Done = 1 };",
                "}", "}", "#pragma pack(pop)", "#endif"])
    return out


def game_prototypes():
    """The members the game implements by hand, one function each."""
    out = ["// Generated by era/world.py. Included by include/Game/era_world_impl.h."]
    for m in members:
        if m.entity == "Rules" and m.kind in ("get", "set"):
            continue
        cpp = entities[m.entity].cpp
        subject = f"{cpp}& self, " if cpp else ""
        out.append(f"int {m.function}({subject}Call& c);")
    return out


def game_dispatch():
    """The switch that finds the subject of a call before calling its member."""
    out = ["// Generated by era/world.py. Included once by src/Game/era_world_api.cpp.",
           "static int dispatchMember(Call& c)", "{", "    switch (c.op) {"]
    for m in members:
        cpp = entities[m.entity].cpp
        if m.entity == "Rules" and m.kind in ("get", "set"):
            verb = "assignSetting" if m.kind == "set" else "readSetting"
            stem = m.name[0].upper() + m.name[1:]
            out.append(f"    case {m.op}: return {verb}(c, Setting{stem});")
        elif cpp:
            lift = "const Uncovered site(self); " if m.entity == "Object" and m.name in beneath else ""
            out.append(f"    case {m.op}: {{ {cpp}* self = find{m.entity}(c.id); "
                       f"if (!self) return gone(c, \"{m.entity}\"); {_guests(m)}{lift}return {m.function}(*self, c); }}")
        else:
            out.append(f"    case {m.op}: {_guests(m)}return {m.function}(c);")
    out.extend(["    default: return fault(c, \"unknown game call\");", "    }", "}"])
    return out


def check_switches():
    """Every setting has a row in switches.tsv, so that a mechanic the engine
    still implements cannot hide behind a new switch. See PORTING.md."""
    lines = Path(__file__).with_name("switches.tsv").read_text(encoding="utf-8").splitlines()[1:]
    listed, known = {line.split("\t")[0] for line in lines}, {s.name for s in settings}
    if listed != known:
        raise ValueError(f"era/switches.tsv lacks {sorted(known - listed)} and lists the unknown {sorted(listed - known)}")


def settings_header():
    """The numbers of the settings, apart from the members: a new member of
    a handle does not touch the engine files that ask for a setting."""
    check_switches()
    return ["// Generated by era/world.py.", "#ifndef ERA_RULE_SETTINGS_H", "#define ERA_RULE_SETTINGS_H",
            "namespace Era {", "namespace World {", "enum Setting {",
            *(f"    Setting{s.name[0].upper() + s.name[1:]}," for s in settings),
            "    SettingCount", "};", "}", "}", "#endif"]


def setting_rows():
    """The table of `game.rules` for the game and for the linker."""
    return ["// Generated by era/world.py: the name, the range and the start of each setting."] + [
        f'{{"{s.name}", {s.low}, {s.high}, {s.start}, {int(s.switch)}}},' for s in settings]


def runtime_members():
    """What the runtime needs to turn a field access into a call."""
    out = ["// Generated by era/world.py.",
           "constexpr const char* kindNames[] = { " + ", ".join(f'"{name}"' for name in entities) + " };",
           "constexpr Member members[] = {"]
    kinds = list(entities)
    for m in members:
        args = "".join(_shape(t) for _, t in m.args)
        target = _target(m.result)
        refs = [str(kinds.index(_target(t))) if _target(t) else "-1" for _, t in m.args]
        refs += ["-1"] * (8 - len(refs))
        out.append(f'    {{World::Kind{m.entity}, "{m.name}", World::{m.op}, MemberKind::{m.kind.capitalize()}, '
                   f'"{args}", \'{_shape(m.result)}\', {kinds.index(target) if target else -1}, '
                   f'{{{", ".join(refs)}}}}},')
    out.append("};")
    return out


def _argument(t):
    """A list of numbers or a flag may be left out, the rows of a dialog may
    not. A handle or a list of texts may be left out if it says so."""
    spare = t == BOOL or (isinstance(t, (Ref, List)) and t.optional) or isinstance(t, Pairs) or (isinstance(t, List) and t.item != TEXT)
    return _luau(t, False) + ("?" if spare else "")


def _luau(t, optional=True):
    if t is None:
        return "boolean"
    if t == INT or isinstance(t, By):
        return "number"
    if isinstance(t, Domain):
        return "C." + t.name
    if isinstance(t, Pairs):
        return "{number}"
    if t == BOOL:
        return "boolean"
    if t == TEXT:
        return "string"
    if isinstance(t, Ref):
        return t.entity + ("?" if optional and not t.always else "")
    if isinstance(t, List):
        return "{" + _luau(t.item, False) + "}"
    raise TypeError(t)


def declarations():
    """The Luau types of `require("../api/world")`."""
    out = ["--!strict", "-- Generated by era/world.py. Do not edit.",
           "-- A handle is valid during the call that received it. Save numbers, not handles.",
           'local C = require("./catalog")']
    for name, e in entities.items():
        out.extend([f"-- {e.doc}", f"export type {name} = {{"])
        mine = [m for m in members if m.entity == name]
        writable = {m.name for m in mine if m.kind == "set"}
        for m in mine:
            if m.kind == "set":
                continue
            out.append(f"    -- {m.doc}")
            if m.kind == "get":
                access = "" if m.name in writable else "read "
                out.append(f"    {access}{m.name}: {_luau(m.result)},")
            else:
                args = "".join(f", {arg}: {_argument(t)}" for arg, t in m.args)
                out.append(f"    read {m.name}: (self: {name}{args}) -> {_luau(m.result)},")
        out.append("}")
    out.extend(["export type World = {read game: Game, read ui: UI}",
                "-- The runtime supplies the implementation in the sandbox.",
                "return (nil :: unknown) :: World", ""])
    return "\n".join(out)


def manifest():
    """Everything that changes the compiled interface, for the schema marker."""
    return "\n".join(shared_header() + setting_rows() + runtime_members()).encode()
