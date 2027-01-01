"""Define the bounded game records used by the engine, runtime and Luau SDK.

A game event consists of a snapshot and a proposed result. Both the DLL
and the Luau declarations derive each field and its bounds from here.
"""
from dataclasses import dataclass
from pathlib import Path
import argparse
import hashlib
import json

from domains import (
    ABOUT_PICTURE, BUILDING, COLOR, CREATURE, CREATURE_ROWS, FACTION, FLAG, FRAME, GROUND, HERO, HEX, ID, ITEM, KEY, LAYER, MASTERY, OBJECT,
    PICTURE, PLACE, PRIMARY, REPLY, RESOURCE, SCREEN_SIDE, SIDE, SKILL, SKILL_OFFER, SPELL, STANCE, STEP, SUBTYPE, TERRAIN,
    TOWN_DWELLING, WEEKDAY, By, domains, missing)


@dataclass(frozen=True)
class Range:
    """A number. If it names something, `kind` is the domain of the name, see
    era/domains.py. Without one it measures something."""
    low: int
    high: int
    kind: object = None


@dataclass(frozen=True)
class Text:
    capacity: int


@dataclass(frozen=True)
class Array:
    item: object
    length: int


@dataclass(frozen=True)
class Choice:
    names: str


@dataclass(frozen=True)
class Ref:
    """A handle to something in the game, see era/world.py. A script reads
    it as that entity, or as nothing when the game sends a negative number.
    With `always` the game never does, so a script need not check."""
    entity: str
    always: bool = False


records = {}
events = {}
action_events = set()
preview_events = set()
estimate_flags = {}


def record(name, /, **fields):
    assert name not in records
    records[name] = fields
    return name


def event(name, inputs, outputs, *, actions=False, preview=False):
    assert name not in events
    events[name] = (record(name, **inputs), record(name + "Result", **outputs))
    if actions:
        action_events.add(name)
    # A preview reads and changes nothing. The name of a flag of the event
    # makes only those calls previews that have it set.
    if isinstance(preview, str):
        assert inputs[preview] is bool, name
        estimate_flags[name] = preview
    elif preview:
        preview_events.add(name)


integer = Range(-2147483647, 2147483647)
wrapping = Range(-2147483648, 2147483647)
amount = Range(0, 1000000)
stock = Range(0, 2147483647)

# The stock of a player and a change of it, for src/Game/era_changes.cpp.
player = Range(-1, 7, COLOR)
record("Wallet", player=player, resources=Array(wrapping, 8))
record("ResourceDelta", change=Array(wrapping, 8))

mastery = Range(0, 3, MASTERY)


def named(kind):
    """Any number of a domain."""
    return Range(integer.low, integer.high, kind)


# A window ERM opens with IF, drawn by src/Game/era_window.cpp. "pictures" are
# the pictures of IF:N by their numbers there, none is -1. "start" is the row
# or picture that is marked at first, "images" are .pcx, .jpg or .bmp files with
# "hints" for the line below. A line of text has "title" above it, and buttons of
# its window have "caption". "wide" marks
# a message, question or popup of IF:N; without it they are those of IF:M and IF:Q.
# One with "zeros" writes "0" before the
# name of a creature without a number.
boxKind = Choice("none message question popup choose chooseOrCancel radio check line image creature")
boxItem = record("BoxItem", kind=Range(-1, 64, PICTURE), number=named(ABOUT_PICTURE))
box = record("Box", kind=boxKind, text=Text(1600), pictures=Array(boxItem, 8), start=Range(-1, 11),
             title=Text(128), caption=Text(128), line=Text(64), images=Array(Text(16), 4),
             hints=Array(Text(80), 4),
             rows=Array(Text(128), 12), marks=Array(bool, 12), count=Range(0, 12), cancel=bool, wide=bool, zeros=bool)
# "reply" is 1 for yes and 0 for no, the number of the picture or row from 1,
# and for a line of text 5, the number of its button, or -1 after Cancel.
record("BoxResult", reply=integer, line=Text(64), marks=Array(bool, 12))

# A window of the original mods, laid out by the template that
# src/Game/era_window.cpp lists under the same name. The script gets each click
# with the number of the item and changes the items. "values" stay with the
# window while it is open; the game reads them when it closes. A question in
# "box" comes back as the action "answer" with the same "mark". "move" is the
# mouse in a window that follows it, "outside" a click beside the window, and
# "x" and "y" are the mouse inside the window.
windowKind = Choice("town battlefield "
                    "nightTwo nightThree")
windowAction = Choice("open press release right wheel key answer move outside")
windowOp = Choice("text frame set clear color sprite picture player x y width height enable hint hotkey")
windowClose = Choice("stay accept cancel")
windowValues = Array(integer, 96)
windowChange = record("WindowChange", item=integer, op=windowOp, value=integer, text=Text(720))
# What happened in a window that C++ fills, and what changes in it.
record("Window", window=windowKind, action=windowAction, item=integer, steps=integer, x=integer, y=integer,
       shift=bool, ctrl=bool, alt=bool, player=player, subject=integer, name=Text(32),
       mark=integer, reply=integer, line=Text(64), marks=Array(bool, 12), values=windowValues)
record("WindowResult", values=windowValues, count=Range(0, 220), changes=Array(windowChange, 220), close=windowClose,
       sound=Text(24), mark=integer, box=box)
# The engine takes its switches and limits from the definitions of the
# features, at the start of a scenario and after every load. This is the
# place to set `game.rules` where a value depends on the scenario. The map
# and the saved fields are not there yet.
event("Configuring", dict(loading=bool), dict())
# What a rule changes in the game's tables, such as `game.rules:breed`, a speed
# or a trait, is not saved and lasts until the scenario ends or another game
# is loaded. This is the place to change it: on a new map when the player is
# about to see it, and after a load when the map, the saved fields and what is
# saved of the tables are there again. The additions of the week come later.
event("Ready", dict(loading=bool), dict())

creatureId = Range(-1, CREATURE_ROWS - 1, CREATURE)
gift = record("Gift", unit=creatureId, count=stock)

# A hero steps onto or against a map object. "Visiting" comes before the
# game's own visit and may take its place. "Visited" comes after it, also if
# a rule took its place. If the object was a band, "band" tells what became of
# it. A band that was beaten, has joined or has fled is gone from the map by
# then.
bandEnd = Choice("none beaten joined fled")
event("Visiting", dict(hero=Ref("Hero"), object=Ref("Object"), human=bool), dict(handled=bool))
event("Visited", dict(hero=Ref("Hero"), object=Ref("Object"), human=bool, band=bandEnd), dict())
# A hero is about to go through a gate, a monolith or a whirlpool, the
# "object", and to come out at the "exit". A rule can keep the hero here with
# "refused".
event("Crossing", dict(hero=Ref("Hero", always=True), object=Ref("Object", always=True), exit=Ref("Square", always=True),
                       human=bool), dict(refused=bool))
# A hero picks up an artifact, a pile or a campfire that nobody guards any
# more, or opens a chest. A rule can still change what "object" holds, for
# example its "amount". The first one that sets "handled" has given it in its
# own way. The object disappears from the map all the same.
event("Taking", dict(hero=Ref("Hero"), object=Ref("Object"), human=bool), dict(handled=bool))
# The troops of a hero are about to be drawn for a tavern: three stacks and
# the least and most of each. A creature of -1 stands for no stack. The army
# that a hero has when the map begins is not asked for.
event("HeroTroops", dict(hero=Ref("Hero")), dict(creature=Array(creatureId, 3), low=Array(Range(0, 32767), 3),
                                                 high=Array(Range(0, 32767), 3)), preview=True)
# The map is read and nothing is drawn yet: no hero has risen to a level and
# no tavern shows anybody.
event("MapRead", dict(), dict())
# Everybody has heroes and towns. This is the last moment to ask the person
# who starts the game how it shall be played. The map is not drawn yet.
event("SetupReady", dict(), dict())
# The first day is about to begin. The whole map is in place. The game still
# prepares things itself between the listeners, see beginMap.
event("MapPrepared", dict(), dict())
# A day dawns, before the first player's turn.
event("DayStarted", dict(), dict())
# A player's turn begins or ends. "first" marks the first turn of a day.
event("TurnStarted", dict(player=Ref("Player"), first=bool), dict())
event("TurnEnded", dict(player=Ref("Player")), dict())
# The game saves by itself when a person ends the turn. A rule can give the
# saved game another name than the one the game always uses.
event("Autosaving", dict(player=Ref("Player")), dict(name=Text(48)))
# A hero is about to take a step. The land ahead is already seen, the hero
# still stands on the old square and has not paid for the step. It is not
# taken if the hero is lost or taken elsewhere here.
event("Stepping", dict(hero=Ref("Hero"), here=Ref("Square"), ahead=Ref("Square")), dict())
# The game has drawn a new week and nothing has grown yet. In every town the
# dwellings of "creature" get five recruits more, or none do at -1. A rule
# can choose another one. Without "months" a new month brings no creature
# and no plague.
event("WeekDrawn", dict(creature=creatureId), dict(creature=creatureId, months=bool))
# A person is told about the new week or month. "text" starts as the game's
# own. "art" is the file of a large picture above it and "frame" one of its frames.
event("WeekAnnounced", dict(player=Ref("Player"), text=Text(700)),
      dict(text=Text(700), art=Text(16), frame=named(FRAME)), preview=True)
# A new week, once the towns, dwellings and sites of the map have grown and
# before its first day dawns. The month is new too if "game.week" is 1.
event("WeekStarted", dict(), dict())
# A player is out of the game. What was theirs still flies their flag.
event("PlayerLost", dict(player=Ref("Player")), dict())
# The game works out a number of a town. "value" starts as the game's own
# result and passes through every rule. "income" is the gold of a day.
# "growth" is what the dwelling "id", 0 to 13, breeds in a week. "conquest"
# is what the town is worth to the hero "id" of the computer, who may take it.
townNumber = Choice("income growth conquest")
event("TownNumber", dict(what=townNumber, town=Ref("Town"), id=named(By("what", {"growth": TOWN_DWELLING, "conquest": HERO})), base=integer),
      dict(value=integer), preview=True)
# The same for something on the map. "yield" is what a mine brings its owner in
# a day, of the resource "id". "growth" is the size of a band after a new
# week: "id" is the creature, "base" what the band has grown to, and "value"
# starts as what the game makes of it, never more than 4,000 for the first time.
# "steadfast" is 1 for a band that never flees, and "joins" is 1 if a band may
# join "hero" for nothing. "passes" is 1 if "hero" could go through a gate, a
# monolith or a whirlpool now. The search for a way asks it. "experience" is
# what a Learning Stone teaches "hero", before the skill Learning. "stance" is
# what the window of a band says that it would do when "hero" comes: 0 it
# flees, 1 it fights, 2 it joins for nothing, 3 it joins for gold.
objectNumber = Choice("yield growth steadfast joins passes experience stance")
aboutObject = named(By("what", {"steadfast": FLAG, "joins": FLAG, "passes": FLAG, "stance": STANCE}))
event("ObjectNumber", dict(what=objectNumber, object=Ref("Object", always=True), hero=Ref("Hero"),
                           id=named(By("what", {"yield": RESOURCE, "growth": CREATURE})), base=aboutObject),
      dict(value=aboutObject), preview=True)
# The computer asks what a visit is worth to its hero. "value" and the result
# start as the game's own estimate. At zero the hero does not go there.
event("Weighing", dict(hero=Ref("Hero"), object=Ref("Object"), value=integer), dict(value=integer), preview=True)
# A victory brings experience to the hero who leads the winners. "foe" led the
# other side, nothing for wild monsters and guards. "worked" tells of a battle
# of computers that the game only worked out.
event("VictoryExperience", dict(hero=Ref("Hero", always=True), foe=Ref("Hero"), attacker=bool, worked=bool, base=stock),
      dict(value=stock), preview=True)
# The player points at a map object or right-clicks it. The result starts
# as the game's own text, or empty where a right click opens a window instead.
# "hero" is the selected hero of that player, and "object" is the entrance
# where the object has one. A "label" stands over the map while Alt is held: a
# first line in braces, then the name. A popup can show up to four pictures, each
# a kind and a number as in dialogs. "fight" makes the pointer a sword.
glance = record("Glimpse", kind=Range(-1, 64, PICTURE), number=named(ABOUT_PICTURE))
event("Looking", dict(object=Ref("Object"), hero=Ref("Hero"), player=Ref("Player"), popup=bool, label=bool, text=Text(768)),
      dict(text=Text(768), pictures=Array(glance, 4), fight=bool), preview=True)
# Two heroes of one team meet, before they trade spells and troops. "hero"
# came to "other". "human" says that a person plays them.
event("HeroesMeet", dict(hero=Ref("Hero"), other=Ref("Hero"), human=bool), dict())
# The same two are done with trading.
event("HeroesMet", dict(hero=Ref("Hero"), other=Ref("Hero"), human=bool), dict())
# A person's hero casts a spell on the map. A rule can take it over with
# "handled". The hero has the spell and enough mana for the price in the book.
event("SpellCasting", dict(hero=Ref("Hero"), spell=Ref("Spell")), dict(handled=bool))
# A number of a hero's spell. On the map "cost" is in spell points and
# "movement" in movement points. In a battle "damage" is what one stack
# would take before its resistances. The value passes through every rule.
# "strength" is that damage before Sorcery, orbs and "specialty", which is what
# the hero's specialty adds to it. "payment" is what a hero gives for a spell in a battle at last, "quantity" how
# many pits of Quicksand, rounds of a Force Field or elementals the spell makes,
# and "creature" which of them it calls. For a "quantity" of creatures "base" is
# the creature. "power" and "rank" are those of the caster. "ordered" tells a
# spell that a hero casts from one of an artifact or a creature. "effect" and
# "force" are the numbers of the spell table for the time that a hero casts the
# spell in a battle, see `spell:effect` and `spell.force`. The computer and the
# lines of help ask for the "effect" as well, without "ordered", of the hero
# whose troops act. "mass" is 1 if an expert's spell reaches the whole army,
# "radius" how far a Berserk does, and "open" 0 for a spell that a hero cannot
# cast in this battle now. "price" is what the spell book asks for a spell,
# before troops and the multiplier of the map change it. It is what a battle
# takes, while the map takes the game's own.
spellNumber = Choice("cost movement damage strength specialty payment quantity creature effect force mass radius open price")
aboutSpell = named(By("what", {"creature": CREATURE, "mass": FLAG, "open": FLAG}))
event("SpellNumber", dict(what=spellNumber, hero=Ref("Hero"), spell=Ref("Spell"), base=aboutSpell,
                          power=integer, rank=mastery, ordered=bool),
      dict(value=aboutSpell), preview=True)
# A person opens the menu behind a hero's experience icon. A rule with an
# offer gives it a title. Its ServiceChosen runs when the person picks it.
event("HeroServices", dict(hero=Ref("Hero")), dict(title=Text(100)), actions=True, preview=True)
event("ServiceChosen", dict(hero=Ref("Hero")), dict(), actions=True)
# A hero takes a place in a player's tavern. The troops are already drawn.
event("HeroOffered", dict(hero=Ref("Hero"), player=Ref("Player")), dict())
# A hero leaves the service of a player: beaten, dismissed or "fled" to the
# tavern after a retreat or a surrender.
event("HeroLeft", dict(hero=Ref("Hero"), player=Ref("Player"), fled=bool), dict())
# A band on an explicit march has reached its destination.
event("BandArrived", dict(object=Ref("Object", always=True), destination=Ref("Square", always=True),
                          player=Ref("Player", always=True)), dict())
# A band that wanders over the map has reached a hero and attacks now.
event("BandStrikes", dict(object=Ref("Object", always=True), hero=Ref("Hero", always=True), human=bool), dict())
# The game is about to put something about a hero into words. "class" is the
# name of the class, which starts empty for the game's own and has 35
# characters at most. "specialty" describes one that a rule gave: the title
# starts as the name of the skill, spell, creature or resource it is about.
# "specialtyNote" is what a click on the specialty tells, with the game's own
# text at first. "skill" is the name of the skill "id" on the screens of this
# hero.
heroText = Choice("class specialty specialtyNote skill")
event("HeroText", dict(what=heroText, hero=Ref("Hero", always=True), id=Range(-1,27,SKILL)),
      dict(title=Text(80), text=Text(1400)), preview=True)
# A hero is given experience. "amount" is all of it and "kept" what is left
# under the level limit of the map. "battle" tells that the hero is in a
# battle or has just come out of it.
event("ExperienceEarned", dict(hero=Ref("Hero", always=True), amount=stock, kept=stock, battle=bool), dict())
# A hero has reached a level. What it brings comes next. "setup" is a level of the starting experience, before the
# first day. A note is one more line in the level window.
event("LevelGained", dict(hero=Ref("Hero", always=True), level=integer, setup=bool), dict(note=Text(80)))
# The game has drawn a "primary" skill for the level and is about to draw the
# two secondary skills. A rule can take another primary skill, or -1 for none,
# when the window shows "words" instead. An offer of -2 leaves the draw to the
# game and -1 stays empty, see "hero:mayLearn". With "handled" the rule has
# given the hero everything that the level brings.
event("LevelOffered", dict(hero=Ref("Hero", always=True), level=integer, setup=bool),
      dict(primary=Range(-1,3,PRIMARY), offers=Array(Range(-2,27,SKILL_OFFER),2), words=Text(128), handled=bool))
# The level is done. "skill" is the secondary skill it brought, -1 for none,
# and "more" the levels that follow at once.
event("LevelSettled", dict(hero=Ref("Hero", always=True), level=integer, setup=bool, skill=Range(-1,27,SKILL), more=stock), dict())
# The game looks whether a hero has reached another level: after a visit, a
# battle or anything else that may have brought experience. "hero.experience"
# has it already, and the limit of the map holds. "gained" is what came since
# the last look, zero when nothing did. It is negative where the author of a
# map replaces what the hero had. "setup" is before the first day.
# "LevelGained" follows for each new level.
event("Learned", dict(hero=Ref("Hero", always=True), gained=integer, setup=bool), dict())
# A hero has put an artifact on or, without "on", taken it off, by whatever
# way. It is in its "place" already, 1 to 19, or gone from there. "battle"
# tells that this is equipment for the length of a fight. What the victor
# takes from the beaten is not. A rule that listens must not dress the hero.
event("Equipped", dict(hero=Ref("Hero", always=True), artifact=Range(0,170,ITEM), place=Range(1,19,PLACE), on=bool, battle=bool), dict())
# A town is about to pay for a building that it can have today. Its owner may
# lack something for the price, and a rule can still give it. Without it the
# town builds nothing.
event("Constructing", dict(town=Ref("Town", always=True), building=named(BUILDING)), dict())
# A town has paid for a building, which stands now. Neither a boat nor what
# the map or a rule gives a town counts.
event("Constructed", dict(town=Ref("Town", always=True), building=named(BUILDING)), dict())
# The game works out what a hero makes of the troops, for a battle or a
# window. The result starts with the creature's own numbers. The hero's
# skills come on top. "specialty" means that the hero's specialty covers this
# creature, "battle" that they take their place on a battlefield, which a
# reinforcement and a change of shape do as well. A rule that sets "replaced"
# drops the game's bonus for a specialty that grows with the level.
event("TroopStats", dict(hero=Ref("Hero"), creature=Ref("Creature"), specialty=bool, battle=bool),
      dict(attack=integer, defense=integer, speed=integer, health=integer, low=integer, high=integer, replaced=bool),
      preview=True)
# A person opens the window of a town's dwelling, where two forms of a
# creature are for hire, "creature" the better one. A rule can put a third
# kind into it. "Enlisted" tells how many of that kind were hired.
event("Enlisting", dict(town=Ref("Town", always=True), creature=creatureId), dict(extra=creatureId, stock=Range(0,32767)))
event("Enlisted", dict(town=Ref("Town", always=True), creature=creatureId, count=stock), dict())
# A town is about to change hands. Both owners are still as before.
# "gift" is a handover, not a conquest. "hero" is the one who takes it.
event("TownCaptured", dict(town=Ref("Town"), former=Ref("Player"), incoming=Ref("Player"), hero=Ref("Hero"),
                           visible=bool, gift=bool), dict())

# A battle. "BattleSetup" comes when both armies stand on the field,
# "BattleStarted" after the tactics phase, before anybody has acted.
# "StackEntered" is a summons, a clone or a reinforcement.
theBattle, aStack = Ref("Battle", always=True), Ref("Stack", always=True)
event("BattleSetup", dict(battle=theBattle), dict())
# The place of a battle is known, and its picture is about to be chosen.
# "rival" is the hero who defends, and "town" is under siege. "ground" is the
# magical ground, -1 for none. The results start as the game's own: "terrain"
# is what the armies fight on, and without "machines" no war machine comes
# along. "picture" is a .pcx file to show in place of the game's own, which an
# empty text keeps.
event("FieldChosen", dict(square=Ref("Square", always=True), rival=Ref("Hero"), town=Ref("Town"),
                          terrain=Range(0,9,TERRAIN), ground=Range(-1,9,GROUND), quick=bool),
      dict(terrain=Range(0,9,TERRAIN), ground=Range(-1,9,GROUND), picture=Text(24), machines=bool), preview=True)
# The field is about to get its obstacles. With "own" the rules have laid it
# themselves and the game adds none. Without "tactics" nobody arranges the
# troops before the battle.
event("FieldLaid", dict(battle=theBattle), dict(own=bool, tactics=bool))
# Two armies are about to fight, before all else. "people" is the number of
# sides that a person plays and "empty" tells of an army without troops.
# "mode" is how the person's side starts: "manual", quickly with the hero's
# "spells" or to "conserve" the mana, or a "menu" that asks. It begins as the
# player's own setting in "preference". "quick" overrides only whether the
# battle is shown. "army" are the attacker's troops and "foe" the defender's.
# The game works out a battle between computers on paper. A rule whose
# creatures or heroes would change it sets "play" for a real one, unseen.
# "decided" gives a battle against nobody to the side with troops.
startMode = Choice("keep manual spells conserve menu")
event("Engaging", dict(attacker=Ref("Hero"), defender=Ref("Hero"), attackingPlayer=Ref("Player"),
                       defendingPlayer=Ref("Player"), army=Ref("Army", always=True),
                       foe=Ref("Army", always=True), people=Range(0,2), empty=bool, tutorial=bool,
                       remote=bool, preference=startMode),
      dict(mode=startMode, quick=Choice("keep yes no"), play=bool, decided=bool))
# A hero goes into a fight, when both armies are complete and the map still
# shows, and has come out of it. This is the only pair around a fight. It is
# called for the attacker and then for the defender, in a battle and also when
# the game works a fight between computers out on paper. A fight that a rule
# of "Engaging" decides has no "HeroFights".
#
# "side" is 0 for the attacker. "opponent" and "enemy" are the hero and the
# player of the other side, nothing for wild monsters and the guards of a
# site, and "foe" are its troops. "player" is whose side it is, also after a
# beaten hero has left the service. "object" is the band, bank or town that is
# fought over, nothing for a fight that comes to the hero. "human" says that a person takes part and "bank" that the
# guards hold a creature bank. A guest, see "hero.guest", hears of the fight
# too, but the leader of a band has left before "HeroFought". Who led the army
# for another hero, see "hero.standsFor", hears of the end last, also a victor.
#
# "HeroFought" comes when the survivors are back on the map. The victor hears
# of it first. A beaten hero hears of it when all that the fight brings is
# paid, and then serves nobody and has "escaped" to a tavern or is off the map
# for good. "army" is what stood in the hero's seven places before the fight
# and "mana" what the hero had then.
aFight = dict(hero=Ref("Hero", always=True), opponent=Ref("Hero"), player=Ref("Player"), enemy=Ref("Player"),
              side=Range(0,1,SIDE), object=Ref("Object"), foe=Ref("Army", always=True), human=bool, bank=bool)
event("HeroFights", aFight, dict())
event("HeroFought", dict(aFight, won=bool, escaped=bool, mana=stock, army=Array(gift,7)), dict())
event("BattleStarted", dict(battle=theBattle), dict())
event("RoundStarted", dict(battle=theBattle), dict())
event("StackEntered", dict(battle=theBattle, stack=aStack), dict())
# A stack has just got the numbers of its creature and its hero: as the
# armies take the field, before other rules change anything, and with "again"
# after a change of its shape. A stack that joins later comes with
# StackEntered instead.
event("StackFormed", dict(battle=theBattle, stack=aStack, again=bool), dict())
# Once a round a stack's turn comes up. Fear, bad morale or a spell can take
# it away before "StackTurn", when the stack acts.
event("StackReady", dict(battle=theBattle, stack=aStack), dict())
# "again" is a second turn in one round: good morale or the end of a wait.
event("StackTurn", dict(battle=theBattle, stack=aStack, again=bool), dict())
# An order is given to a stack and later has been carried out. "target" is
# who stands on the hex. A rule may take the order back before with
# "cancel". The stack then keeps its turn, or loses it if the computer gave
# the order or if the rule sets "lose". A hero's spell that is taken back
# still was the hero's spell for this round, and the stack always goes on.
#
# "Aiming" comes when nothing can take the order back any more. A rule can
# turn a shot to another stack, whose number it writes into "aim", or put
# another spell in place of the hero's. The hero pays for the new one. The
# game ignores a spell that the hero could not cast there. With "miss" the
# stack goes where it was sent and strikes nobody.
fieldOrder = Choice("none spell move defend retreat surrender melee shoot wait wall creatureSpell heal skip ability")
event("Ordering", dict(battle=theBattle, stack=Ref("Stack"), order=fieldOrder, spell=Range(-1,80,SPELL),
                       hex=Range(-1,186,HEX), target=Ref("Stack"), computer=bool), dict(cancel=bool, lose=bool))
event("Aiming", dict(battle=theBattle, stack=Ref("Stack"), order=fieldOrder, spell=Range(-1,80,SPELL),
                     hex=Range(-1,186,HEX), target=Ref("Stack")), dict(aim=named(ID), spell=Range(-1,80,SPELL), miss=bool))
event("Ordered", dict(battle=theBattle, stack=Ref("Stack"), order=fieldOrder, spell=Range(-1,80,SPELL),
                      hex=Range(-1,186,HEX), target=Ref("Stack")), dict())
# A special order of the stack whose turn it is. The game asks what it could
# do to a stack that the player points at, "alternate" with Shift held, and
# for the computer what it could do to every stack. "hover" is the line that
# describes it, none for no order. The highest "value" is what the computer
# does. "Performing" carries the order out and says so with "handled".
event("Proposing", dict(battle=theBattle, stack=aStack, target=aStack, alternate=bool, computer=bool),
      dict(hover=Text(256), cursor=Choice("cast sacrifice heal"), value=stock), preview=True)
event("Performing", dict(battle=theBattle, stack=aStack, target=aStack, alternate=bool, computer=bool),
      dict(handled=bool))
# One blow or volley: "attack" by order, "preempt" before it, "reply" to it
# or an "extra" one. "strike" counts them and "hex" is where it is aimed.
# "landed" means it cost health, "lost" how much, and "base" is the damage that
# was rolled, before all bonuses. "silence" keeps the target from striking back.
blowRole = Choice("attack preempt reply extra")
event("Attacking", dict(battle=theBattle, source=aStack, target=aStack, hex=Range(0,186,HEX), ranged=bool,
                        role=blowRole, strike=stock), dict())
# A blow or a shot has cost a stack health, "lost" of it. It comes at once for
# every stack that is reached, before the blow goes on and "Attacked" tells of
# it as a whole. "beside" is a stack that the blow was not aimed at, such as
# the one behind the target of a breath.
event("Struck", dict(battle=theBattle, source=aStack, target=aStack, ranged=bool, beside=bool, role=blowRole,
                     lost=stock), dict())
# The keep or a tower of a town shoots, before the shot counts.
event("TowerShot", dict(battle=theBattle, target=aStack), dict())
event("Attacked", dict(battle=theBattle, source=aStack, target=aStack, ranged=bool,
                       role=blowRole, strike=stock, killed=stock, lost=stock, landed=bool, base=stock), dict(silence=bool))
# Damage of a blow, a shot or a spell, once for each stack it reaches.
# "magic" tells a spell from a blow. Then "source" is the stack that casts it
# by order. "beside" is a stack that the order was not aimed at. "base" is the
# damage before resistances and "amount" what other rules have made of it. The
# game also asks for the forecast that a player sees and for the computer's plans.
# Then "estimate" is set and a rule can neither change anything nor draw.
# "role" is that of the blow. A blow or shot that is "blocked" does not even
# wake its target, and nothing that a hit brings comes of it.
event("Damaging", dict(battle=theBattle, source=Ref("Stack"), target=aStack, hero=Ref("Hero"),
                       spell=Range(-1,80,SPELL), magic=bool, ranged=bool, beside=bool, base=stock,
                       estimate=bool, role=blowRole),
      dict(amount=stock, blocked=bool), preview="estimate")
# Damage reaches a stack, after everything that changes it. "blocked" holds
# all of it off, a smaller "amount" a part.
event("Landing", dict(battle=theBattle, stack=aStack), dict(amount=stock, blocked=bool))
# A wounded stack begins its turn. "amount" is the health that its first
# creature gets back, more than zero if its kind or its hero heals it.
event("Regenerating", dict(battle=theBattle, stack=aStack), dict(amount=stock))
# Creatures of a stack have died. The stack has fallen when none is left.
# "source" is the stack whose blow it was.
event("TroopsLost", dict(battle=theBattle, stack=aStack, source=Ref("Stack"), count=stock), dict())
spellCaster = Choice("hero creature artifact scroll")
event("SpellCast", dict(battle=theBattle, spell=Range(0,80,SPELL), hex=Range(-1,186,HEX), side=Range(0,1,SIDE),
                        caster=spellCaster, hero=Ref("Hero"), source=Ref("Stack"),
                        rank=mastery, power=stock), dict())
# A hero's or a creature's spell is about to strike the one enemy that it was
# aimed at. "taker" is the stack that it strikes. Another number lets that one
# take it, if the spell could be aimed there and the stack has its wits.
# "mirror" is a stack of the caster's side to which the taker throws the spell
# back, -1 for none. "side" is the caster's.
event("SpellReaches", dict(battle=theBattle, spell=Range(0,80,SPELL), side=Range(0,1,SIDE),
                           caster=spellCaster, target=aStack),
      dict(taker=named(ID), mirror=named(ID)))
# A spell lies on a stack from now on, or lies on it longer or stronger than
# before. "hero" is who cast it, nothing for a creature, an artifact or a rule.
event("SpellTook", dict(battle=theBattle, stack=aStack, spell=Range(0,80,SPELL), rank=mastery, hero=Ref("Hero")), dict())
# A spell is about to leave a stack, because its time is over, because it was
# dispelled or because the stack has fallen.
event("SpellLeft", dict(battle=theBattle, stack=aStack, spell=Range(0,80,SPELL), rank=mastery), dict())
# The game loads the picture of a spell that a hero or a creature casts.
# "sprite" is a .def file and starts as the game's own.
event("SpellPicture", dict(battle=theBattle, spell=Range(0,80,SPELL)), dict(sprite=Text(24)), preview=True)
# The game works out a number of a stack. "replies" is how often it can
# strike back in a round. "defense" is what meets a blow or a shot of
# "other", and "range" how far it shoots at "other" with full strength.
# "rounds" is how long the "spell" of a hero will last on it. "worth" is
# what it adds to the strength of its side for a computer that thinks of
# retreat.
# "armor" is what a blow of "other" leaves of that defense. "hatred" is the
# percentage of damage that the stack adds against "other". "stare" and
# "doubleBlow" are chances in percent, and "parry" is what defending adds.
# "resistance" is the percentage of "spell" that fails, "keepsSpells" more
# than zero if "spell" cannot dispel anything, and "spellDamage" what the
# damage "base" of "spell" does. "friendly" tells who casts it.
# "morale" is its morale, before a Spirit of Oppression takes away what is good
# of it. "answer" is 1 if it strikes back at a blow of "other", or with "ranged" at a shot,
# 2 if it does so before the blow, and 0 if not. It does so only while it has
# "replies" left. "blows" is how many blows or shots at "other" one order brings
# beyond those of its kind. "luck" is its luck, "failure" the percentage of
# "spell" that fails in the end, after the resistance of its hero, and
# "reflection" what a Fire Shield does to it for a blow of its own.
# Other rules may have changed the value already.
stackValue = named(By("number", {"answer": REPLY, "keepsSpells": FLAG}))
event("StackNumber", dict(battle=theBattle, stack=aStack,
                          number=Choice("replies defense range rounds worth armor hatred stare doubleBlow parry "
                                        "resistance keepsSpells spellDamage morale answer blows luck failure reflection"),
                          base=stackValue,
                          other=Ref("Stack"), ranged=bool, spell=Range(-1,80,SPELL), friendly=bool),
      dict(value=stackValue), preview=True)
# The battle is decided and the survivors still stand. If the player fights
# it again, what rules did to heroes, players and saved fields is undone.
event("BattleEnded", dict(battle=theBattle, winner=Range(-1,1,SIDE), retreat=bool, surrender=bool), dict())
# The victor has taken the artifacts of a defeated hero who did not get away.
# The game leaves the war machines behind. "trophies" are artifacts that the
# player sees among the spoils because a rule handed them over.
event("Looting", dict(winner=Ref("Hero", always=True), loser=Ref("Hero", always=True)),
      dict(trophies=Array(Range(-1,170,ITEM), 4)))


editCommand = Choice("close toggle hero town more troops training gear experience bonus spells primary skills owner resources report luck morale movement mana building slot reveal hide scroll levels ranks roster selectHero selectPlayer machines book commander henchman items map tools battle day terrain event fastBuild teleport place inspect multicast damage coordinates passability clear activate deactivate scanner chooseTool selectTown removeAll spellsAll maxMachines limit artifactsAll next reset commandClass commandPower commandLevel commandAbility commandGear henchUnit henchLevel henchRank henchBanner skillTable clearSkills spellTable stack victories center")
# Every offer describes one whole stack. Slot 0..6 is the garrison,
# 7..13 the visitor. A target of -1 cannot be bought in this town.
screen = Choice("adventure battle hero meeting town recruit hall kingdom options guild townMenu battleMargin spellbook dialog")
# Normalize host input before invoking a rule. Slot numbering starts at
# zero within the named control. Only a digit has a number, only a placed
# extension control has a button name. Logical keys never carry scan codes.
screenRole = Choice("none button map kingdom adventureOptions systemOptions nextHero endTurn "
                    "heroPortrait heroLocator townLocator portrait name classLabel artifact backpack spellbook "
                    "backpackArrow backpackView army primary experience experienceIcon mana luck morale specialty specialtyLabel "
                    "questLog garrison visitor garrisonSlot visitorSlot general surrender guild enemyHero "
                    "movementBar manaBar building date guilds training hall fort income growth scenery crest field "
                    "skill skillLabel background spell")
# The game works out a number that depends on a hero. "value" starts as its
# own result and ends as what the rules make of it. "base" is what the
# number is measured by, "id" the creature it is about and "amount" how many
# of them act.
#   health        hit points of a creature under the hero, before items add to them
#   healthBonus   what the hero's items add to that, by "base"
#   speed         hexes that a creature moves in a battle
#   necromancy    percentage of the fallen that rise, before items and specialty
#   tentLow       the least and
#   tentHigh      the most that "amount" First Aid Tents heal
#   towerDamage   a hit of the towers that the hero defends
#   moatDamage    the same for the moat
#   vortexMana    the spell points a hero has after the Mana Vortex of the town "id"
#                 worked by itself, which it does if this is more than before
#   movement      movement points for a day on land
#   sailing       the same at sea
#   maxMana       spell points that the hero recovers to
#   nightMana     what one night without a Mage Guild brings back
#   tents         how many First Aid Tents go into a battle, except against a creature bank
#   marchSpeed    the speed that counts for a day's march, that of the slowest troops
#   resistance    percentage that the troops gain against the spells of the hero "id"
#   spellDiscount the spell points that troops save the hero, for the spell "id"
#   ransom        the gold that a creature "id" counts for in the price of a surrender
#   sacrifice     the hit points that the spell Sacrifice brings back
#   mastery       the rank, 0 to 3, with which the hero casts from a school of
#                 magic. "id" is the skill
#   diplomacy     the rank that monsters respect
#   renown        the strength that others see in the hero's army
#   navigation    percentage that the skill adds to the movement at sea
#   boarding      movement left after boarding or landing, by itself none
#   fallen        the side whose fallen rise for a victor, at first the other
#                 one. "id" is the hero's own side
#   towerShots    how often the arrow towers of a siege shoot in their turn. The
#                 game asks for the defender first and then for the attacker,
#                 with the hero's own side in "id"
#   eagleEye      percentage to learn the spell "id" of an enemy hero, 0 if the
#                 hero could not
#   march         movement points on land for the speed of the troops, before
#                 any skill or artifact
#   longRange     hexes beyond the usual ten that shooters reach undiminished
#   factions      as how many factions the troops count for their morale
#   teaching      the highest level of spells that the hero teaches another
#   raised        the creature that Necromancy raises, -1 for the game's choice
#   raising       the share of the fallen that rises in the end, in millionths
#   specialty     what the hero's specialty makes of "base": the whole number of
#                 a skill, or what it adds to a spell. "id" is its subject
#   company       what fights beside the hero's troops is worth to the
#                 computer. With any the hero defends a town without troops
#   aim           above 0 a person aims the hero's Ballista
#   battlePower   what a battle adds to the hero's Power, asked as it begins, 0 to 249
#   step          movement points of one step over the surface "id" with the
#                 rank "amount" of Pathfinding: 0 to 9 a ground of the catalog,
#                 10 to 12 a road of dirt, gravel or stone. "hero" can be
#                 nothing. The game keeps the answer until the level, the
#                 specialty, that skill of the hero or a saved number changes
#   outsideTraining  the price of upgrades at a dwelling on the map, in percent of
#                 the ordinary one. By itself -1, as nobody trains there
#   skillCap      the highest rank that a new level can give the skill "id", at
#                 first 3 for Expert
#   joinedSkill   which of the joined machine skills a new level offers, at first
#                 the one the hero has or 0
#   bargain       percentage that the hero saves with the teachers and merchants of
#                 the map, at first none
#   rank          as what the skill "id" counts that the hero has learned up to
#                 Expert: 3, or 4 and 5. Not asked where `game.rules.skillRanks`
#                 lets heroes learn more than that
#   gearSkill     what the artifact "id" does for the primary skill "amount", 0 to 3,
#                 of its bearer, for the line that tells it. "base" is the
#                 artifact that would make room for it, -1 for none. "hero" can
#                 be nothing
heroNumber = Choice("health healthBonus speed necromancy tentLow tentHigh towerDamage moatDamage vortexMana "
                    "movement sailing maxMana nightMana tents marchSpeed resistance spellDiscount ransom "
                    "sacrifice mastery diplomacy renown navigation boarding fallen towerShots eagleEye "
                    "march longRange factions teaching raised raising specialty company aim step "
                    "outsideTraining battlePower skillCap joinedSkill bargain rank gearSkill")
heroSubject = By("what", dict(
    health=CREATURE, healthBonus=CREATURE, speed=CREATURE, vortexMana=ID, resistance=HERO, spellDiscount=SPELL, ransom=CREATURE,
    mastery=SKILL, fallen=SIDE, towerShots=SIDE, eagleEye=SPELL, step=STEP, skillCap=SKILL, rank=SKILL, gearSkill=ITEM))
heroAmount = By("what", dict(step=MASTERY, gearSkill=PRIMARY))
heroValue = dict(mastery=MASTERY, diplomacy=MASTERY, fallen=SIDE, raised=CREATURE, aim=FLAG, skillCap=MASTERY, rank=MASTERY)
event("HeroNumber", dict(what=heroNumber, hero=Ref("Hero"), id=named(heroSubject), amount=Range(0, stock.high, heroAmount),
                         base=named(By("what", dict(heroValue, gearSkill=ITEM)))),
      dict(value=named(By("what", heroValue))), preview=True)
# Troops stand in a town that may train them. "target" starts as the game's
# own answer, -1 for no training. "built" tells that the town has the
# upgraded dwelling for creatures of this level, whatever they are.
event("TrainingOffered", dict(town=Ref("Town"), creature=Ref("Creature"), built=bool),
      dict(target=creatureId), preview=True)
# A screen is being put together. `ui:button` adds a button to the hero,
# town or battle screen, `ui:row` a line to the System Options window.
event("ScreenOpened", dict(screen=screen, width=Range(0,4096), height=Range(0,4096),
                           player=Ref("Player"), hero=Ref("Hero"), town=Ref("Town")), dict())
# The player leaves a screen, which is still there. So far only the town
# screen tells it.
event("ScreenClosed", dict(screen=screen, player=Ref("Player"), town=Ref("Town")), dict())
# The player presses a key on a screen of the game, before the game acts on
# it. The first rule that sets "handled" takes it. "key" is one of the
# catalog's `key` list. "hero" and "town" are those the screen shows, or
# the selected hero on the adventure map.
event("KeyPressed", dict(screen=screen, key=Range(0,88,KEY), shift=bool, ctrl=bool, alt=bool,
                         player=Ref("Player"), hero=Ref("Hero"), town=Ref("Town")),
      dict(handled=bool))
# The player clicks something on a screen, before the game acts on it. The
# first rule that sets "handled" takes it. "slot" counts the places of one
# kind from zero, and for a secondary skill it is the skill. "button" names a
# button of a rule. "hero" or "town" is
# the one the item stands for, or the one the screen shows. A click on an
# explored part of the map has its "square" and the "object" that covers it.
# At a meeting an "artifact" belongs to the "hero" on whose side it lies.
# The hexes of a battle are its "field", with their numbers in "slot".
# A "skill" has its own number there. "background" is the empty part of the
# hero screen.
screenPlace = Range(-1, 186, By("item", {"skill": SKILL, "skillLabel": SKILL, "field": HEX, "primary": PRIMARY,
                                       "growth": TOWN_DWELLING, "backpackArrow": SCREEN_SIDE, "mana": SCREEN_SIDE}, ID))
event("Clicked", dict(screen=screen, item=screenRole, slot=screenPlace, button=Text(24),
                      right=bool, shift=bool, ctrl=bool, alt=bool,
                      player=Ref("Player"), hero=Ref("Hero"), town=Ref("Town"),
                      square=Ref("Square"), object=Ref("Object")),
      dict(handled=bool))
# The line below the screen, or with "popup" the box beside the mouse, is
# about to describe an item. The result starts as the game's own text,
# empty where the game says nothing. For "training", the line of the town
# about better troops, "id" is the creature and "amount" how many there are.
# The "growth" of a town has the place of the dwelling in "slot", 0 to 13.
# For a "spell" of the spell book "id" is the spell.
# On the "field" of a battle it is the line about the hex under the mouse, and
# with "popup" what the window of a stack tells about its abilities.
event("Describing", dict(screen=screen, item=screenRole, slot=screenPlace,
                         id=named(By("item", {"training": CREATURE, "spell": SPELL})), amount=integer, popup=bool,
                         player=Ref("Player"), hero=Ref("Hero"), town=Ref("Town"), text=Text(1400)),
      dict(text=Text(1400)), preview=True)
# The next three tell of a "stack" in battle, of a "troop" in an army or,
# without either, only of a kind of creature.
#
# The number of the troops is drawn: on the screen of a hero or a town and in
# the window of the creature. "marks" stand in a line of their own above it.
# A space keeps that line free.
event("CountShown", dict(creature=named(CREATURE), count=stock, stack=Ref("Stack"), troop=Ref("Troop")),
      dict(marks=Text(128)), preview=True)
# The larger window of a creature opens. An "idle" picture stands for
# something that the troops cannot do yet. With "details" the window has a
# button that leads to "Inspecting".
creaturePicture = record("CreaturePicture", file=Text(16), frame=stock, idle=bool, text=Text(768), hint=Text(512))
event("CreatureShown", dict(creature=named(CREATURE), count=stock, stack=Ref("Stack"), troop=Ref("Troop")),
      dict(pictures=Array(creaturePicture, 10), details=bool), preview=True)
# The person wants to see more than that window tells. With "popup" only for
# as long as the right button is down.
event("Inspecting", dict(creature=named(CREATURE), count=stock, stack=Ref("Stack"), troop=Ref("Troop"), popup=bool),
      dict(handled=bool))
# The player moves the slider of the split window. The troops of "source"
# would part into "left", who stay, and "right". `source:parted` tells the
# numbers that rules keep. "text" stands below the slider.
event("Splitting", dict(source=Ref("Troop", always=True), left=stock, right=stock), dict(text=Text(256)), preview=True)
# The troops of a place are about to be dismissed. They stay with "refused".
event("Dismissing", dict(troop=Ref("Troop", always=True)), dict(refused=bool))


# The level counts from 0. Only the trainer counts from 1, as the scripts do.
companion = record("Commander", status=Choice("absent alive dead"), faction=Range(0,8,FACTION),
                   level=Range(0,75), experience=integer, skills=Array(Range(0,5),6),
                   abilities=Range(0,32767), lessons=stock, equipment=Array(Range(-1,155,ITEM),6),
                   battles=Array(Range(0,32767),6),
                   # Power Stones: magic power, attack, defense, speed.
                   stones=Array(Range(0,100000),4),
                   # The next experience after a survived battle pays a Brute.
                   spoils=bool,
                   resistanceRank=Range(0,5))


# What the tools of developers show of a Henchman, see henchmen.luau.
hench = record("Henchman", unit=creatureId, status=Choice("new declined active dead"),
               experience=stock, stackXP=amount, banner=Range(-1,8,ID))

# One step of the WoG cheat menu or of TrainerX. The game shows the menu, asks
# for the text, looks the name up or changes one thing, and asks again.
# In the trainer "menu" is a window with round buttons, "value" the one that is
# marked, and "pick" one with a picture for each label. A caption that is "own"
# has its name and its right-click text from the script.
caption = record("Caption", kind=Range(-1,36), id=integer, own=bool, name=Text(80), text=Text(480))
event("EditDialog",dict(trainer=bool,command=editCommand,slot=Range(-1,6),index=integer,
        hero=named(HERO),level=integer,owner=named(COLOR),town=named(ID),active=bool,uses=stock,
        subject=Text(80),answer=Text(96),choice=Range(-1,10),
        x=integer,y=integer,z=named(LAYER),object=named(OBJECT),subtype=named(SUBTYPE),flags=Array(bool,6),
        month=integer,week=integer,day=integer,units=Array(creatureId,7),counts=Array(stock,7),
        asked=bool,agreed=Range(-1,1),ctrl=bool,alt=bool,shift=bool,popup=bool,
        found=integer,name=Text(96),owned=bool,book=Range(0,2),names=Array(Text(48),10),
        mana=integer,movement=integer,primary=Array(integer,4),stocks=Array(integer,8),
        skills=Array(Range(0,5,MASTERY),28),top=Range(3,5,MASTERY),faction=Range(0,8,FACTION),
        mithril=bool,officers=bool,helpers=bool,mills=bool,own=bool,color=Text(40),
        current=integer,holder=Range(0,8),recipient=Range(0,8),tool=Range(0,9),
        commander=companion,henchman=hench),
      dict(action=Choice("cancel menu text apply find confirm pick popup"),command=editCommand,index=integer,
           target=Text(96),value=integer,mode=Choice("add set remove"),title=Text(1600),
           prompt=Text(256),labels=Array(Text(80),10),options=Array(editCommand,10),
           ids=Array(integer,10),month=Range(0,65535),week=Range(0,4),day=Range(0,7,WEEKDAY),
           object=Range(0,231,OBJECT),subtype=Range(-1,65535,SUBTYPE),level=Range(0,6424),
           amount=stock,back=editCommand,notice=Text(400),log=bool,sound=Text(24),
           count=Range(0,5),pictures=Array(caption,5),failures=Array(Text(80),3)))


def cpp_type(t):
    if isinstance(t, str):
        return t
    if isinstance(t, Text):
        return "char"
    return "int"


# Short names in C++ for some choices. Any other choice is called after its
# variable here, or after its record and field.
def choice_prefixes():
    return dict((id(choice), prefix) for prefix, choice in (
                           ("Edit", editCommand), ("SpellNumber", spellNumber), ("HeroNumber", heroNumber), ("Target", screenRole),
                           ("Box", boxKind), ("WindowKind", windowKind), ("WindowAction", windowAction),
                           ("WindowChange", windowOp), ("WindowClose", windowClose),
                           ("TownNumber", townNumber),))


def choices_header():
    """Every choice, the names of the catalog that the engine lacks and its parts, for C++. The game never
    numbers a choice itself. An enum of its own takes its values from here, so
    that a choice which changes cannot leave a wrong number behind."""
    prefixes, done = choice_prefixes(), {}
    named = {id(value): name for name, value in globals().items() if isinstance(value, Choice)}
    def add(prefix, names):
        prefix = prefix[0].upper() + prefix[1:]
        if done.setdefault(prefix, names) != names:
            raise ValueError(f"two choices would be called {prefix} in C++")
    for record_name, fields in records.items():
        for key, t in fields.items():
            t = t.item if isinstance(t, Array) else t
            if isinstance(t, Choice):
                own = record_name + key[0].upper() + key[1:]
                add(prefixes.get(id(t)) or named.get(id(t)) or own, t.names.split())
    for name, value in list(globals().items()):
        if isinstance(value, Choice):
            add(prefixes.get(id(value)) or name, value.names.split())
    out = ["// Generated by era/schema.py.", "#ifndef ERA_CHOICES_H", "#define ERA_CHOICES_H", "namespace Era {"]
    # The last name counts them.
    out.extend("enum " + prefix + "Names { " + ", ".join(prefix + item[0].upper() + item[1:] for item in names)
               + ", " + prefix + "NamesCount };"
               for prefix, names in done.items())
    # What rules read as `C.quality.relic`, where the engine has no enumerator.
    for domain in domains.values():
        names = missing(domain)
        if names:
            out.append(f"// {domain.doc}")
            out.append(f"enum Catalog{domain.name}Names {{ " + ", ".join(
                f"Catalog{domain.name}{call[0].upper()}{call[1:]} = {number}" for number, call in names)
                + (f", Catalog{domain.name}NamesCount" if [n for n, _ in names] == list(range(len(names))) else "") + " };")
    # The parts and relations, `C.spells.strike(id)`.
    out.append("namespace Catalog {")
    for part in (part for domain in domains.values() for part in domain.parts.values()):
        out.extend([f"// {part.doc}", part.inline()])
    out.append("}")
    return out + ["}", "#endif"]


def check_hooks():
    """Every hook has a row in the tables of DESIGN.md. Whoever adds one has to
    look at the others first. The events of port.tsv are the old ones."""
    here = Path(__file__).resolve().parent
    old = {line.split("\t")[0] for line in (here / "port.tsv").read_text(encoding="utf-8").splitlines()[1:]}
    listed = set()
    for line in (here / "DESIGN.md").read_text(encoding="utf-8").splitlines():
        if line.startswith("| `"):
            listed.update(name.strip(" `") for name in line.split("|")[1].split(","))
    hooks = set(events) - old
    if listed != hooks:
        raise ValueError(f"the tables of hooks in era/DESIGN.md lack {sorted(hooks - listed)} "
                         f"and list the unknown {sorted(listed - hooks)}")


def generate():
    check_hooks()
    header = ["// Generated by era/schema.py. The game and rules DLL share this layout.",
              "#ifndef ERA_EVENTS_H", "#define ERA_EVENTS_H", '#include "era_choices.h"', "#pragma pack(push, 4)",
              "namespace Era {", f"const int creatureCapacity = {CREATURE_ROWS};"]
    for name, fields in records.items():
        header.append("struct " + name + " {")
        for key, t in fields.items():
            count = 0
            if isinstance(t, Array):
                count = t.length
                t = t.item
            shape = f"[{count}]" if count else ""
            if isinstance(t, Text):
                shape += f"[{t.capacity}]"
            header.append(f"    {cpp_type(t)} {key}{shape};")
        header.append("};")

    header.append("enum Event {")
    methods = []
    for name, (view, result) in events.items():
        key = "on" + name
        header.append(f"    {key},")
        if name not in action_events:
            methods.extend([f"inline bool emit(const {view}& e, {result}& r)",
                            f"{{ return dispatch({key}, &e, sizeof(e), &r, sizeof(r)); }}"])
        methods.extend([f"inline bool emitOne(const Listener& who, const {view}& e, {result}& r)",
                        f"{{ return dispatchOne({key}, who, &e, sizeof(e), &r, sizeof(r)); }}"])
    header.extend(["    eventCount", "};", "struct Listener;", "bool handles(Event);",
                   "bool dispatch(Event, const void*, unsigned, void*, unsigned);",
                   "bool dispatchOne(Event, const Listener&, const void*, unsigned, void*, unsigned);",
                   "inline const char* eventLabel(Event event) {", "    static const char* const names[] = {",
                   *(f'        "on{name}",' for name in events), "    };",
                   '    return unsigned(event) < eventCount ? names[event] : "unknown event";', "}", *methods])
    from events import layouts
    import world
    channels = layouts()
    manifest = "\n".join(header + choices_header() + channels).encode() + world.manifest()
    # The same marker covers rule snapshots in the VC6 game, the C++17
    # interpreter, the content linker and the public declarations.
    here = Path(__file__).resolve().parent
    def listed(names):
        return "{" + ", ".join(f"{{{json.dumps(call)}, {number}}}" for call, number in names) + "}"
    names = [f'{{"{d.name}", {{{listed(n for n in d.names.items() if n[0] not in d.ends)}, '
             f'{listed(n for n in d.names.items() if n[0] in d.ends)}}}}},' for d in domains.values() if d.names]
    manifest += ("\n".join(names)).encode()
    for path in ["bridge.h", "rule_api.h", "rules/api/game.luau"]:
        manifest += (here / path).read_bytes().replace(b"\r\n", b"\n")
    version = hashlib.sha256(manifest).hexdigest()[:8]
    header.extend(["}", "#pragma pack(pop)", "#endif"])
    # A readable compatibility marker in each binary for offline bundling. It
    # has a header of its own, so a new member of a handle does not rebuild
    # everything that knows the events.
    marker = ["// Generated by era/schema.py.", "#ifndef ERA_SCHEMA_H", "#define ERA_SCHEMA_H", "namespace Era {",
              f"const unsigned schemaId = 0x{version}u;",
              f'const char schemaMarker[] = "H3ERA-SCHEMA:{int(version,16)}";', "}", "#endif"]
    # Declarative engine settings and the optional development tools share
    # the same typed dispatch as script-owned decisions.
    identifiers = [f"namespace {d.table} {{ enum {{ " + ", ".join(f"{c} = {n}" for c, n in d.names.items()) + " }; }"
                   for d in (CREATURE, SKILL, RESOURCE, ITEM)]
    signatures = [f"template<> struct Stage<{view}, {result}> {{ static constexpr Event key = on{name}; }};"
                  for name, (view, result) in events.items()]
    return {f: "\n".join(lines) + "\n" for f, lines in
            (("era_events.h", header), ("era_choices.h", choices_header()), ("era_schema.h", marker),
             ("rule_names.inc", names), ("event_layouts.inc", channels),
             ("native_signatures.inc", signatures), ("native_ids.inc", identifiers),
             ("era_world.h", world.shared_header()), ("world_members.inc", world.runtime_members()),
             ("world_prototypes.inc", world.game_prototypes()),
             ("world_dispatch.inc", world.game_dispatch()),
             ("era_rule_settings.h", world.settings_header()), ("world_settings.inc", world.setting_rows()))}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    options = parser.parse_args()
    options.output.mkdir(parents=True, exist_ok=True)
    for file, text in generate().items():
        path = options.output / file
        if not path.exists() or path.read_bytes() != text.encode():
            path.write_bytes(text.encode())
