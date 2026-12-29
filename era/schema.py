"""Define the bounded game records used by the engine, runtime and Luau SDK.

A game event consists of a snapshot and a proposed result. Both the DLL
and the Luau declarations derive each field and its bounds from here.
"""
from dataclasses import dataclass
from pathlib import Path
import argparse
import hashlib
import json


@dataclass(frozen=True)
class Range:
    low: int
    high: int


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
    it as that entity, or as nothing when the game sends a negative number."""
    entity: str


records = {}
events = {}
action_events = set()
query_events = set()
preview_events = set()


def record(name, /, **fields):
    assert name not in records
    records[name] = fields
    return name


def event(name, inputs, outputs, *, actions=False, query=False, preview=False):
    assert name not in events
    if actions and query:
        raise ValueError(f"{name} cannot be both an action and a query")
    events[name] = (record(name, **inputs), record(name + "Result", **outputs))
    if actions:
        action_events.add(name)
    if query:
        query_events.add(name)
    if preview:
        preview_events.add(name)


integer = Range(-2147483647, 2147483647)
wrapping = Range(-2147483648, 2147483647)
amount = Range(0, 1000000)
stock = Range(0, 2147483647)

# One current listener, one host-selected actor, sixteen private cells.
memoryEdit = record("MemoryEdit", write=bool, value=wrapping)
memoryCells = Array(wrapping, 16)
memoryEdits = Array(memoryEdit, 16)

# Per-module, per-attempt cells. A listener shares its own left and
# right banks across battle hooks. No saved state is allocated.
battleCells = Array(wrapping, 32)
battleEdits = Array(memoryEdit, 32)

# Snapshots and requests shared by visits, combat rewards and turns.
# Only the host chooses a wallet or the actor whose army is in view.
wallet = record("Wallet", player=Range(-1, 7), resources=Array(wrapping, 8))
resourceDelta = record("ResourceDelta", change=Array(wrapping, 8))
# Only the host chooses a roster. XP is per creature. Banner modes are
# zero-based with -1 for no standard. No save keys cross this boundary.
armyRole = Choice("none hero stationed town garrison mine")
troopSlot = record("TroopSlot", unit=integer, count=stock, living=bool,
                   level=integer, faction=integer, role=armyRole, owner=integer,
                   army=integer, slot=Range(0,6), generation=stock,
                   experience=wrapping, banner=Range(-1,8), banners=amount)
# Count changes keep a live stack. Replacement and training each require
# the whole unmodified slot, so a listener cannot consume an occupant twice.
troopChange = record("TroopChange", count=wrapping, replace=bool,
                     unit=Range(-1,196), upgrade=bool, train=bool, experience=amount)

# A slot may be reused within one action. Predictions and absent stacks have
# generation zero. The lifetime of a summoned stack includes its corpse.
battleStack = record("BattleStack", side=Range(-1,1), slot=Range(-1,20), generation=stock,
                     original=Range(-1,6), unit=integer, life=Choice("absent alive fallen"),
                     origin=Choice("none army summon machine commander"),
                     controller=Range(-1,1), hex=integer, count=stock, initial=stock,
                     attack=integer, defense=integer, speed=integer, shots=integer,
                     health=integer, wound=integer)
battleContext = record("BattleContext", attempt=stock, action=stock, round=integer,
                       order=integer, hex=integer, controller=Range(-1,1),
                       placement=bool, quick=bool)

# A blow has an actual source, a victim and a contact hex. Both sides
# can respond, even while the original order still belongs to the other.
hitKind = Choice("melee shot around fireball cloud behind")
battleActor = record("BattleActor", stack=battleStack, hp=stock, maximum=stock, name=Text(256),
                     hero=integer, tier=integer, low=integer, high=integer, active=bool, living=bool, clone=bool, siege=bool, summoned=bool,
                     freeAttack=bool, disabled=bool, acted=bool, retaliations=integer, morale=bool,
                     flying=bool, shooting=bool, undead=bool, dragon=bool, fireproof=bool, steadfast=bool)
battleImpact = record("BattleImpact", source=battleActor, target=battleActor,
                      hex=integer, distance=integer, ranged=bool, direct=bool,
                      kind=hitKind, role=Choice("ordinary preemptive counter extraCounter"), ordinal=stock)
battleCue = record("BattleCue", message=Text(512), sound=Text(32), effect=Range(0,86), delay=Range(0,1000))
mastery = Range(0, 3)
battleSpell = record("BattleSpell", spell=Range(0,69), rank=mastery, power=Range(0,1000))
# The first hex touches the summoner. Wide stacks need the next hex
# toward the enemy as well. A zero count makes no deployment request.
battleSpace = record("BattleSpace", hex=integer, open=bool, wide=bool)
formation = record("BattleFormation", room=bool, standing=Range(0,21), spaces=Array(battleSpace,6))
arrival = record("BattleArrival", unit=Range(0,196), count=Range(0,10000), hex=Range(0,186),
                 health=stock, attack=stock, defense=stock, damage=stock, bonus=stock)
strikeChange = record("StrikeChange", endTurn=bool, clearAnswers=bool, attack=integer, defense=integer, speed=integer,
                      restore=stock, mark=bool, cue=battleCue, ground=bool, disarm=bool, restoreAnswer=bool)
strikeArea = record("StrikeArea", spell=Range(0,69), quantity=stock, rank=mastery, hostile=bool)

color = Choice("red blue tan green orange purple teal pink")
seat = record("Seat", occupied=bool, human=bool, color=color)
bonus = record("Bonus", wood=amount, mercury=amount, ore=amount, sulfur=amount,
               crystal=amount, gems=amount, gold=amount)
# A window ERM opens with IF, drawn by src/Game/era_window.cpp. "pictures" are
# the pictures of IF:N by their numbers there, none is -1. "start" is the row
# or picture that is marked at first, "images" are .pcx, .jpg or .bmp files with
# "hints" for the line below. A line of text has "title" above it, and buttons of
# its window have "caption". "wide" marks
# a message, question or popup of IF:N; without it they are those of IF:M and IF:Q.
# A "pinned" one has its middle at the mouse. One with "zeros" writes "0" before the
# name of a creature without a number.
boxKind = Choice("none message question popup choose chooseOrCancel radio check line image creature window")
boxItem = record("BoxItem", kind=Range(-1, 64), number=integer)
box = record("Box", kind=boxKind, text=Text(1600), pictures=Array(boxItem, 8), start=Range(-1, 11),
             title=Text(128), caption=Text(128), line=Text(64), images=Array(Text(16), 4),
             hints=Array(Text(80), 4),
             rows=Array(Text(128), 12), marks=Array(bool, 12), count=Range(0, 12), cancel=bool, wide=bool, pinned=bool, zeros=bool)
# A prompt owns exactly count pictures, starting at index zero. Amounts
# use an inclusive range, an optional title and no pictures.
promptKind = Choice("none notice question amount")
prompt = record("Prompt", kind=promptKind, text=Text(1600), title=Text(128), caption=Text(24),
                count=Range(0, 8), pictures=Array(boxItem, 8), minimum=stock, maximum=stock, wide=bool)
# "reply" is 1 for yes and 0 for no, the number of the picture or row from 1,
# and for a line of text 5, the number of its button, or -1 after Cancel.
record("BoxResult", reply=integer, line=Text(64), marks=Array(bool, 12))

# A window of the original mods, laid out by the template that
# src/Game/era_window.cpp lists under the same name. The script gets each click
# with the number of the item and changes the items. "values" stay with the
# window while it is open; the game reads them when it closes. A question in
# "box" comes back as the action "answer" with the same "mark". "move" is the
# mouse in a window that follows it, "outside" a click beside the window, "shown"
# comes once after the window is drawn, if it asks for it, and "x" and "y" are
# the mouse inside the window.
windowKind = Choice("difficulty guards computer mixed henchmen mixture enhancements town guild research choice spells market trainer commander battlefield "
                    "merits award wanted kingdom captive execution promotion heroClass heroClassTen classTable level nightTwo nightThree "
                    "bonusTable commanderClass commanderAbility bonusPage commanderChoice commanderPromotion commanderSpells workshop goblinFind spellTraining timeMarket artifactSets classOptions")
windowAction = Choice("open press release right wheel key answer move outside shown")
windowOp = Choice("text frame set clear color sprite picture player x y width height enable hint hotkey")
windowClose = Choice("stay accept cancel")
windowValues = Array(integer, 96)
windowChange = record("WindowChange", item=integer, op=windowOp, value=integer, text=Text(720))
event("Window", dict(window=windowKind, action=windowAction, item=integer, steps=integer, x=integer, y=integer,
                     shift=bool, ctrl=bool, alt=bool, player=Range(-1, 7), subject=integer, name=Text(32),
                     mark=integer, reply=integer, line=Text(64), marks=Array(bool, 12), values=windowValues),
      dict(values=windowValues, count=Range(0, 220), changes=Array(windowChange, 220), close=windowClose,
           sound=Text(24), mark=integer, box=box, next=windowKind,
           subject=integer))
# With a title the player chooses who sees the whole map, "reveal" is marked at first.
event("NewGame", dict(players=Array(seat, 8), names=Array(Text(24), 8), colors=Array(Text(32), 8)),
      dict(bonuses=Array(bonus, 8), reveal=Array(bool, 8), title=Text(128), rows=Array(Text(80), 8)))

event("Save", dict(key=Choice("endTurn S F5"), weekday=Range(1, 7), color=color),
      dict(slot=Text(48), notice=Text(80)))

# The host reads [Settings] in the profile's AMER_HumanAI.ini, when present.
aiSettings = record("HumanAISettings", present=bool, radius=Range(0,65535), lite=bool, necromancy=amount,
                    demonFarm=bool, recover=amount, replaceSkills=bool, replaceHeroes=bool, hires=Range(0,8),
                    troops=bool, visible=bool, upgrades=Range(0,2), equipment=bool, gold=Range(0,2147483647),
                    income=Range(0,2147483647), experience=amount, portal=Range(-1,2147483647),
                    fly=Range(-1,2147483647), mana=Range(0,2), growth=amount, trade=bool,
                    rare=Range(0,2147483647), ordinary=Range(0,2147483647))
# At most five entries are used by the shipped rules. Keep the startup
# snapshot sparse. Only the game expands it to a per-creature lookup.
creatureAura = record("CreatureAura", unit=Range(0,196),
                      kind=Choice("morale enemyMorale luck enemyLuck"), amount=Range(0,5))
disguiseLevels = record("DisguiseLevels", human=mastery, computer=mastery,
                        networkHuman=mastery, networkComputer=mastery)
classicRules = record("ClassicRules", equipment=bool, limit=Range(0,74), oneNotice=bool,
                      ownerCheck=bool, clearDefense=bool, shipCombat=bool,
                      warMachinePrice=Range(0,100), overflow=bool, speed=Range(0,9), replay=Range(0,4),
                      cheats=bool, commanderMelee=bool, foreignTown=bool, swapBounds=bool,
                      skipTactics=bool, archRepairs=bool, buildingHints=bool, freeBlockedDoor=bool,
                      corruptQuantity=Range(0,4095), minimumQuantity=Range(0,4095),
                      replaceOmens=bool, auras=Array(creatureAura,8))
# Campaign IDs 0..19 are built in. Custom campaigns share 20 and use
# the leaf filename. The one-based scenario number is zero off campaign.
campaignGoal = record("CampaignGoal", personal=bool, kind=Range(0,255), subtype=Range(0,32767))
levelDialog = record("LevelDialog", skipFrom=Range(0,255), doubleClick=Range(0,5000),
                     space=bool, portrait=bool, ctrl=bool, announceFirst=bool)
trainingBattle = Choice("none hero actions")
# Action tracking covers both sides, using humanTraining for battles
# with a human participant. Hero awards and daily drills use the owner.
trainingSources = record("TrainingSources", battle=trainingBattle, daily=bool)
event("Scenario", dict(campaign=Text(260), scenario=integer, loading=bool, humanAI=aiSettings,
                       campaignId=Range(-1,20), generated=bool, expanded=bool),
      dict(portrait=Range(-1, 155), portraitSmall=Text(13), portraitLarge=Text(13),
           allowTownless=bool, maxHeroes=Range(1, 8), maxSkills=Range(8, 28), tenSkills=bool, skillPages=Range(0,4),
           tavernPreview=bool, artifactInfo=bool, singleSlot=bool, speciesTraining=bool,
           captureMachines=bool,
           moraleMin=Range(-12, 0), moraleMax=Range(0, 24),
           moraleTop=Range(0, 24), moraleRoll=Range(0, 100), badMoraleRoll=Range(0, 100),
           luckMin=Range(-12, 0), luckMax=Range(0, 24),
           disableEagleEye=bool, expertResistance=Range(0, 100),
           townEstates=bool, workers=bool,
           unarmedSpeed=Range(0, 20), searchDistance=Range(0, 65535), searchSlot=Range(0, 3),
           veil=bool, veilMorale=Range(-3, 0), veilTown=Range(0, 8), veilBuilding=Range(0, 43),
           disguises=Range(0, 196), disguiseLevels=disguiseLevels,
           captureSites=bool, siteVision=Range(0, 12),
           transfers=bool,
           basicRanks=bool, humanTraining=trainingSources, computerTraining=trainingSources, initialBanner=Range(0,8),
           mithril=bool, mithrilValue=stock,
           upgradedTent=bool, neutralTown=bool,
           guardGrowth=bool, classMedia=bool, classPictures=Array(Range(0,255),2),
           skillRanks=Range(3,5), wallpapers=bool,
           persistentRanks=bool, temporaryRanks=bool, dwellingGoal=campaignGoal,
           classic=classicRules, levelDialog=levelDialog))


creatureId = Range(-1, 196)
stat = Range(0, 1000)
policy = record("FactionPolicy", neutral=bool, enhanced=bool, specialty=bool, rampart=bool, conflux=bool,
           dwellings=bool, eagle=bool, resistance=bool, resistanceII=bool, estates=bool,
           estatesII=bool, learning=bool, heroes=bool)
event("FactionSetup", dict(expanded=bool), dict(options=policy))
creatureBase = record("CreatureBase", fight=integer, value=integer, growth=integer, horde=integer)
# A creature's battle defaults are chosen alongside the roster. They
# apply to stacks created with custom traits as well as native troops.
slayerTarget = Choice("unchanged immune basic advanced expert")
damageScope = Choice("base total disabled")
attackRage = Choice("clear existing retainMelee retain")
hourglassScope = Choice("all positive none")
strikeSpell = record("StrikeSpell", spell=Range(0,80), die=stat, threshold=stat,
                     living=bool, armored=bool, preventReply=bool)
strikeOutcome = Choice("stock drain grow stare lightning acid none")
strikeReward = record("StrikeReward", kind=strikeOutcome, die=stat, threshold=stat,
                      growth=stat, ignoreClones=bool)
# Resurrection supplies HP per troop. A fixed spell can use the whole
# count for power or roll between (count-1)//divisor and count//divisor.
combatCaster = record("CombatCaster", resurrection=stat, spell=Range(0,69), rank=mastery,
                      powerDivisor=stat)
creatureCombat = record("CreatureCombat", slayer=slayerTarget, critical=damageScope, luck=damageScope,
                        hourglass=hourglassScope, independentLuck=bool, badLuckRoll=stat,
                        badLuckPenalty=Range(0,100), shareLuck=bool, rage=attackRage,
                        ammoPerShot=bool, doubleMelee=bool, readyReplies=bool,
                        damageFloor=Range(0,100), throughLevel=amount, minimumHit=stat,
                        flyingChargePenalty=bool, survivorsOnly=bool, teleport=bool, scanArmy=bool,
                        elementalGuard=Range(0,100), deniesGrowth=bool, contact=strikeSpell,
                        after=strikeReward, caster=combatCaster)
event("Creature", dict(id=creatureId, level=integer, expanded=bool, policy=policy,
                       original=Array(creatureBase,197)),
      dict(town=Range(-1, 8), growth=stat, fight=amount, value=amount, alive=bool,
           morale=bool, hitPoints=amount, speed=stat, attack=stat, defense=stat,
           minDamage=stat, maxDamage=stat, shots=stat, casts=stat,
           cost=Array(amount, 7), freeAttack=bool, returnAfterAttack=bool, twice=bool,
           tier=Range(-1,9), horde=stat, flying=bool, mindImmune=bool, breath=bool, shooter=bool,
           noMeleePenalty=bool, wide=bool, fireImmune=bool, high=amount, low=amount,
           undead=bool, dragon=bool, king=bool, around=bool, mixTown=Range(-1,8), combat=creatureCombat))
# MA:U. elsewhere: outside of a visit to a Hill Fort, for example when a wild stack
# splits. Some upgrades are there for the visit only. The first map scan sees
# the instructions, before later OnAfterErmInstructions handlers run.
event("HillFort", dict(creature=creatureId, policy=policy, elsewhere=bool, mapSetup=bool),
      dict(upgrade=creatureId, free=bool))
event("Description", dict(kind=Choice("creature artifact skill specialty spell singular plural artifactName building mastery"),
                          id=integer, rank=integer, ability=integer, subject=integer, difficulty=Range(0, 4),
                          rankName=Text(48)),
      dict(text=Text(2048), afterQuests=bool), preview=True)
event("Health", dict(living=bool, hp=integer, firstAid=mastery, specialist=bool,
                     vitality=bool, life=bool, lifeblood=bool, elixir=bool),
      dict(extra=amount, percent=stat, medicine=stat))
event("FirstAid", dict(mastery=mastery, specialist=bool, tents=integer, led=bool),
      dict(minHeal=amount, maxHeal=amount))
event("CreatureSpecialty", dict(level=integer, creature=creatureId, machine=bool,
           tier=integer, attack=integer, defense=integer, health=integer,
           subject=creatureId, subjectTier=integer, subjectAttack=integer, subjectDefense=integer),
      dict(replace=bool, attack=stat, defense=stat, speed=stat, health=Range(-100,10000000), damage=stat))
event("Necromancy", dict(mastery=mastery), dict(percent=Range(0, 100)))
event("FortificationDamage", dict(source=Choice("tower moat"), ballistics=mastery),
      dict(damage=Range(0, 2147483647)))
# Inventory positions are absolute. Empty slots have item -1 and only scrolls have a spell.
itemSlot = record("ItemSlot", item=Range(-1,170), spell=Range(-1,69))
# Parallel arrays avoid allocating 83 nested tables for every turn listener.
inventory = record("Inventory", body=Array(Range(-1,170),19), pack=Array(Range(-1,170),64),
                   bodySpells=Array(Range(-1,69),19), packSpells=Array(Range(-1,69),64), switches=integer)

ally = record("Ally", alive=bool, human=bool, team=integer, localHuman=bool,
              capacity=Array(stock, 8), tyrant=bool)
# The Difficulty Mod's options for this map. -1 defers to the launcher's profile.
# "reward" is the chance worked out at the last edit, "doubled" the mark that the
# first Monday leaves for the starting troops.
challenge = record("Challenge", day=stock, ai=integer, guards=integer, neutrals=integer,
                   reward=integer, doubled=bool)
# Starting belongs to the player before the opening AI turn.
turnPhase = Choice("day begin settle ready end restore starting")
turnSubject = Choice("summary hero ranking object afterHeroes")
turnWalk = Choice("none heroes roster ranking objects heroesThenSummary inventories actors tavern")
# Each selection normally starts a fresh search in map order. Rows marked
# together share the previous search. A subtype of -1 includes every subtype.
turnSelection = record("TurnSelection", kind=Range(0,231), subtype=Range(-1,65535),
                       exposedOnly=bool, together=bool)
turnObjects = record("TurnObjects", count=Range(0,16), rows=Array(turnSelection,16),
                     upgrades=bool, consumeDoubled=bool, reward=amount, replace=bool)
turnSite = record("TurnSite", row=Range(0,15), total=stock, replacements=stock, kind=integer, subtype=integer,
                  x=integer, y=integer, z=integer, owner=Range(-1,7))
# Owners and stock belong to the same entrance. A cached award replaces
# the visible resource, so a hero can never receive both of them.
harvestView = record("HarvestView", active=bool, owner=Range(-1,7), defeated=bool, allied=bool,
                     resource=Range(-1,7), amount=stock, cached=bool)
harvestClaim = Choice("keep claim release")
harvestChange = record("HarvestChange", owner=harvestClaim, collect=bool)
# Ordinary growth stops at 4000 and zero means no change. A replacement
# instead writes the full twelve-bit count after pricing the chosen unit.
monsterChange = Choice("none quote replace")
turnMonster = record("TurnMonster", tier=integer, count=Range(0,4095), growth=integer,
                     noGrowth=bool, mood=integer, upgrade=integer, capDay=stock, custom=bool,
                     fight=integer, target=creatureId, comparison=integer)
turnMonsterChange = record("TurnMonsterChange", count=Range(0,4095), upgrade=bool, recordCap=bool,
                           action=monsterChange, keepLoot=bool)
# The inventory walk reads the current artifact and spell tables for
# each occupied slot. Other walks need only the IDs in Inventory.
packDetails = record("PackDetails", quality=Array(integer,64), component=Array(bool,64),
                     level=Array(integer,64))
itemGain = Choice("none mana experience movement exchange discard")
itemUse = record("ItemUse", gain=itemGain,
                 slot=Range(0,63), packed=bool, amount=amount, days=Range(0,50))
turnHero = record("TurnHero", id=integer, faction=integer, level=integer, skills=Array(integer, 28),
                  experience=wrapping, mana=integer, maxMana=Range(0, 32767), movement=wrapping,
                  name=Text(32), female=bool, inventory=inventory, basic=creatureId, upgraded=creatureId,
                  luck=integer, specialty=integer, details=packDetails, haste=integer, inspected=bool,
                  raw=Array(integer,4), room=Array(Range(0,249),4), spells=Array(bool,70),
                  full=bool, attributes=Array(wrapping,7), placed=bool)
# A single inspected-hero operation. Stow, spell, lesson and primary take
# an item, spell, skill or primary id. Training and encounters name a unit.
turnPrizeKind = Choice("none stow spell lesson primary reveal encounter twice freeAttack")
turnPrize = record("TurnPrize", kind=turnPrizeKind, id=Range(0,196), amount=amount)
turnHeroChange = record("TurnHeroChange", experience=stock, mana=Range(0, 65535), movement=stock,
                        capNotice=bool, prize=turnPrize)
# A single offer of up to seven free stacks. AI_join_decision accepts a signed short.
turnJoin = record("TurnJoin", count=Range(0,7), units=Array(Range(0,196),7),
                  amounts=Array(Range(0,32767),7), leaveGuards=bool, individual=bool)
# After a ranking walk, refresh the original actors' levels and bare
# primary skills. A rank names a position in this bounded view.
turnCandidate = record("TurnCandidate", id=integer, level=integer, ability=integer,
                       subject=integer, primary=Array(integer,4))
turnCandidates = record("TurnCandidates", count=Range(0,20), heroes=Array(turnCandidate,20))
turnRank = record("TurnRank", slot=Range(0,19), value=integer)
turnRanking = record("TurnRanking", write=bool, count=Range(0,20), heroes=Array(turnRank,20))
transfer = record("TurnTransfer", enabled=bool, to=Range(0, 7), amount=Array(stock, 8))
gift = record("Gift", unit=creatureId, count=stock)
# Guard armies offered to calendar and visit rules have no live owner.
guardKind = Choice("none town mine event bank chamber")
guardAction = Choice("none replace timer refill")
guardView = record("GuardView", kind=guardKind, army=Array(troopSlot,7),
                   base=Array(creatureId,7), upgraded=Array(creatureId,7), growth=Array(amount,7),
                   officers=Array(creatureId,9), ghosts=bool, dragons=bool,
                   rewards=Array(stock,7), rewardUnit=creatureId, troops=Range(0,127),
                   timer=amount, empty=bool, fresh=bool)
guardChange = record("GuardChange", action=guardAction, guards=Array(gift,7),
                     rewards=Array(stock,7), rewardUnit=creatureId, troops=Range(0,127),
                     timer=amount, loot=amount, quality=Range(0,4),
                     artifacts=Range(0,7), reverse=bool)
turnCreature = record("TurnCreature", unit=Range(0,196), hp=amount, gold=amount)
# Zero starts a subject. A positive step asks for another snapshot for
# this listener after its prompt or its successfully committed action.
# A notice or a successful action replies 1. Questions reply 1 or 0.
# Amounts reply with the entered value, or -1 on cancellation or bad input.
turnStep = Range(0, 65535)
# A zero effect represents an ordinary week, distinct from leaving the forecast alone.
turnForecast = record("TurnForecast", write=bool, week=Range(0,46))
# A module can schedule up to five passes over living owners' heroes or
# towns. Tokens belong to the requesting module, never to game storage.
turnPass = record("TurnPass", towns=bool, token=Range(0,65535))
turnScope = Choice("player computers all")
doorOrder = Choice("unchanged open closed")
turnActors = record("TurnActors", scope=turnScope, count=Range(0,5), passes=Array(turnPass,5),
                    claim=bool, publish=bool, ai=integer, doors=doorOrder)
# An item of zero means leave the slot alone. A transformation uses
# the body's absolute slot number and an ordinary replacement artifact.
turnEquip = record("TurnEquip", slot=Range(0,18), item=Range(0,128))
turnReceipts = record("TurnReceipts", paid=stock, notice=stock, assisted=stock)
searchPath = record("TurnSearch", count=Range(0,25), dx=Array(Range(-2,2),25), dy=Array(Range(-2,2),25))
# The saved contract follows its victim. A buyer and a mine use id+1
# so that hero zero and the first mine can both be reported.
turnContracts = record("TurnContracts", active=bool, buyer=stock, customer=Text(32), stolen=stock, mine=stock)
contractAction = Choice("none expire ambush theft mine")
event("Turn", dict(phase=turnPhase, subject=turnSubject, interactive=bool, step=turnStep, reply=integer,
                   day=integer, weekday=integer, week=integer, month=integer,
                   first=bool, firstHuman=bool, player=Range(-1, 7), players=Array(ally, 8),
                   wallet=wallet, hero=turnHero, army=Array(troopSlot, 7), memory=memoryCells,
                   generated=bool, candidates=turnCandidates, options=challenge, site=turnSite,
                   magicWeek=Range(0,46), difficulty=Range(0,4), mithril=bool, relics=Array(bool,3),
                   monster=turnMonster, handicapWeek=stock, policy=policy, guard=guardView,
                   solo=bool, receipts=turnReceipts, afterActors=bool, mapOpen=bool,
                   contracts=turnContracts),
      dict(step=turnStep, prompt=prompt, walk=turnWalk, payment=resourceDelta, army=Array(troopChange, 7),
           memory=memoryEdits, transfer=transfer, hero=turnHeroChange, ranking=turnRanking, objects=turnObjects,
           join=turnJoin, use=itemUse, equip=turnEquip, forecast=turnForecast, monster=turnMonsterChange, claimWeek=bool,
           refresh=bool, creature=turnCreature, guard=guardChange,
           compare=Range(0,196), chat=Text(300), dailyNotice=bool,
           actors=turnActors, scatter=bool, search=searchPath, resolve=contractAction), actions=True)

advanced = Range(0,5)
# A provider assigns its own path IDs. Zero means no path or a suspended one.
careerPath = Range(0,255)
career = record("Career", path=careerPath, level=advanced, skills=Array(advanced,28))
adventurer = record("Adventurer", hero=Range(0,155), profession=Range(0,17), level=integer,
        human=bool, specialty=Range(-1,27), spellSpecialty=Range(-1,69), career=career, worn=Array(bool,171),
        discoveries=Array(stat,6),
        primary=Array(integer,4), points=Array(integer,3), commander=integer, kills=stock,
        victories=Array(stat,3))

# Only the module which requested this walk receives its actor callbacks.
# Town stocks point to the upgraded dwelling when it has been built.
turnTown = record("TurnTown", id=integer, faction=integer, dwelling=Array(bool,7), population=Array(integer,7))
# A starting replacement needs only the specialty, never a hero's
# equipment or a speculative change to a prospective recruit.
turnSpecialty = record("TurnSpecialty", id=Range(0,155), ability=integer, subject=integer)
turnFounders = record("TurnFounders", active=bool, tyrant=bool, current=turnSpecialty,
                      count=Range(0,16), choices=Array(turnSpecialty,16))
actorSubject = Choice("hero town")
actorAction = Choice("pass supply magic grow exchange reduce prefer stow replace bless")
event("TurnActor",dict(subject=actorSubject, player=Range(0,7), token=Range(0,65535),
                       options=challenge, levelLimit=integer, hero=turnHero, army=Array(troopSlot,7),
                       town=turnTown, cursor=Range(0,128), founders=turnFounders, leader=adventurer,
                       day=stock, weekday=Range(1,7), memory=memoryCells),
      dict(action=actorAction, troops=Array(stock,7), experience=stock, mana=Range(-32768,32767),
           join=gift, goods=Array(amount,7), trackGrowth=bool, prompt=prompt, memory=memoryEdits,
           book=bool, count=Range(0,4), spells=Array(Range(0,69),4), forget=Range(0,69),
           primary=Array(Range(0,255),4), item=Range(0,170), previous=Range(-1,170),
           keep=Range(0,1), cursor=Range(0,128), successor=Range(0,15), slot=Range(0,6)), actions=True)

# A product already named in the visible description needs no second heading.
artifactRecipe = record("ArtifactRecipe", item=Range(0,170), product=Range(-1,170), named=bool,
                        count=Range(0,12), parts=Array(Range(0,170),12), inventory=inventory)
# An inspected specialty. Base is the current localized text. The spell
# fields describe WoG's free cast and its current battle interval.
# For blessings subject is the emissary and amount its accumulated points.
# Curses supplies the number of active effects. For a single fate, subject
# is its icon, amount is its value and base is the localized duration.
heroDetail = record("HeroDetail", topic=Choice("specialty luck mana diplomacy gathered artifact blessing curses fate"), leader=adventurer,
                    name=Text(64), female=bool, ability=integer, subject=integer,
                    tier=integer, upgrade=creatureId, attack=integer, defense=integer,
                    spell=Range(-1,69), frequency=integer, chance=integer, base=Text(700),
                    amount=integer, grail=bool, counts=Array(integer,7), recipe=artifactRecipe,
                    days=integer, permanent=bool)
detailNote = record("DetailNote", text=Text(1400), picture=Range(-1,36), item=Range(0,200),
                    cup=Range(0,6), showFates=bool)
classFacts = record("ClassFacts", profession=Range(0,17), human=bool, chosen=careerPath,
                    wait=bool, equipped=Array(Range(0,19),171), commander=integer, kills=stock,
                    path=careerPath, standing=advanced)
classInfo = record("ClassInfo", points=Array(Range(-100,10000),3), thresholds=Array(stat,4),
                   chosen=careerPath, path=careerPath, level=advanced, promoted=bool,
                   title=Text(36), permitted=Array(bool,28), shares=Array(integer,9),
                   oldIcons=bool, notice=Text(120), heading=Text(400))
heroChoice = record("HeroChoice", path=careerPath, delay=Range(0,1000), label=Text(144))
# A spellbook and a purchase share the identity, career and current spell.
# A picture buys a spell. Its checkbox also selects it or restores the default.
commanderStudy = record("CommanderStudy", path=Range(0,29), faction=Range(0,8), kills=Range(0,9999),
                        current=Range(-1,69), battle=bool, spell=Range(0,69), known=bool,
                        level=Range(0,5), gold=wrapping, mark=bool)
commanderBook = record("CommanderBook", available=bool, initial=Range(0,69), title=Text(200),
                       confirm=Text(80), spells=Array(Range(0,69),14), known=Text(48), selected=Text(48),
                       more=Text(80), previous=Text(80), done=Text(80))
spellChoice = record("SpellChoice", selected=Range(-1,69), sound=Choice("none gold"))
heroView = Choice("hero preview meeting overview level career details officer")
heroSlot = record("HeroSlot", skill=Range(-1, 27), rank=Range(0, 5), label=Text(64), grade=Text(36))
# The sheet never applies a page change. Only level previews may use an
# offered rank. Every other slot must match a learned rank in the snapshot.
event("HeroSheet", dict(view=heroView, id=Range(-1, 155), owner=Range(-1, 7), viewer=Range(-1, 7),
                        side=Range(0, 1), places=Range(0, 10), requested=Range(-1, 4), warfare=Range(0, 27),
                        mastery=Array(mastery, 28), ranks=Array(Range(0, 5), 28), order=Array(Range(0, 28), 28),
                        count=Range(0, 28), limit=Range(0, 28), hero=Text(32), profession=Text(48),
                        level=integer, cap=integer, primary=Text(48), banked=bool, credit=integer,
                        offers=Range(0, 3), choices=Array(Range(-1, 27), 3), promotions=Array(Range(0, 5), 3),
                        career=classFacts, detail=heroDetail, study=commanderStudy, raisingDisabled=bool,
                        pageLimit=Range(0,4)),
      dict(layout=bool, page=Range(0, 3), pages=Range(1, 4), total=Range(0, 28), slots=Array(heroSlot, 10),
           news=Text(160), level=Text(80), profession=Text(80), primary=Text(128), offers=Text(120),
           heroHint=Text(160), skillHint=Text(160), career=classInfo, detail=detailNote, book=commanderBook), query=True, preview=True)
event("Rename", dict(kind=Choice("hero town"), name=Text(64),
                     owner=Range(-1, 7), player=Range(0, 7)),
      dict(title=Text(120), prompt=Text(128), hint=Text(80)))


chance = Range(0, 99)
event("StartingTown", dict(owner=Range(-1, 7), human=bool, faction=Range(0, 8)),
      dict(removeForts=bool))


event("TownUpgrade", dict(creature=creatureId, upgrade=creatureId, tier=integer,
                          upgradedDwelling=bool, town=integer), dict(target=creatureId))
improvements=Array(mastery,24)
workshopPlan=record("Engineering", levels=improvements, maintained=stat, resisted=stat)
# Equipped items and stacks share the leader's current upgrades. Healed
# counts only a battle belonging to this hero.
gearDetails=record("GearDetails", present=bool, leader=adventurer, plan=workshopPlan, mana=integer,
                   maximum=integer, healed=stock)
artifactControl = record("ArtifactControl", packed=bool, item=Range(-1,170), spell=Range(-1,69),
                         level=integer, name=Text(96), quality=integer, switches=integer, learning=mastery,
                         machines=amount, gear=gearDetails)
# Training groups offers by listener and title. A quote applies to one
# copy. Only its author receives the second snapshot after confirmation.
event("InventoryQuote", dict(hero=Range(0,155), owner=Range(0,7), level=integer,
                            slot=Range(0,63), artifact=artifactControl, manaRoom=stock, experienceRoom=stock),
      dict(title=Text(96), label=Text(280), use=itemUse), query=True, preview=True)
# Only the listener that posed a question receives the answer. Values are
# recalculated from the same live subject before accepting a final action.
event("HeroCommand", dict(view=heroView, hero=Range(0, 155), owner=Range(-1, 7), viewer=Range(-1, 7),
                          side=Range(0, 1), control=Choice("skill primary button career artifact officer"), slot=Range(0, 63),
                          part=Choice("icon name rank"), skill=Range(-1, 27), mastery=Range(0, 5),
                          held=integer, ctrl=bool, shift=bool, alt=bool, right=bool, down=bool,
                          estatesBonus=stock, button=Text(64), phase=Choice("start accept input"), amount=stock,
                          value=integer, credit=integer, room=stock, disabled=bool, description=Text(900),
                          name=Text(16), level=integer, limit=Range(0, 28), ranks=Array(advanced,28),
                          career=classFacts, interactive=bool, artifact=artifactControl, study=commanderStudy),
      dict(action=Choice("pass consume notice confirm input improve preference page choose advance assignment consumeItem study"),
           prompt=Text(1400), title=Text(96), amount=stock, price=stock, mask=stock, use=itemUse,
           page=Range(-1, 1), disable=bool, career=classInfo, delay=Range(0,1000),
           count=Range(0,10), cancel=Range(0,9), choices=Array(heroChoice,10), study=spellChoice), actions=True)
event("Reorder", dict(kind=Choice("hero town"), selected=Range(0, 71),
                      first=Range(0, 71), shift=bool, alt=bool),
      dict(action=Choice("none swap first")))
event("Divest", dict(subtype=integer, multiple=bool, creatures=Array(creatureId, 4)),
      dict(prompt=Text(256), guards=Array(creatureId, 4), counts=Array(amount, 4),
           stock=Array(Range(0, 32767), 4)))


damage = Range(0, 2147483647)
# Combat dispatches prepare before native payment. The best learned
# school can differ from mastery on terrain that grants Expert.
castContext = record("CastContext", spell=Range(0,80), hero=Range(-1,155), level=integer,
                     spellSpecialty=Range(-1,69), mana=integer, power=integer, mastery=mastery,
                     schools=Array(mastery,4), factor=integer, effect=Array(integer,4),
                     terrain=Range(0,15), orb=bool, messenger=creatureId, messengerHp=amount,
                     elemental=creatureId, elementalHp=amount, greater=creatureId, greaterHp=amount,
                     tier=integer)
castBonus = record("CastBonus", attack=Range(-32767,32767), defense=Range(0,5),
                   speed=Range(-1,1), morale=Range(-1,1), health=stock, damage=stock)
officerClass = Range(0,29)
officerBonus = Array(Range(0,50000),8)
officer = record("Officer", path=officerClass, kills=Range(0,9999), maximum=Range(0,9999), master=bool, level=Range(0,75),
                 magic=Range(0,5), faction=Range(0,8), traits=officerBonus, constant=integer, dwarf=stat, golem=stat,
                 inherited=officerClass, second=Range(0,511), total=stock, spell=Range(-1,69),
                 hero=Range(0,155), experienceLevel=integer, reserve=bool)
# Remaining casts for each side. Quick lessons are rolled on every order.
castForce=record("CastForce", casts=stat, grand=bool, master=bool, tomes=bool, special=bool, expert=stat, week=Range(0,2),
                 hastened=bool, slowed=bool, quickLesson=bool, weekSchool=Range(0,8))
# The rolls for the current spell stay with its cast. Counters last at most
# a battle and are never saved as modifications to the shared spell table.
castState=record("CastState", force=Array(castForce,2), sorcery=stat, elemental=stat, lessons=stat, arrows=stat)
spellGift=record("SpellGift", mana=stat, spells=Array(bool,70))
# Watch addresses the opposing leader. Offer, begin and resolve address
# the hero whose order opened this cast, even if the active side changed.
castOrder = record("CastOrder", side=Range(0,1), officer=officer, maximum=integer, humanBattle=bool,
                   week=Range(0,46), area=integer, automatic=bool, costs=Array(integer,4),
                   upgrade=Array(stat,70), boosted=bool, spent=bool, lesson=bool, elemental=bool,
                   hitSpell=Range(0,69), arrow=bool, arrows=stat)
spellPractice = record("SpellPractice", state=castState, progress=Array(stock,70), upgrade=Array(stat,70))
# Target indices are side * 21 + slot. Redirection selects a slot on the
# caster's side and an opening strike selects one on the opposite side.
castTarget = record("CastTarget", unit=integer, count=stock, active=bool, speed=integer)
castChange = record("CastChange", effect=integer, factor=integer, mana=Range(0,32767), mirror=bool, lesson=bool,
                    elemental=bool, speed=Array(Range(0,1000),42), renew=Choice("none target own enemy"),
                    originalSprite=Text(32), sprite=Text(32))
# Memory keeps up to twenty timed effects per slot. The script supplies
# the same ordered list at both ends of a save. Zero leaves an entry unused.
castMemory = record("CastMemory", slots=Range(0,255), spells=Array(Range(0,69),20),
                    maxRounds=stat, turns=stat, sound=Text(32))
# One extra cast, one Arrow victory, the order's lesson and a hit lesson.
castMessage = record("CastMessage", text=Text(200), sound=Text(13))
castFinish = record("CastFinish", recast=bool, turns=stat, arrowWins=stat, closed=Array(bool,70),
                    messages=Array(castMessage,4))
event("BattleCast", dict(step=Choice("prepare quantity watch summon boost offer begin resolve setup visible round turn opening reflect remember recall"), battle=battleContext,
      cast=castContext, hex=integer, leader=adventurer, name=Text(40), known=bool,
      subject=battleStack, armies=Range(0,21), vacant=Array(bool,187), health=stock, tier=integer,
      order=castOrder, targets=Array(castTarget,42), learned=Array(bool,70), mirrorEffect=integer,
      afterMorale=bool, afterTactics=bool, savedSlots=Range(0,255)),
      dict(charge=stock, effect=Range(0,86), flashes=Range(0,8), prompt=Text(300),
           quantity=stock, creature=creatureId, learn=bool, lessonPower=Range(0,2),
           notice=Text(220), locations=Range(0,22), hexes=Array(Range(0,186),22), summonSound=Text(32),
           bonus=castBonus, practice=spellPractice, change=castChange, finish=castFinish,
           force=castForce, opening=Range(0,69), gift=spellGift, openingRounds=stat, openingMastery=mastery,
           openingTargets=Array(bool,21), target=Range(-1,20), strike=battleSpell, memory=castMemory), actions=True)
# Live and estimated spell damage after creature resistance, before school
# protection. The base is the amount before creature resistance. Caster means
# a hero casting as an action. Source is a casting stack, with selection -1
# for its own spell. Guard is the target's leader. Absent IDs are -1.
# Worn lists physical slots, including an assembly only once.
damageHero = record("DamageHero", hero=Range(-1,155), level=integer, specialty=Range(-1,27),
                    spellSpecialty=Range(-1,69), reborn=bool, skills=Array(mastery,28),
                    worn=Array(Range(-1,170),19))
# A pair of battlefield leaders, indexed by army side. These stay tied
# to their armies even when the acting stack is controlled by its enemy.
damageTeam = record("DamageTeam", leader=damageHero, human=bool, name=Text(36), career=career,
                    officer=officer, power=integer, mana=integer, maximum=integer,
                    ward=mastery, aura=mastery, resisted=stat, efficiency=integer,
                    victories=Array(stat,3), discoveries=Array(stat,6))
foresight=record("Foresight", spell=Range(0,69), power=stat)
spellPower=record("SpellPower", mana=integer, maximum=integer, arrows=stat, rings=stat, foresight=foresight)
strikeQuote = record("StrikeQuote", spell=Range(0,69), power=spellPower, upgrade=stat, factor=integer)
strikeCandidate = record("StrikeCandidate", stack=battleStack, disabled=bool)
event("BattleStrike", dict(battle=battleContext, impact=battleImpact,
                           step=Range(0,8), visible=bool, teams=Array(damageTeam,2),
                           quote=strikeQuote, fired=bool, kills=Range(0,42), fresh=bool, drain=stock, slayer=bool,
                           stage=Choice("response after contact complete"), ambush=bool, acting=bool, formation=formation,
                           respond=bool, consumed=stock, sourceMarked=bool, targetMarked=bool,
                           foes=Array(strikeCandidate,21), left=battleCells, right=battleCells),
      dict(response=Choice("keep grant deny"), source=strikeChange, target=strikeChange,
           resume=Range(0,8), quote=Range(0,69), area=strikeArea,
           study=bool, credit=Range(0,4), follow=Choice("none counter shot"), followTarget=Range(-1,20),
           cast=battleSpell, extraTurn=bool, arrival=arrival,
           left=battleEdits, right=battleEdits), actions=True)

hitOrder=Choice("none move defend attack shoot cast other hero")
hitCast=record("HitCast", spell=Range(0,69), turns=stat, rank=mastery)
# Spell state includes creature effects such as paralysis.
spellState = record("SpellState", turns=Array(integer,81), rank=Array(integer,81))
# Advanced Classes adjust a spell before dodge. The acting stack is the
# source of the impact. A Brute values the aimed army independently of the
# victim. Only a live correction may request changes to troops or rewards.
schoolImpact = record("SchoolImpact", order=hitOrder, automatic=bool, paid=bool,
                      opening=bool, boosted=bool, week=Range(0,46), mines=stat,
                      gold=stock, tier=integer, effects=spellState,
                      aim=battleStack, power=spellPower, upgrade=stat, upgrades=Array(stat,70),
                      cast=bool, guarded=bool, accumulated=stock)
schoolEffects = record("SchoolEffects", cost=stat, mana=stat, gold=amount, dealt=stock,
                       stride=integer, speed=integer, defense=integer, influence=hitCast,
                       burn=Range(-1,2147483647), gains=stat, mine=bool, arrow=bool, lesson=bool,
                       notes=Array(Text(200),2))
# Adjacent cells follow the game's six directions. The engine resolves a
# single impact per stack even when a wide creature occupies two cells.
impactNeighbor = record("ImpactNeighbor", stack=battleStack, living=bool, undead=bool)
impactNeighbors = Array(impactNeighbor,6)
# A live physical reaction sees the original action and the spell
# history of each side. The current impact can be only one of its hits.
spellHistory = record("SpellHistory", battle=Array(bool,70), round=Array(bool,70), water=bool, earth=bool)
# A mark follows a single occupant. A rule can tie its lifetime to the
# cancellation of one influence or consume it on a physical reaction.
spellMark = Range(0,80)
spellMarks = record("SpellMarks", value=Array(stock,81), expire=spellMark)
reactionFacts = record("ReactionFacts", casts=Array(spellHistory,2), source=spellMarks, target=spellMarks,
                       controller=Range(0,1), casting=bool, aimed=bool, probe=spellMark, vulnerable=bool,
                       aim=battleStack, aimMarks=spellMarks, aimSpells=spellState, formation=formation)
reactionEffects = record("ReactionEffects", sourceShown=Range(0,86), healingShown=Range(0,86),
                         steal=Choice("none attack defense speed damage"), stolen=stock,
                         leech=spellMark, healing=stock, consume=Array(spellMark,2),
                         summon=spellMark, arrival=arrival, sound=Text(32),
                         scatter=spellMark, splash=stock, reflection=memoryEdit, reflectSpell=spellMark)
physicalFacts = record("PhysicalFacts", source=spellState, target=spellState, guard=battleActor,
                       guardDistance=integer, neighbors=impactNeighbors, sourceCharges=Array(bool,81), targetCharges=Array(bool,81),
                       opening=bool, block=bool, luck=integer,
                       aimed=bool, fortunate=bool, order=Choice("none attack shoot"), reaction=reactionFacts,
                       human=bool, plans=Array(workshopPlan,2))
physicalEffects = record("PhysicalEffects", sounds=Array(Text(32),10), shown=Array(Range(0,86),6),
                         notes=Array(Text(200),16), casts=Array(hitCast,4),
                         attack=integer, defense=integer, speed=integer, blind=bool,
                         mana=stock, goods=Array(stock,7), dealt=stock, drain=stock, burn=stock,
                         sourceCharge=Range(0,80), targetCharge=Range(0,80), emptyShots=bool, showLuck=bool,
                         redirect=bool, transfer=stock, absorbed=Text(200), cloud=bool, splash=stock,
                         spread=Array(bool,6), track=bool, trackPower=Range(0,50000), reaction=reactionEffects)
# Secondary damage can hit other occupants on the defender's side,
# cast a fixed-power bolt, change HP per creature or recoil on the source.
secondaryImpact=record("SecondaryImpact", radius=Range(0,2), nearby=stock, effect=Range(0,86),
                       flash=Range(0,86), spell=Range(0,69), power=stock, health=Range(-1000,1000),
                       recoil=stock, cue=battleCue)
# Physical adjustment runs on hits and estimates, before impact. Base
# stays unchanged as each listener starts with the latest damage. At impact
# a stopped blow can still have a reported amount. Zero alone is a contact.
damageContext = record("DamageContext", battle=battleContext, impact=battleImpact,
                       caster=damageHero, guard=damageHero, spell=integer, selection=integer, base=damage,
                       step=Choice("magic adjust impact quantity ward correction study chance fortune artillery shield burn contact reaction secondary radius activeSpell siege"), slayer=integer, stopped=bool,
                       teams=Array(damageTeam, 2), school=schoolImpact, physical=physicalFacts)
event("BattleDamage", dict(hit=damageContext, left=battleCells, right=battleCells, targetMark=wrapping),
      dict(damage=damage, cue=battleCue, pose=bool, stop=bool, consume=bool, school=schoolEffects, physical=physicalEffects,
           secondary=secondaryImpact,
           left=battleEdits, right=battleEdits, targetMark=memoryEdit), actions=True)
# Chance is the target's resistance before the Unicorn aura. Posts are
# the Ammo Cart, Ballista and Tent on their own side of the battlefield.
spellResistance = record("SpellResistance", friendly=bool, shooter=bool, antiMagic=bool, posts=Array(bool,3))
artillery = record("Artillery", side=Range(0,1), blocked=bool, bonus=stock, multiplier=Range(0,20))
event("BattleEstimate", dict(hit=damageContext, cast=castContext, leader=adventurer, order=castOrder, answer=bool,
                             left=battleCells, right=battleCells,
                             resistance=spellResistance, luck=integer, artillery=artillery),
      dict(damage=damage, quantity=stock, creature=creatureId, help=Text(400), chance=Range(0,100),
           roundChance=bool, fortune=Choice("stock good bad"), radius=Range(0,2), applies=bool), query=True, preview=True)


event("Artifact", dict(id=integer), dict(cost=amount, rarity=Range(0, 5), late=bool, disabled=bool,
                                     spell=Range(-1, 69), stats=Array(Range(-20, 20), 4),
                                     freeAttack=bool, backpackIncome=bool, slot=Range(0, 14),
                                     stowDuplicate=Choice("never human always")))
# For rules, refillItem selects a full morning refill (-1 for none).
# At ordinary, rate either replaces the base or supplements its skill floor.
# At a meeting the pair is in encounter order but their last shared day
# is independent of which hero moved.
manaPhase = Choice("rate rules before ordinary after display limit meeting")
manaPartner = record("ManaPartner", hero=Range(0,155), level=integer, mana=integer,
                     maximum=integer, scholar=Range(0,10000), specialist=bool)
event("ManaRecovery", dict(maximum=integer, mysticism=advanced, specialist=bool,
                           charm=bool, talisman=bool, orb=bool, well=bool,
                           difficulty=Range(0, 4), guild=Range(0, 5), visit=bool,
                           phase=manaPhase, mana=integer, level=integer, human=bool,
                           flat=Range(0,10000), percent=Range(0,100), supply=stat,
                           knowledge=integer, intelligence=Range(0,10000), specialtyRate=Range(0,25),
                           day=stock, last=stock, pair=Array(manaPartner,2), base=integer),
      dict(rate=amount, details=Text(420), mapHint=Text(300), mode=Choice("normal adjust replace supplement"),
           mana=integer, capacity=stock, mark=bool, shared=Array(Range(0,65535),2),
           refillItem=Range(-1,170)), query=True)


# The table covers all four movement masteries. Level -1 is the base
# table, otherwise mastery is the traveler's actual Pathfinding skill.
event("TerrainCost", dict(surface=Range(0, 12), level=integer, mastery=mastery,
                          ability=integer, subject=integer), dict(cost=Array(Range(0, 1000), 4)), query=True)
event("MapRules", dict(surface=amount, water=amount),
      dict(land=bool, disableArtifacts=Array(bool, 144), disableSpells=Array(bool, 70),
           disableSkills=Array(bool, 28), logisticsText=Text(256)))
event("Navigation", dict(mastery=mastery, specialist=bool),
      dict(board=Range(-1, 20000), seaPercent=Range(0, 200), specialtyPercent=Range(0,200)))
event("SailingSkill", dict(known=Array(mastery, 28), university=bool), dict(replace=Range(-1, 27)))


event("Combination", dict(slot=Range(0, 3)),
      dict(product=Range(-1, 170), count=Range(0, 12), parts=Array(Range(0, 170), 12)))
event("Backpack", dict(water=bool, inventory=inventory), dict(movement=Range(0, 3000)), query=True)


# A town receives the accumulated wages of all stacks sent to work.
# Wages, the percentage increase and the invested reserve compose in
# priority order. The selected hero's contribution uses the same floors.
event("TownIncome", dict(hall=Range(1,4), grail=bool, workers=stock, estates=stock,
                         base=stock, reserve=stock, focused=stock),
      dict(total=stock, contribution=stock), query=True)
# Checkbox numbers are army slots. The selected army is kept across
# the dialog and all marked stacks must still match the offer.
workerSource = Choice("pass empty defenders visitor")
workerArmy = record("WorkerArmy", hero=integer, slots=Array(troopSlot,7),
                    fight=Array(stock,7), names=Array(Text(40),7))
event("Workforce", dict(town=integer, owner=Range(0,7), current=stock,
                        defenders=workerArmy, visitor=workerArmy, memory=memoryCells),
      dict(source=workerSource, title=Text(200),
           offers=Array(record("WorkOffer", wage=stock, label=Text(128)),7),
           memory=memoryEdits), actions=True)
# A hero steps onto or against a map object. "Visiting" comes before the
# game's own visit and may take its place. "Visited" comes after it.
event("Visiting", dict(hero=Ref("Hero"), object=Ref("Object"), human=bool), dict(handled=bool))
event("Visited", dict(hero=Ref("Hero"), object=Ref("Object"), human=bool), dict())
# The map is read and nothing is drawn yet: no hero has risen to a level and
# no tavern shows anybody.
event("MapRead", dict(), dict())
# The first day is about to begin. The whole map is in place. The game still
# prepares things itself between the listeners, see beginMap.
event("MapPrepared", dict(), dict())
# A day dawns, before the first player's turn.
event("DayStarted", dict(), dict())
# A player's turn begins or ends. "first" marks the first turn of a day.
event("TurnStarted", dict(player=Ref("Player"), first=bool), dict())
event("TurnEnded", dict(player=Ref("Player")), dict())
# A hero is about to take a step. The land ahead is already seen, the hero
# still stands on the old square and has not paid for the step. It is not
# taken if the hero is lost or taken elsewhere here.
event("Stepping", dict(hero=Ref("Hero"), here=Ref("Square"), ahead=Ref("Square")), dict())
# A new week, once the towns, dwellings and sites of the map have grown and
# before its first day dawns. The month is new too if "game.week" is 1.
event("WeekStarted", dict(), dict())
# A player is out of the game. What was theirs still flies their flag.
event("PlayerLost", dict(player=Ref("Player")), dict())
# The game works out a number of a town. "value" starts as the game's own
# result and passes through every rule. "income" is the gold of a day.
# "growth" is what the dwelling "id", 0 to 13, breeds in a week.
townNumber = Choice("income growth")
event("TownNumber", dict(what=townNumber, town=Ref("Town"), id=integer, base=integer),
      dict(value=integer), preview=True)
# A person clicks a square of the map that has been explored. "object" is
# what covers it. The game does nothing more with a click a rule handled.
event("MapClicked", dict(player=Ref("Player"), square=Ref("Square"), object=Ref("Object"), right=bool,
                         shift=bool, ctrl=bool, alt=bool), dict(handled=bool))
# The computer asks what a visit is worth to its hero. "value" and the result
# start as the game's own estimate. At zero the hero does not go there.
event("Weighing", dict(hero=Ref("Hero"), object=Ref("Object"), value=integer), dict(value=integer), preview=True)
# The player points at a map object or right-clicks it. The result starts
# as the game's own text. "hero" is the selected hero of that player, and
# "object" is the entrance where the object has one. A popup can show one
# picture, a kind and a number as in dialogs, -1 for none.
event("Looking", dict(object=Ref("Object"), hero=Ref("Hero"), player=Ref("Player"), popup=bool, text=Text(768)),
      dict(text=Text(768), picture=Range(-1, 64), number=integer), preview=True)
# Two heroes of one team meet, before they trade spells and troops. "hero"
# came to "other". "human" says that a person plays them.
event("HeroesMeet", dict(hero=Ref("Hero"), other=Ref("Hero"), human=bool), dict())
# A hero has reached a level. The primary skill and the skills to choose
# from come next. "setup" is a level of the starting experience, before the
# first day. A note is one more line in the level window.
event("LevelGained", dict(hero=Ref("Hero"), level=integer, setup=bool), dict(note=Text(80)))
# A town is about to change hands. Both owners are still as before.
# "gift" is a handover, not a conquest.
event("TownCaptured", dict(town=Ref("Town"), former=Ref("Player"), incoming=Ref("Player"),
                           visible=bool, gift=bool, tyrant=bool), dict())


event("AITown", dict(neutral=bool, human=bool, player=Range(0, 7), rival=bool),
      dict(value=Range(0, 10000000), radius=Range(0, 16)))
event("CityCapacity", dict(tier=Range(0, 6), town=Range(0, 8), growth=stat,
                            citadel=bool, castle=bool, horde=bool, secondHorde=bool,
                            computer=bool, difficulty=Range(0, 4), population=stock, fight=stock),
      dict(limit=Range(0, 32767), wages=stock))


event("ShareExperience", dict(teacher=Text(64), student=Text(64), female=bool,
                              mastery=mastery, credit=damage, movement=integer,
                              available=integer, human=bool),
      dict(experience=damage, cost=damage, prompt=Text(440)))
event("StartingArmy", dict(ability=integer, subject=integer, result=creatureId,
                           tier=integer, siege=mastery, artillery=mastery, aid=mastery,
                           neutralUpgrades=bool, tavern=bool, day=integer, returnDay=integer, generated=bool,
                           resultTier=integer, resultFight=integer),
      dict(creatures=Array(creatureId, 3), machines=Array(bool, 3), budget=amount))
event("ArmyBudget", dict(fight=Array(integer, 3), budget=amount), dict(counts=Array(amount, 3)))


event("AvoidSpell", dict(creature=creatureId, indirect=bool, disabled=bool),
      dict(evade=bool, log=Text(160)))
# ECombatAction in game order. Keep the requested order across changes of
# controller and carry the selected action through the end of its turn.
battleOrder = Choice("none spell move defend retreat surrender melee shoot wait catapult cast cure skip ability")
# A committed hostile spell can change target once. The host offers only
# valid stacks in formation order. A zero generation marks a missing choice.
redirectStack = record("RedirectStack", generation=stock, unit=integer, count=stock,
                    mirror=bool, chance=Range(0,100))
battleAid = record("BattleAid", level=integer, skill=mastery, specialist=bool,
                   defense=integer, owned=integer, wounded=bool)
# Total healing for the active stack, with the part eligible for a reroll
# and the actual range to show when hovering over a wounded stack.
battleTreatment = record("BattleTreatment", power=damage, reroll=damage,
                         low=damage, high=damage, machines=bool)
battleScrolls = record("BattleScrolls", seed=integer, x=integer, y=integer, z=integer,
                       object=integer, enemy=integer, hero=integer, ready=bool,
                       scrolls=Range(0,5), spells=Array(Range(0,69),5),
                       chance=Range(0,200), stacks=Range(0,42), targets=Range(0,187))
reinforcementHex = record("GuardHex", unit=creatureId, count=amount, hex=Range(0,186), ally=bool)
# The current living stacks use the same side * 21 + slot addressing as
# deployment. A zero generation never grants authority over that slot.
sceneMember = record("SceneMember", unit=integer, generation=stock, hex=integer, tier=integer, health=integer,
                     living=bool, fireShield=bool, counterstrike=bool)
battleStudy = record("BattleStudy", lessons=Array(integer,4), pools=Range(0,15), altars=Range(0,15))
# Services use the same entrance name from placement through combat.
siteAttach = Choice("none magicWell fountainOfFortune marketOfTime arena blackMarket buoy marlettoTower "
                    "faerieRing fountainOfYouth gardenOfRevelation hillFort hutOfMagi idolOfFortune library "
                    "schoolOfMagic magicSpring mercenaryCamp mermaid mysticalGarden oasis observatory "
                    "pillarOfFire schoolOfPower rallyFlag stables temple thievesDen tradingPost "
                    "learningStone treeOfKnowledge university schoolOfWar waterWheel wateringHole windmill")
battleScene = record("BattleScene", site=Range(-1,99), severity=amount, human=bool, level=integer,
                     seed=integer, place=Array(integer,3), expanded=bool, champion=stock,
                     study=Array(battleStudy,2), mana=integer, spent=bool,
                     members=Array(sceneMember,42), attach=siteAttach)
sceneEffect = record("SceneEffect", op=Choice("none activate influence cast attempt ground"),
                     source=Range(0,41), target=Range(0,41), hex=Range(0,186),
                     spell=Range(0,80), rank=mastery, power=Range(0,200))
# Per-side stat and spell proposals. The script chooses the recipients by
# physical slot. Temporary spell payments are restored after the last echo.
sceneGroup = record("SceneGroup", units=Array(bool,21), health=Array(stock,21), spells=Array(battleSpell,4),
                    attack=stat, defense=stat, speed=stat)
scenePlan = record("ScenePlan", effects=Array(sceneEffect,24), title=Text(40), redraw=bool,
                   focus=Range(0,41), cue=battleCue, stacks=Array(reinforcementHex,15),
                   clear=bool, message=Text(160), timing=Choice("after before arrival"),
                   groups=Array(sceneGroup,2), echo=Array(bool,21), loan=Range(0,100), refresh=bool)
# Effects run in request order. Resume requests fresh stack identities and
# active spells after the preceding batch has finished. The history is public
# combat state, while left and right are private to the listener.
effectPhase = Choice("order resolve round turn summoned terrain")
effectOp = Choice("none influence duration cancel heal count grow speed attack shots trap burn withdraw boost fortify release")
effectCommand = record("EffectCommand", op=effectOp, target=Range(0,41), spell=spellMark,
                       rank=mastery, value=stock, hex=Range(0,186), visual=Range(0,86), sound=Text(32))
effectMember = record("EffectMember", actor=battleActor, spells=spellState, affected=bool,
                      previousHex=integer, before=integer, removed=Range(0,4),
                      wide=bool, second=integer, nearWall=bool, fortified=bool,
                      originalHealth=integer, boosted=bool)
effectCell = record("EffectCell", adjacent=Array(integer,6), open=bool)
effectScale = record("EffectScale", times=stock, divisor=stock)
effectReturn = record("EffectReturn", count=Range(0,10000), health=effectScale, damage=effectScale, spells=Array(hitCast,2))
event("BattleEffects", dict(phase=effectPhase, step=Range(0,5), battle=battleContext,
      order=battleOrder, side=Range(0,1), actor=Range(-1,41), aim=Range(-1,41), donor=Range(-1,41),
      cast=castContext, schools=Range(0,15), expert=integer, pending=bool, life=stock, bodies=bool,
      wall=bool, fire=stock, returned=bool, returnable=bool,
      teams=Array(damageTeam,2), members=Array(effectMember,42), hexes=Array(effectCell,187),
      left=battleCells, right=battleCells),
      dict(resume=Range(0,5), history=Array(spellHistory,2), marks=Array(spellMarks,42),
           track=bool, watch=spellMark, removal=spellMark, probe=spellMark,
           wall=bool, mines=Range(0,1), clearFire=bool, resetMorale=bool, morale=Choice("none own foe"),
           arrival=effectReturn, count=Range(0,400), commands=Array(effectCommand,400),
           massEffect=Range(0,86), massSound=Text(32), left=battleEdits, right=battleEdits), actions=True)
battleReadiness = record("BattleReadiness", commander=bool, heals=bool, revivable=bool,
                         officer=officer, formation=formation)
battleSupport = record("BattleSupport", heal=stock, revive=stock, reload=Range(0,255),
                       arrival=arrival, cue=battleCue)
# Modifiers address the order's actual target. A listener can remember
# both stacks for a single follow-up after the next stack is selected.
# The same generation follows a change of form, never a replacement.
orderArmy=record("OrderArmy", present=bool, leader=adventurer, plan=workshopPlan, name=Text(36),
                 officer=officer, commanded=bool, capacity=integer, marked=bool, tier=integer, tent=Text(64))
orderAlly=record("OrderAlly", generation=stock, count=stock, initial=stock, wound=integer, temporary=bool)
orderChange=record("OrderChange", morale=bool, follow=bool, again=Array(bool,2), note=Text(120),
                   wound=Array(bool,21), dispel=Array(bool,76), attack=stat, defense=stat, speed=stat, health=stat)
orderRecovery=record("OrderRecovery", count=stock, initial=stock, wound=stock, capacity=stock, healed=stock,
                     improve=Range(-1,4), learned=Text(200), note=Text(200), extra=Text(200), empty=Text(200))
# Every eligible target carries its own adjacent free hexes, including
# the far half of a wide stack. A zero generation is not a target.
raidTarget = record("RaidTarget", generation=stock, unit=integer, hex=integer,
                    count=Range(0,12), landings=Array(Range(0,186),12))
raidParty = record("RaidParty", count=amount, idle=bool, targets=Array(raidTarget,21))
raidOrder = record("RaidOrder", strike=bool, slot=Range(0,20), hex=Range(0,186), unit=creatureId,
                   attack=stat, defense=stat, hp=stat, low=stat, high=stat, speed=stat,
                   freeAttack=bool, noMorale=bool, noLuck=bool, fireImmune=bool,
                   antiMagic=Range(0,255), mastery=mastery,
                   sound=Text(9), leaveEffect=Range(0,86), leaveDelay=Range(0,1000),
                   single=Text(24), plural=Text(24), appear=Text(80), leave=Text(80))
event("BattleAction", dict(stage=Choice("before order concluding after round turn equipment aim regroup activate environment measure ready modifiers acted selected aimed spent redirect"),
                           battle=battleContext, actor=battleStack, target=battleStack,
                           requested=battleOrder, order=battleOrder, spell=integer,
                           attacker=integer, defender=integer, guards=Array(redirectStack,21),
                           receivers=Array(stock,21), aid=battleAid, treatment=battleTreatment,
                           hand=battleScrolls, scene=battleScene, memory=memoryCells, training=bool, options=battleReadiness, raid=raidParty,
                           previous=battleStack, human=bool, army=orderArmy, spent=Array(bool,2), allies=Array(orderAlly,21),
                           left=battleCells, right=battleCells),
      dict(left=battleEdits, right=battleEdits,
           attack=Range(-10000,10000), defense=Range(-10000,10000), frenzy=bool,
           notice=Text(256), command=Choice("keep cancel defend skip"),
           redirect=bool, through=Range(0,20), reflect=bool, destination=Range(0,20), redirectCue=battleCue,
           prepare=bool, treatment=battleTreatment, scene=scenePlan, memory=memoryEdits, measure=bool, support=battleSupport,
           change=orderChange, recovery=orderRecovery, raid=raidOrder,
           scroll=Choice("keep enable disable charge cast aim"), chance=Range(0,200),
           index=Range(0,4), target=Range(0,186)), actions=True)

# Each side may need tactical resolution for abilities the strategic
# estimate cannot simulate. Troops reflect this encounter's actual army.
event("BattleSimulation", dict(hero=integer, specialty=integer, skills=Array(integer,28),
                               worn=Array(bool,171), army=bool, troops=Array(stock,197)),
      dict(tactical=bool), query=True, preview=True)

# A field or action rule has already granted an order. Its target can be
# chosen only from the legal enemies in the second snapshot. An opening
# machine shot can use a single piece with a bounded damage multiplier.
orderTarget = record("OrderTarget", stack=battleStack, value=integer, distance=stock, damage=stock)
grantDecision = Choice("pass cancel aim choose")
event("GrantedOrder", dict(stage=Choice("prepare target"), battle=battleContext, actor=battleStack,
                           opening=bool, equipment=bool, ability=Choice("bolt shot pursue"),
                           skills=Array(mastery,28), targets=Array(orderTarget,21)),
      dict(decision=grantDecision, multiplier=mastery, target=Range(0,20), notice=Text(120)), actions=True)

event("StackAction", dict(creature=creatureId, name=Text(128), count=damage, initial=damage,
                          health=damage, hp=damage, casts=integer, impaired=bool,
                          speed=stat, distance=integer, alternate=bool, computer=bool,
                          enemy=bool, target=creatureId, targetName=Text(128),
                          living=bool, summoned=bool, machine=bool, tier=integer,
                          fight=integer, baseFight=Array(integer,197), targetHp=damage,
                          remaining=damage, number=damage),
      dict(action=Choice("none damage sacrifice"), damage=damage, count=damage, lost=damage,
           rank=damage, hover=Text(256), cue=battleCue), actions=True, preview=True)


event("Guardian", dict(artifact=integer, quality=integer, difficulty=integer, day=integer),
      dict(monster=creatureId, attack=stat, defense=stat, hp=amount, speed=stat,
           minimum=amount, maximum=amount, spells=stat, counters=stat, free=bool,
           twice=bool, around=bool, prompt=Text(420), description=Text(200)))
event("Reinforce", dict(hp=damage, charges=stat), dict(creature=creatureId,
                         count=amount, radius=Range(0, 19), notice=Text(128)))


event("Tyrant", dict(difficulty=Range(0, 4), towns=Range(0, 72),
                     limit=Range(1, 8), name=Text(48)),
      dict(take=bool, taverns=bool, mines=bool, unguarded=bool, heroes=Range(0, 8),
           resources=bonus, message=Text(256)))
event("Raid", dict(day=integer, human=bool, neutral=bool, fort=bool, difficulty=Range(0, 4), roll=chance),
      dict(invade=bool, chance=chance, resources=bonus, days=Range(0, 128), experience=amount,
           spells=Range(0, 10), maxLevel=Range(0, 5), equipment=bool,
           tier=Range(0, 6), weeks=amount))
event("RaiderArmy", dict(weeks=amount, tier=Range(0, 6), base=Array(creatureId, 7),
                         upgrades=Array(creatureId, 7), growth=Array(stat, 7),
                         upgradeGrowth=Array(stat, 7)),
      dict(creatures=Array(creatureId, 7), counts=Array(amount, 7)))




# The accepted pass names the new settlement after its entrance has been
# placed. The host keeps the original bill and buildings from the quote.
event("DragonTown", dict(faction=Range(0, 8), towns=Range(0, 72), clear=bool,
                          stock=Array(integer, 7), existing=Array(Text(32),72), accepted=bool),
      dict(build=bool, price=Array(amount, 7), name=Text(32),
           fort=Range(0, 3), guild=Range(0, 5), message=Text(600)))


# Bound movement endpoints. Two-slot operations use positions 0 and 1.
# In a whole-army operation positions 7..13 belong to the incoming army.
# Sync and restore reconcile one saved row with the current occupant.
# A changed species can be a native upgrade, a transformation or a fresh stack.
stackMove = Choice("split combine merge trade arrival upgrade recruit replace purchase camp reform sync restore inherit")
stackPortion = record("StackPortion", unit=integer, count=stock, experience=wrapping,
                      banner=Range(-1,8), banners=amount)
stackAward = record("StackAward", experience=wrapping, banner=Range(-1,8), banners=amount)
event("StackChange", dict(kind=stackMove, slots=Range(1,14), before=Array(stackPortion,14),
                          unit=Array(integer,14), count=Array(stock,14), sources=Array(Range(0,16383),14),
                          upgraded=bool),
      dict(refuse=bool, after=Array(stackAward,14)), query=True)

# The creature table starts with the imported lines. Kind and detail carry
# the byte codes of crexpbon.txt. A zero kind marks a free row.
rankByte = Range(0,255)
rankRow = record("RankRow", kind=rankByte, detail=rankByte, level=Array(rankByte,11))
rankRows = Array(rankRow,14)
event("CreatureRanks", dict(unit=creatureId, basic=bool,
                            penetration=Range(0,100), slowImmune=bool),
      dict(rows=rankRows), query=True)
# Stat gains are relative to the original values. Each flag request
# applies to the matching ability row only, once when it changes.
stackStats = record("StackStats", hp=wrapping, speed=wrapping, attack=wrapping, defense=wrapping,
                    low=wrapping, high=wrapping, shots=wrapping, spells=wrapping, responses=wrapping)
event("StackBonuses", dict(unit=creatureId, rank=Range(0,10), previous=Range(-1,10),
                           level=integer, banner=Range(-1,8), sheet=bool, meleeOnly=bool,
                           keepAbilities=bool, plain=bool, original=integer, base=stackStats, rows=rankRows),
      dict(gain=stackStats, traits=Array(Range(-1,1),14)), query=True)

# The current form and the lines it actually uses can differ, particularly
# for guards, transformed stacks and commanders. A rank of -1 has no lines.
activeTalent = record("ActiveTalent", kind=rankByte, detail=rankByte, level=rankByte, previous=rankByte)
stackPowers = record("StackPowers", unit=creatureId, count=stock, initial=stock, rank=Range(-1,10),
                     banner=Range(-1,8), commander=bool, rows=Array(activeTalent,14))
talentTest = Choice("armor brave fear rebirth stare blow hatred defense farShot pastWalls closeShot "
                    "charge cheerful shelter returnAttack discount resist preserve shield")
event("StackTalent", dict(test=talentTest, stack=stackPowers, enemy=creatureId, base=integer,
                          original=integer, fear=bool, spell=integer, level=integer,
                          schools=integer, friendly=bool, clone=bool),
      dict(value=wrapping, active=bool), query=True)

# Resolve one effect before asking for the next. A continuation must move
# forward, so even nested casts and summons have a bounded number of steps.
talentStep = Choice("block regenerate deploy turn enchant guard before after hit impact")
talentScope = Choice("self allies both")
talentWard = record("TalentWard", spell=Range(0,80), rank=mastery, turns=Range(0,1000),
                    scope=talentScope, resisted=bool)
talentBlock = Choice("none full partial")
# The hit phase samples an ordered list after dropping illegal spells.
# With no eligible choices the direct spell remains the fallback.
weightedCast = record("WeightedCast", spell=Range(0,80), weight=stat)
event("StackTrigger", dict(step=talentStep, cursor=Range(0,42), stack=stackPowers, earlier=Range(-1,10),
                           hp=integer, baseHp=integer, living=bool, summoned=bool, clone=bool, trained=bool,
                           opponent=creatureId, opponentHp=integer, opponents=stock, opponentLiving=bool,
                           active=bool, day=integer, round=integer, human=bool, profession=integer,
                           worn=Array(bool,171), prayer=bool, commanderRegen=bool,
                           nativeRegen=bool, topHealth=Array(integer,9), damage=integer, multiplier=stock,
                           shot=bool),
      dict(resume=Range(0,42), block=talentBlock, part=rankByte, chance=rankByte, damage=integer, heal=stock,
           rearm=bool, counters=Range(-1,1000), wards=Array(talentWard,3),
           spell=Range(-1,80), rank=mastery, power=stat, turns=Range(0,1000),
           unit=creatureId, count=stock, clone=bool, redraw=bool, copies=Range(0,6), stationary=bool,
           multiplier=stock, effect=Range(-1,86), note=Text(512),
           candidates=Array(weightedCast,16), pause=bool))

# Cumulative rank thresholds include zero and the reserve limit (11).
# Levels are the raw zero-based creature levels. The original form is
# absent when the stack has not changed shape.
rate = Range(0,10000)
training = record("TrainingPolicy", army=rate,garrison=rate,base=rate,human=rate)
event("StackProfile", dict(creature=creatureId, level=integer, original=creatureId,
                           originalLevel=integer, experience=wrapping),
      dict(steps=Array(amount,12), rank=Range(0,11), single=amount,
           share=Range(0,100)), query=True)
trainingMode = Choice("set add rank shift offset grant hero drill settle share guard")
# Settle carries a pending battle award for the survivors at the moment
# combat ended. Share copies from a live leader, including unsigned XP.
event("StackTraining", dict(mode=trainingMode,
                            profile="StackProfileResult", value=wrapping, experience=wrapping,
                            unit=creatureId, count=stock, banner=Range(-1,8),
                            human=bool, rates=training, initial=wrapping, survivors=stock),
      dict(experience=wrapping, changedRank=bool), query=True)
# A loss supplies the victim and fresh kills. Value is per casualty.
# At award time defeatedShares and defeated are the quotient and
# remainder of the accumulated value divided among surviving troops.
battleCredit = Choice("award loss")
event("BattleExperience", dict(creature=creatureId, level=integer, troops=stock, defeated=stock,
                               human=bool, garrison=bool, experience=wrapping, banner=Range(-1,8),
                               defeatedShares=stock, stage=battleCredit, victim=creatureId, killed=stock,
                               rates=training, fight=Array(wrapping,197),
                               profile="StackProfileResult"),
      dict(experience=stock, rank=Range(0,11), notice=Text(80), promoted=bool, value=stock), query=True)
event("BannerOrders", dict(action=Range(0, 10), equipped=Array(Range(-1, 8), 7),
                           saved=Array(Range(-1, 8), 7)),
      dict(options=Array(Range(-1, 8), 7), remember=bool), query=True)
bannerCommand = Choice("pass message menu take")
event("BannerMenu", dict(hero=Text(32), equipped=bool, slot=Range(-1,6), right=bool,
                         ctrl=bool, shift=bool, alt=bool),
      dict(action=bannerCommand, title=Text(200), options=Array(Text(100),12), selected=Range(0,11)), query=True)


# Resolve names and flags once for the book, the scroll and the combat log.
scrollSpec = record("ScrollSpec", target=Choice("none enemy ally dispel teleport scatter obstacle wall siege"),
                    description=Text(480), failure=Text(120))
spellAim = Choice("stock plain damage revive animate cure sacrifice teleport obstacle")
bookLine = Choice("stock plain damage heal hypnotize mine rise chain summon")
spellCaption = record("SpellCaption", aim=spellAim, book=bookLine)
# The source call chooses the mounted text sheets. The subsequent calls
# resolve every row against the names in the chosen sheet.
summonChoices = record("SummonChoices", messenger=creatureId, greater=creatureId, orb=Range(-1,170))
# A ward is a worn artifact subject to the Orb of Vulnerability. Hidden
# traps require surprise. Hostile traps can also hit enemies who see them.
spellRecipient = Choice("any living undead nonliving")
spellTrap = Choice("ordinary hidden hostile")
spellLimits = record("SpellLimits", ward=Range(-1,170), recipient=spellRecipient, trap=spellTrap,
                     creatureResistance=bool, mixedSummons=bool, fullArmyWarning=bool)
event("SpellDefinition", dict(id=Range(0, 80), flags=integer, karma=integer, name=Text(40), sheetName=Text(40), source=bool),
      dict(level=Range(0, 5), schools=Range(0, 15), cost=Array(stat, 4), power=integer,
           effect=Array(integer, 4), probability=Array(Range(0, 100), 9),
           value=Array(integer, 4), damage=bool, text=Choice("stock scripts classes"), adventure=bool,
           scroll=scrollSpec, caption=spellCaption, sheet=Text(32), rumours=Text(32),
           summon=summonChoices, recast=bool, limits=spellLimits), query=True)


event("ClassIdentity", dict(hero=Range(0, 155), profession=Range(0, 17), ability=integer, subject=integer),
      dict(name=Text(36), path=Range(0, 2), removeBook=bool))


# Leaving the decision at "keep" preserves the current hero. A campaign
# transfer starts with the four saved draws. Only new heroes use the name,
# primary skills and spellbook, and advance the birth counter.
rebirthCause = Choice("recruit defeat campaign")
rebirthDecision = Choice("keep apply retry")
event("Rebirth", dict(profession=Range(0, 17), land=bool, expanded=bool, again=bool,
                      draws=Array(Range(0, 15), 4),
                      units=Array(creatureId, 7), banned=Array(bool, 28), unavailable=Array(bool, 70),
                      fallback=bool, cause=rebirthCause, hero=Range(0,155), birth=stock,
                      previousAbility=integer, previousSubject=wrapping),
      dict(decision=rebirthDecision, path=Range(-1, 1), draws=Array(Range(0, 15), 4),
           primary=Array(Range(0, 99), 4), ability=Range(0, 7),
           subject=Range(0, 196), second=creatureId, upgrade=creatureId, spell=Range(-1, 69),
           name=Text(13), machine=Range(-1,6), book=bool))
# The hero learns the two skills in this order, both at the same level.
event("RebornSkills", dict(profession=Range(0, 17), path=Range(-1, 1), ability=Range(0, 7),
                           subject=Range(0, 196), flags=Range(0, 7), school=Range(0, 15), banned=Array(bool, 28)),
      dict(skill=Array(Range(-1, 27), 2), mastery=mastery))
event("RebornText", dict(ability=Range(0, 7), subject=Range(0, 196), names=Array(Text(40), 3)),
      dict(text=Text(420), title=Text(80)))
# The spell specialty is the candidate aura. A changed stack earns the
# presentation once per side. Sound names are stems from the .82M archive.
event("AuraNotice", dict(aura=Range(0, 69), hero=Text(24)), dict(text=Text(140), sound=Text(9), effect=Range(-1,86)))
event("BattleTraits", dict(unit=creatureId, aura=Range(-1, 69)),
      dict(attack=integer, defense=integer, speed=integer, low=integer, high=integer))


event("BountyBoard", dict(tiles=amount), dict(slots=Range(1, 8)))
# One equipment roll per calendar month (unsigned short), one spell per
# three points of Knowledge (byte) plus one for a qualifying specialist.
event("Bounty", dict(day=integer, nextDay=integer),
      dict(spawn=bool, reward=stock, nextDay=integer, experience=stock, equipment=Range(0, 65535),
           patrol=Range(0, 127), grant=bonus))
event("RogueKit", dict(day=integer, knowledge=Range(0, 255), wisdom=mastery, specialty=integer, subject=integer,
                       book=bool), dict(book=bool, learns=bool, spells=Range(0, 86), maxLevel=Range(0, 5)))
event("RogueGift", dict(day=integer), dict(rarity=Range(1, 31)))
event("RogueArmy", dict(day=integer, fight=Array(amount, 147)),
      dict(units=Array(Range(0, 146), 4), counts=Array(stock, 4)))
event("RogueDay", dict(phase=Choice("income recruits"), tier=Array(Range(-1, 7), 7)),
      dict(grant=bonus, experience=amount, increase=Array(Range(0, 100), 7)))
# "lines" are the texts of the window from top to bottom, "close" the hint of its
# button. Without lines the message is an ordinary one.
event("BountyNews", dict(kind=Choice("wanted kingdom over"), hero=Text(32), reward=stock),
      dict(message=Text(400), lines=Array(Text(120), 4), close=Text(80)))


achievement = Choice("treasure collector dragonbane raider wisdom inspector punisher inquisitor "
                     "ruffian courier witcher defender invader slayer scholar")
rewardMachine = record("RewardMachine", unit=creatureId, cost=integer, lost=bool)
rewardMerit = record("RewardMerit", kind=achievement, gain=Range(0, 1000000))
event("Achievement", dict(kind=achievement, hero=Text(64), progress=stock, gain=integer,
                          human=bool, difficulty=Range(0, 4), roll=chance, detail=bool, amount=stock),
      dict(progress=stock, rank=Range(0, 9), effect=Range(0, 4500), increase=bool,
           trigger=bool, message=Text(420), title=Text(96), note=Text(256),
           goal=Text(200), hint=Text(64), close=Text(64), panel=bool, captions=Array(Text(64), 2)))


nightKind = Choice("stash merchant instructor mentor ghost necromancer hoarder conflict assassins")
nightSite = record("NightSite", kind=nightKind, resource=Range(0, 6), quantity=stock,
                   unit=creatureId, other=creatureId, subtype=integer, variant=integer)
troop = record("Company", unit=creatureId, count=stock, level=integer, fight=integer, hp=integer,
               price=integer, experience=stock, tenth=stock, living=bool,
               shooter=bool, flyer=bool, undead=bool)

editCommand = Choice("close toggle hero town more troops training gear experience bonus spells primary skills owner resources report luck morale movement mana building slot reveal hide scroll levels ranks roster selectHero selectPlayer machines book commander henchman items map tools battle day terrain event fastBuild teleport place inspect multicast damage coordinates passability clear activate deactivate scanner chooseTool selectTown removeAll spellsAll maxMachines limit artifactsAll next reset commandClass commandPower commandLevel commandAbility commandGear henchUnit henchLevel henchRank henchBanner skillTable clearSkills spellTable stack victories center")
# Every offer describes one whole stack. Slot 0..6 is the garrison,
# 7..13 the visitor. A target of -1 cannot be bought in this town.
upgradeOffer = record("UpgradeOffer", source=creatureId, target=creatureId, count=stock, price=Array(stock, 7))
upgradeQuote = record("UpgradeQuote", town=integer, guest=integer, governor=integer, wallet=wallet,
                      units=Array(upgradeOffer, 14))
screen = Choice("adventure battle hero meeting town recruit hall kingdom options guild townMenu battleMargin spellbook dialog")
# Normalize host input before invoking a rule. Slot numbering starts at
# zero within the named control. Only a digit has a number, only a placed
# extension control has a button name. Logical keys never carry scan codes.
screenDevice = Choice("keyboard left right")
screenKey = Choice("none A B C D E F G H I J K L M N O P Q R S T U V W X Y Z "
                   "F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12 digit space tilde pageUp pageDown other")
screenRole = Choice("none button map kingdom adventureOptions systemOptions nextHero endTurn "
                    "heroPortrait heroLocator townLocator portrait name classLabel artifact backpack spellbook "
                    "backpackArrow backpackView army primary experience experienceIcon mana luck morale specialty "
                    "questLog garrison visitor garrisonSlot visitorSlot general surrender guild guildSpell enemyHero markedSpell "
                    "movementBar manaBar")
screenAction = Choice("none consume notice save load edit trainer mode career panel order navigate "
                      "banner upgrade inspect surrender research prompt preference cast assign clear study")
screenPanel = Choice("none difficulty portals enhancements townMenu peons achievements commander messages week")
screenMove = Choice("none route selectHero dismissHero")
screenSave = Choice("none S F5")
screenMode = Choice("none melee ranged magic")
screenOrder = Choice("none wait defend")
inspection = record("Inspection", rank=mastery, guild=integer, town=integer, mana=integer,
                    hero=Text(80), female=bool, subject=Text(140), subjectFemale=bool, dist2=integer, radius=integer)
inspectionCost = record("InspectionCost", mana=Range(0,32767), movement=bool, levels=Range(0,5))
followers = record("Followers", count=amount, idle=bool, own=bool, held=bool, button=bool)
# A prompt continues only the claiming listener. mapHero is a visible hero
# belonging to the viewer. A hidden location supplies no identity or name.
event("ScreenCommand", dict(screen=screen, device=screenDevice, down=bool, key=screenKey, digit=Range(-1,9),
      step=Range(0,8), reply=integer, mapHero=integer, mapName=Text(48),
      townShortcut=bool, shift=bool, ctrl=bool, leftCtrl=bool, alt=bool, heldA=bool,
      role=screenRole, slot=Range(-1,29), skillsArea=bool, covered=bool, button=Text(24), hero=integer, player=integer,
      network=bool, scanner=bool, tool=Range(0,9),
      localSide=bool, people=bool, actor=creatureId, magicWeek=Range(0,46),
      stockChanges=Array(wrapping,7), enhancements=Range(-1,511), friendly=bool, upgrades=upgradeQuote, sight=inspection,
      followers=followers, spell=Range(-1,69), tactics=bool, cast=bool, unlimited=bool),
      dict(action=screenAction, panel=screenPanel, move=screenMove, save=screenSave, mode=screenMode, order=screenOrder,
           entry=editCommand, selection=Range(-1,9), selected=Array(bool,14), prompt=prompt,
           notice=Text(768), popup=bool, allowNative=bool, picture=Range(-1,40), item=integer,
           inspect=inspectionCost, pause=bool), actions=True)
# Game Enhancement Mod. A negative flag value defers to the launcher's profile.
gemFlags=Range(-1,511)
townContext = record("TownContext", town=integer, faction=integer, visiting=integer,
                     garrison=integer, options=gemFlags)
# Town menu rows carry their icon dimensions, caption and help. A row is
# activated by name on the declaring module with a fresh city snapshot.
# A listener declares its own controls. Coordinates belong to the requested
# surface and options rows have only a caption and help. The native window
# binds names to their declaring listeners and resolves keyboard shortcuts.
controlKey = Choice("none pageUp pageDown")
replacement = Choice("none questLabel dismissLabel")
screenControl = record("ScreenControl", name=Text(24), sprite=Text(16), caption=Text(160),
                       x=Range(0,4096), y=Range(0,4096), width=Range(0,4096), height=Range(0,4096),
                       key=controlKey, replaces=replacement, hint=Text(200), help=Text(480), optional=bool,
                       needsTownMenu=bool)
# A dialog query describes one existing confirmation button by its sprite.
# The same shortcut decision is available before a scenario starts.
# The player presses a key on a screen of the game, before the game acts on
# it. The first rule that sets "handled" takes it. "key" is one of the
# catalog's `key` list. "hero" and "town" are those the screen shows, or
# the selected hero on the adventure map.
event("KeyPressed", dict(screen=screen, key=Range(0,88), shift=bool, ctrl=bool, alt=bool,
                         player=Ref("Player"), hero=Ref("Hero"), town=Ref("Town")),
      dict(handled=bool))
# The player clicks something on a screen, before the game acts on it. The
# first rule that sets "handled" takes it. "slot" counts the places of one
# kind from zero, "button" names a button of a rule. "hero" or "town" is
# the one the item stands for, or the one the screen shows. A click on the
# map has its square in "x", "y" and "z", and "object" unless it is bare.
event("Clicked", dict(screen=screen, item=screenRole, slot=Range(-1,71), button=Text(24),
                      right=bool, shift=bool, ctrl=bool, alt=bool,
                      player=Ref("Player"), hero=Ref("Hero"), town=Ref("Town"), object=Ref("Object"),
                      x=integer, y=integer, z=integer),
      dict(handled=bool))
# The line below the screen, or with "popup" the box beside the mouse, is
# about to describe an item. The result starts as the game's own text,
# empty where the game says nothing.
event("Describing", dict(screen=screen, item=screenRole, slot=Range(-1,71), popup=bool,
                         player=Ref("Player"), hero=Ref("Hero"), town=Ref("Town"), text=Text(768)),
      dict(text=Text(768)), preview=True)

event("ScreenControls", dict(screen=screen, player=integer, enhancements=Range(-1, 511),
                             width=Range(0,4096), height=Range(0,4096), room=Range(0,16), city=townContext,
                             sprite=Text(64)),
      dict(count=Range(0, 16), items=Array(screenControl, 16), spellBar=bool, confirmSpace=bool,
           backpackArrows=bool), query=True, preview=True)
# The first message replaces the base text. Suffixes follow in listener order.
hintKind = Choice("date route surrender status help guild upgrade markedSpell spell guildCount")
previewLine = Choice("none book hit rise heal loss sacrifice raise")
spellPreview = record("SpellPreview", line=previewLine, pattern=Text(320), spell=Range(-1,80), unit=Text(96),
                      low=integer, high=integer, count=integer, start=integer, health=integer, total=integer, wound=integer)
event("ScreenHint",dict(kind=hintKind, screen=screen, player=integer, module=Text(65),
      button=Text(24), original=Text(480), name=Text(48), cost=integer, available=integer,
      enhancements=Range(-1, 511), offer=upgradeOffer, wallet=wallet, before=Text(96), after=Text(96),
      hour=Range(0,23), minute=Range(0,59), second=Range(0,60), battery=Range(-1,100), slot=Range(-1,29),
      preview=spellPreview),
      dict(message=Text(480), suffix=Text(128)),query=True, preview=True)
event("WorldReady", dict(loading=bool, generated=bool, campaign=bool, name=Text(260),
                         width=integer, height=integer, levels=Range(1, 2), day=integer,
                         difficulty=integer, players=Array(seat, 8)),
      dict(notice=Text(400),trainer=bool,coordinates=bool))


# Every stage selects its listeners before taking any random draws.
# The shared pass follows entrance coordinates. Settle uses dwelling pool order.
# Scatter uses free squares instead of map objects. A merchant can ask
# once for an artifact from the native pool and then quote the rolled item.
siteStage = Choice("replace seed convert stock settle scatter mood strength diplomacy")
siteQuality = Choice("none treasure minor major common relic")
siteMonster = record("SiteMonster", count=Range(0,4095), gold=integer, mood=Range(0,31),
                     tier=integer, locked=bool, fight=integer, comparison=integer, options=challenge)
siteAction = Choice("none darkness market rune scholar chest artifact dwelling bank encounter mood strength")
event("MapScan", dict(stage=siteStage, squares=stock, land=bool, options=challenge),
      dict(count=Range(0,4), kinds=Array(Range(0,231),4), scatter=amount,
           attempts=Range(0,100), excluded=Array(bool,171), compare=creatureId), query=True)
event("MapSite", dict(object=integer, subtype=integer, x=integer, y=integer, z=integer,
                      terrain=integer, width=integer, levels=integer,
                      stage=siteStage, allowed=Array(bool,10), land=bool, expanded=bool,
                      upgrade=creatureId, level=integer, upgradeLevel=integer, upgradeFight=integer,
                      day=amount, artifact=Range(-1,170), rarity=integer, troops=Array(creatureId,126),
                      monster=siteMonster),
      dict(action=siteAction, spell=Range(0,9), lesson=Range(0,31), gold=Range(0,7500),
           quality=siteQuality, recruits=Array(gift,4),
           guards=Array(gift,7), loot=Array(amount,7), site=nightSite,
           mood=Range(0,15), count=Range(0,4095)), actions=True)
# The displayed skill, the saved rank and the three original proficiencies
# share a single skill slot. Zero is reserved for an empty slot.
event("Warfare", dict(change=Choice("initialize set cycle choose members"),
                      current=integer, skill=integer, level=mastery,
                      mastery=Array(mastery, 3)),
      dict(representative=Range(-1, 27), level=mastery, members=Array(Range(0, 27), 3)))
event("WarfareText", dict(level=mastery), dict(text=Text(1024)))
event("FieldHospital", dict(skills=Array(mastery,28), level=integer, specialty=Range(-1,27),
                            upgraded=bool, equipped=bool, bank=bool, deployed=stock),
      dict(tents=Range(0,1000), spells=Range(0,3), lessons=Array(Range(0,69),3),
           spell=Range(0,69), mastery=mastery, power=stock))
event("TownRoster", dict(town=Range(0,8), tier=Range(0,6), expanded=bool),
      dict(basic=creatureId, upgrade=creatureId, castleReduction=Range(0, 50)))


event("ElementalWard", dict(spell=integer, school=integer, harmful=bool, enchantment=bool,
                            wards=Array(Range(-1, 3), 4), rounds=integer), dict(rounds=integer))


# An id of zero describes an ordinary map object by object and subtype.
# A store holds up to 1023 bundles. Its AI value is expressed in units of
# a resource the game can price. An empty bundle size leaves the store idle.
siteSupply = record("SiteSupply", resource=Range(0,7), bundles=Range(0,1023), size=Range(0,1000),
                    currency=Range(0,6), worth=Range(0,1000), stocked=Text(400), empty=Text(400))
# A named service can use a lasting map entrance without allocating a
# Pyramid subtype. Only ordinary visits with an intact trigger are offered.
# early sites initialize with chests during conversion, in reverse map order.
lessonPeriod = Choice("none early late")
# A localSlot of 1..8 makes that personal cell specific to this entrance
# and hero. A zero value keeps all personal cells shared across copies.
# Player records keep the first two cells per player at this entrance.
# Artifact orders are invoiced against the staged service for this site.
# A prayer or numbered supply uses the first personal cell. penaltySlot
# names two adjacent cells (one-based) for a day's Power loss and size.
event("Landmark", dict(id=Range(0,99), object=Range(0,231), subtype=Range(0,65535), mithril=bool,
                       attach=siteAttach),
      dict(name=Text(84), hint=Text(240), weekly=bool, monthly=bool, localSlot=Range(0,8),
           riddles=bool, supply=siteSupply, attach=siteAttach, nativeHint=bool, early=bool, species=bool,
           artifactOrders=bool, playerRecords=bool, filterSpells=bool, lendsMastery=bool, portal=bool,
           lessons=lessonPeriod, prayer=bool, supplySlot=Range(0,3), penaltySlot=Range(0,7),
           replace=bool))
# One icon of a message, in the numbers of the dialogs: 0-7 resources, 8 an
# artifact, 20 a skill, 21 a creature. A kind of -1 is no icon.
picture = record("Picture", kind=Range(-1,36), id=integer)

# A hidden square is a virtual visit owned by the module that placed it.
# The hero, date, human status, army and resources are in the usual visit.
searchParty = record("SearchParty", site=nightSite, mana=integer, movement=integer, troops=Array(troop,7),
                     inventory=inventory, wearing=bool, fits=Array(bool,19),
                     prices=Array(stock,64), quality=Array(integer,64),
                     mithril=bool, names=Array(Text(40),3), fight=Array(integer,197), hp=Array(integer,197),
                     tier=integer, value=integer)
# The player may open the portrait when look is set. Revise prompts
# the same module for fresh terms when the player returns.
visitCards = record("VisitCards", payment=resourceDelta, spendMana=stock, spendMovement=stock,
                    primary=Range(-1,3), points=Range(0,3), slot=Range(-1,6), train=bool,
                    exchange=creatureId, amount=Range(0,32767), guards=creatureId, count=Range(0,32767),
                    ally=creatureId, aided=Range(0,32767), buy=Range(-1,170), sell=Range(-1,63),
                    hire=amount, gold=stock, text=Text(720), question=Text(160),
                    visitor=picture, look=bool, revise=bool, hints=Array(Text(40),3),
                    pictures=Array(picture,3), captions=Array(Text(24),3),
                    refuse=Text(720), done=Text(512), partly=Text(240),
                    gains=Array(picture,8), large=bool, refresh=bool)
visitOrigin = Choice("direct adjacent nested search")
# Only the host holds map coordinates and a hero ID across a dialog. Each
# delivery gets a fresh view and the listener's own memory for this hero.
adventure = record("Adventure", object=integer, subtype=integer, x=integer, y=integer, z=integer,
                   origin=visitOrigin, human=bool, hero=integer, level=integer,
                   day=integer, week=integer, wallet=wallet, army=Array(troopSlot,7))
lesson = record("AdventureSpell", id=Range(-1,69), level=integer, known=bool, value=integer, name=Text(96))
lessonKind = Choice("none primary secondary spell")
siteLesson = record("SiteLesson", kind=lessonKind, topic=Range(-1,69), name=Text(128),
                    mastery=mastery, full=bool, human=bool, blocked=bool, discount=Range(0,90))
adventureOffer = record("AdventureOffer", visit=adventure, used=bool, book=bool, wisdom=integer,
                        lesson=siteLesson, freeSpell=Range(0,9),
                        seen=bool, known=bool, remaining=stat,
                        spells=Array(lesson,2), primary=Array(integer,4), experienceFactor=integer,
                        experienceIncrement=integer, experienceValue=integer, goldValue=integer)
# Chest seeds belong to the map. Only an accepted cache award retires them.
adventureCache = record("AdventureCache", lessons=Array(integer,4), available=integer, warfare=Range(0,27),
                        mastery=Array(mastery,28), prices=Array(integer,7), upgrades=Array(creatureId,7),
                        rolls=Array(integer,9), mine=integer, mineKind=integer, mineIncome=integer,
                        mineName=Text(60), full=Text(256),
                        spellNames=Array(Text(40),5), skillNames=Array(Text(40),28))
cachePrize = Choice("none upgrade artifacts skill mine scroll")
adventureMark = Choice("none seen used today cache pickup lesson stone spentStone weekly")
goodsKind = Choice("none chest pile fire bank artifact")
adventureGoods = record("AdventureGoods", kind=goodsKind, resource=Range(-1,7), artifact=Range(-1,170),
                        original=stock, quantity=stock, limit=stock, unit=integer,
                        movement=integer, saved=integer, refund=amount, prompt=Text(420),
                        notice=Text(600), noticeAmount=stock)
spellCatalog = record("SpellCatalog", levels=Array(integer,70), allowed=Array(bool,70), names=Array(Text(40),70))
# A taught spell identifies a shelf. A pickup can grant spells only
# from the catalog authorized by the current map and profile.
# Disabled means the site has no Commander decision. Absence and death
# have distinct stone prompts, and only the latter permits revival.
pupilStatus = Choice("disabled alive dead absent")
companionLesson = record("CompanionLesson", status=pupilStatus, enhanced=bool, limit=Range(0,6),
                         maxRank=Range(0,5), name=Text(32), stones=Array(Range(0,100000),4),
                         faction=Range(0,8), skills=Array(Range(0,5),6), abilities=integer, lessons=integer)
trainingChoice = Choice("none rank ability boost revive")
visitOperation = Choice("unchanged adjust recruit convert retrain dismiss casualties")
# Adjust is a signed change. Recruit and retrain specify the new unit and
# count. Conversion starts fresh training and keeps the existing count
# when count is zero. Conversion and voluntary dismissal require no banners.
# A confirmed hazard can inflict casualties on the specified unit. Its
# count is the positive number lost, never the number of survivors.
visitStack = record("VisitStack", kind=visitOperation, unit=creatureId, count=wrapping)
adventureChange = record("AdventureChange", payment=resourceDelta, army=Array(visitStack,7),
                         memory=memoryEdits, teach=Choice("none first second"), take=bool,
                         unique=bool, learn=Array(bool,70), cast=bool,
                         mark=adventureMark, primary=Array(Range(0,127),4),
                         promote=bool, forgetSkill=bool,
                         training=trainingChoice, trait=Range(0,14), points=Range(0,100000),
                         duration=Range(0,7), harvest=harvestChange,
                         prize=cachePrize, prizeId=integer, curses=Range(0,15),
                         experience=stock, mana=Range(0,32767))
adventureOption = record("AdventureOption", id=Range(0,255), change=adventureChange,
                         proceed=bool, again=bool, after=Text(400), denied=Text(256), receipt=picture)
adventureMode = Choice("pass normal refuse give confirm choose select cards")
adventureOutcome = Choice("normal refused cancelled accepted")
entryTask = Choice("none trail monsters remember deliver")
event("AdventureEnter", dict(visit=adventure, memory=memoryCells, companion=memoryCells,
                             obelisk=integer, unlock=stock, mapRules=integer, player=memoryCells,
                             classes=bool, market=bool, cargo=Array(stock,8), guard=guardView,
                             water=bool, name=Text(32)),
      dict(block=bool, enemy=creatureId, count=amount, text=Text(400), found=Text(300),
           task=entryTask, ask=bool, declined=Text(300), item=Range(0,7), cargo=stock,
           player=memoryEdits, payment=resourceDelta, memory=memoryEdits, companion=memoryEdits,
           guard=guardChange), actions=True)
event("AdventureUse", dict(offer=adventureOffer, cache=adventureCache, goods=adventureGoods,
                           companion=companionLesson, harvest=harvestView,
                           catalog=spellCatalog, seed=integer, luck=mastery,
                           memory=memoryCells, name=Text(32), title=Text(160),
                           messages=Array(Text(512),7), search=searchParty),
      dict(mode=adventureMode, text=Text(1280), pictures=Array(picture,3), see=bool,
           # Skill art uses Dlg_NPC2.def and its own caption and right-click hint.
           badge=Range(0,101), caption=Text(256), hint=Text(512),
           options=Array(adventureOption,2), pick=Range(0,255), cards=visitCards), actions=True)
# Original flags and subjects stay fixed. Each listener sees fresh facts
# about the hero and the uncovered site, even when a town replaced it.
adventureProgress = record("AdventureProgress", previousFlags=wrapping, flags=wrapping,
                           spell=integer, book=bool, known=bool, learned=bool,
                           skill=integer, previousSkill=integer, mastery=integer,
                           stocked=bool, empty=bool, previousOwner=integer, owner=integer,
                           resource=integer, inspector=stock, scholar=stock, computer=bool, difficulty=integer)
# A visit remembers the actual disposition, including accepted stacks
# dismissed from a full army. It cannot be inferred from troop counts.
encounter = record("AdventureEncounter", outcome=Choice("pending defeated recruited fled"),
                   artifact=integer, room=bool, taken=bool)
visitTask = Choice("none review town monsters passage remember")
event("AdventureEnd", dict(visit=adventure, memory=memoryCells, outcome=adventureOutcome, choice=Range(0,255),
                           arrived=bool, sameObject=bool, currentPlayer=bool, remaining=integer,
                           collected=bool, amount=stock, encounter=encounter,
                           beforeMana=integer, mana=integer, knowledge=integer,
                           intelligence=integer, specialist=bool, lastDay=integer,
                           classes=bool, name=Text(36), learning=Range(0,5), specialty=integer,
                           room=Array(integer,4), town=integer, market=bool, progress=adventureProgress),
      dict(change=adventureChange, task=visitTask, forget=bool, merit=achievement, gain=Range(-1,1),
           gift=bool, text=Text(480), picture=picture, held=Text(240)), actions=True)
# site is a map-authored WoG subtype. Ordinary services use attach instead.
# An unregistered object has site zero and no attachment.
landmarkView = record("LandmarkView", site=Range(0,99), state=Array(integer,8), personal=Array(integer,8),
                      day=integer, week=integer, seen=bool, guarded=bool, randomMap=bool,
                      backpack=Range(0,64), canTravel=bool, base=Array(integer,4),
                      mastery=Array(mastery,28), freeSlots=stock, attach=siteAttach)
# Access is queried only for a visitor carrying restrictions or a haunted town.
# The same answer governs path planning, map passability and entry.
adventureAccess = record("AdventureAccess", fates=Array(bool,63), haunted=bool, owner=integer,
                         garrison=bool, destroyed=integer, destroyer=integer, duration=integer)
dwellingView = record("DwellingView", site=Text(100), owner=integer, ally=bool, ownerName=Text(96),
                      heroOnSite=bool, recruits=Array(gift,4))
# The options of the Difficulty Mod for mixed armies, once a map runs with them.
mixRules = record("MixRules", chosen=bool, enabled=bool, preset=Range(0,4), minimum=Range(0,7), maximum=Range(0,7),
                  spread=Range(0,5), mapScale=amount, scale=amount, aggression=Range(-10,10), relentless=bool,
                  byFaction=bool, allied=bool, low=Range(-6,0), high=Range(0,6), exact=bool, regular=bool, move=bool)
band = record("AdventureBand", count=stock, left=bool, name=Text(96), item=Text(128))
queryPurpose = Choice("value hint popup experience access join terms upgrade disposition notice")
event("AdventureQuery", dict(offer=adventureOffer, landmark=landmarkView, purpose=queryPurpose, hint=Text(512), access=adventureAccess,
                             companion=companionLesson, stock=dwellingView, disposition=integer, placedBy=integer,
                             mastery=mastery, artifacts=Range(0,3), band=band, mix=mixRules,
                             upgrades=Array(creatureId,7), difficulty=integer, discount=Range(0,90)),
      dict(handled=bool, value=integer, hint=Text(512), picture=picture, blocked=bool, mood=Range(0,31),
           stay=bool, upgrades=Array(bool,7)), query=True)
itemInPack = record("PackItem", id=integer, scroll=integer)
scrollSource = record("ScrollSource", slot=Range(-1,63), worn=bool)
# The contracts provider chooses a journal site and a period start. Expiry
# keeps the effects already recorded for the current day.
caveJournal = record("CaveJournal", cargo=Array(stock,8), pools=Range(0,15), altars=Range(0,15), since=stock)
visitJob = Choice("none takeMine attack steal trail revealHeroes revealTowns hideHeroes hideTowns")
caveSearch = Choice("artifact scroll box well obelisk")
species = record("Species", unit=creatureId, count=stock, level=integer, value=stock, growth=integer,
                 damage=integer, hp=integer, speed=integer, charges=integer, shots=integer,
                 hits=Array(bool,11), shooter=bool, archer=bool, weekly=bool,
                 times=stock, steps=Array(stock,5), acquired=Array(bool,11), one=Text(64), many=Text(64))
# An improvement affects the species everywhere. Only the visitor's
# army provides the sacrifice. A slot of -1 means no improvement.
speciesImprovement = record("SpeciesImprovement", slot=Range(-1,6), sacrifice=amount,
                            steps=Array(amount,5), ability=Range(0,11), title=stock,
                            attack=stat, defense=stat, damage=amount, hp=amount, speed=stat,
                            growth=amount, shots=amount, charges=stat, value=stock)
# Row positions may change after the game resumes. Keep the last quoted
# identity and optional source slot through confirmation. Zero means no key.
visitKey = record("VisitKey", id=Range(0,52767), slot=Range(-19,2147483647))
visitReply = Choice("pass claim refuse cancel enterTavern")
# Only an answered riddle may award a duration and one native hero fate.
sphinxFate = record("SphinxFate", kind=Range(0,65), value=Range(-1,500), days=Range(0,7))
# The question sheet is localized game data. The rule compares query with
# its accepted answers, requesting another page only while more is true.
question = record("VisitQuestion", answers=Array(Text(256),8), more=bool, caption=Text(128),
                  refused=Text(512), right=Text(512), wrong=Text(512))
visitAction = Choice("finish menu amount portal again battle town input find travel ask offer choose order pick box riddle fate answers stage inspect")
visitRefresh = Choice("none locators dialog afterMessage")
visitSettlement = Choice("none cancel refuse")
event("Visit", dict(site=Range(0,99), attach=siteAttach, x=integer, y=integer, z=integer, terrain=integer,
                    hero=integer, player=integer, human=bool, day=integer, week=integer,
                    level=integer, experience=integer, movement=integer, mana=integer,
                    maxMana=integer, luck=integer, freeSlots=integer, towns=integer, power=Array(integer,4),
                    base=Array(integer,4), mastery=Array(mastery,28), wallet=wallet,
                    state=Array(integer,8), personal=Array(integer,8),
                    phase=integer, choice=integer, selection=visitKey, value=integer, riddles=stock, question=question,
                    expanded=bool, mithril=bool,
                    town=integer, warfare=Range(0,27), daily=integer, spellbook=bool,
                    troops=Array(troopSlot,7), roster=Array(creatureId,14),
                    # A site offering species lessons gets its current roster.
                    # Other sites have speciesCount = -1.
                    species=Array(species,7), speciesCount=Range(-1,197),
                    costs=Array(integer,197), health=Array(integer,197),
                    items=Array(itemInPack,64), prices=Array(integer,171),
                    faction=Array(integer,197), fight=Array(integer,197), basic=Array(creatureId,63),
                    learned=Array(bool,70), allowed=Array(bool,70), rarity=Array(integer,171),
                    randomMap=bool, victory=bool, guarded=bool, hazard=bool, difficulty=Range(0,4),
                    contracts=bool, journal=caveJournal, mine=integer, victim=integer, thief=integer, loot=integer,
                    mineResource=Range(-1,6), thiefOwner=Range(-1,7), lootSlot=Range(-1,18),
                    victimName=Text(32), thiefName=Text(32),
                    worn=Array(Range(-1,170),19), enhanced=bool,
                    seed=integer, query=Text(84), found=bool, targetX=integer, targetY=integer, targetZ=integer,
                    targetInstance=integer, targetSubtype=integer, targetCovered=bool,
                    match=integer, search=caveSearch, heroName=Text(32),
                    memo=Array(integer,4), helped=bool, mineOwner=integer, victimOwner=integer, victimSex=Range(0,1),
                    victimStrength=integer, lootName=Text(64), female=bool,
                    wornSpells=Array(Range(-1,69),19), hits=integer,
                    # Artifacts: the base price also of a banned one, and the kind of place on
                    # the body (1 head to 6 torso, 7 ring, 8 feet, 9 the five others).
                    worth=Array(integer,171), places=Array(integer,171), banned=Array(bool,171)),
      # "battle" shows its prompt only to a hero who loses, "travel" on arrival.
      # "stow" sends the artifact straight to the backpack.
      # "ask" is a yes or no. Accepting a hazard with it permits casualties
      # on the next step. "offer" is a menu that also goes on after Cancel.
      # "choose" a choice between two pictures. "pick" is the same with Cancel, which
      # comes back as -1. Pictures of artifacts, skills and creatures take their names from
      # choices[0..2] and what a right click tells from choices[3..5].
      # "memo" reaches the next steps of the visit. "joiner" is a stack that asks
      # what to do when the army is full. "look" shows the target for milliseconds.
      # "seen" marks the site even on refusal. Only a claim can close it to computers.
      # "consume" takes artifacts from the body and "discard" from the backpack. "doff"
      # puts a worn one into the backpack before the new one comes.
      # "town" picks one of the player's towns, "order" takes troops from the town in
      # memo[0], out of its garrison if memo[1] is 1. Their answers come as choice.
      # "box" is any window of ERM's IF. Its choice is the row or picture from 0, and
      # -1 after Cancel; a line of text comes as query.
      # A riddle can specify prompt and caption, or request a row of the
      # installed question sheet. The player's text comes back in query.
      # "stage" commits a named choice bound to this map object. "inspect"
      # only requests its quote. Continue at phase on success or at otherwise
      # on failure. Use command for a named battle or an invoiced lesson too.
      # settleChoice keeps the accepted selection when a later choice is
      # cancelled. "refuse" keeps it even if the later offer becomes invalid.
      # masteryUntil is the first day without the borrowed mastery.
      dict(reply=visitReply, action=visitAction, keys=Array(visitKey,12), box=box, prompt=Text(4608), memo=Array(integer,4),
           riddle=stock, caption=Text(128), fate=sphinxFate, command=Text(33), otherwise=Range(0,10000),
           settleChoice=visitSettlement, returnView=bool, requireArmy=bool, hazard=bool, moraleLimit=Range(0,127),
           waitForView=bool, hideArtifactNames=bool, refresh=visitRefresh,
           joiner=creatureId, joining=stock, stow=bool, look=Range(0,5000), pictures=Array(picture,3), choices=Array(Text(114),11),
           sound=Text(16), phase=Range(0,10000), maximum=amount, state=Array(integer,8), personal=Array(integer,8),
           payment=resourceDelta, power=Array(Range(-99,99),4), experience=stock,
           mana=integer, movement=integer, skill=Range(-1,27), rank=mastery, masteryUntil=stock,
           stacks=Array(visitStack,7), improve=speciesImprovement, refreshFunds=bool, remove=Range(-1,63),
           artifact=Range(-1,170), spell=Range(-1,69), reveal=Range(0,60),
           enemy=creatureId, quantity=amount, severity=amount,
           search=caveSearch, target=Range(-1,170), pick=stock,
           includeSelf=bool, underVisitors=bool, wrapPick=bool, requireTarget=bool,
           journal=caveJournal, job=visitJob, lead=Range(0,3), radius=Range(0,60),
           # "tear" consumes the exact scroll teaching "spell". "returnPrize" gives back the last award. "hire" opens the window in which the
           # player moves these stacks into the army. "daily" goes back to the site.
           tear=scrollSource, returnPrize=bool, hire=Array(creatureId,7), hired=Array(stock,7), daily=integer, expose=Range(0,32767), bring=Range(0,100), scroll=Range(-1,69), consume=Array(bool,19), discard=Array(bool,64), doff=Range(-1,18),
           morale=Range(-3,3), luck=integer, seen=bool, closed=bool), actions=True)


# First turn of the day. A school's offer is read as "daily" during a visit.
# The Academy and the School of Wizardry draw at different times on Mondays.
event("Lessons", dict(day=integer, site=Range(1,99), level=Array(Range(0,5),70), prices=Array(integer,171)),
      dict(today=integer))
# The level of a banned spell is 0.
siteGuard = Choice("keep clear set")
event("SiteStart", dict(site=Range(0,99), level=Array(Range(0,5),70), prices=Array(integer,171),
                        attach=siteAttach, x=integer, y=integer, z=integer),
      dict(state=Array(integer,8), guard=siteGuard))
event("PrayerRecall", dict(spell=Range(0,69)), dict(message=Text(200)))
event("Prayer", dict(side=Range(0,1), stack=Range(0,20), spell=Range(0,69), cursed=bool,
                     unit=Range(-1,196), recanter=bool, inhibition=bool, dragons=bool, vulnerability=bool),
      dict(duration=Range(0,100), mastery=mastery))


event("Battlefield", dict(object=integer, subtype=integer, terrain=integer, magic=integer,
                          opponent=bool, siege=bool, quick=bool), dict(stem=Text(7)))
event("Backdrop", dict(variants=Range(1,101), tile=Range(0,255)),
      dict(index=Range(0,100)))
# Defense and any secondary target apply to the current shot only.
event("Bolt", dict(unit=creatureId, source=Range(0,186), target=Range(0,186),
                   defense=integer, shielded=bool),
      dict(pierce=Range(0,100), defense=integer), preview=True)
event("Piercing", dict(hits=bool, attack=integer, defense=integer, count=stock, hero=bool, archery=mastery,
                       bow=bool, string=bool, arrows=bool, bless=Range(-1,3),
                       curse=Range(-1,3), shield=Range(-1,3), frontShield=Range(-1,3)),
      dict(percent=stat, damage=stock))
# The map encounter survives a rematch. The rolled seed belongs to this
# encounter only. The roster and board are read afresh after placement.
battleEncounter = record("BattleEncounter", unit=creatureId, count=stock, human=bool,
                         counter=stock, roll=Range(0,9), seed=stock)


# Price a spell before changing mana, movement or troops. Automatic casts
# can compare all four creature choices in the same read-only snapshot.
event("AdventureMagic", dict(spell=Range(-1,69), cursed=bool, power=integer, mana=integer,
                            used=bool, skills=Array(mastery,4), levels=Array(mastery,4),
                            fits=Array(bool,4), learned=Array(bool,4), prices=Array(amount,4),
                            units=Array(creatureId,4), counts=Array(stock,4),
                            purpose=Choice("cast book movement automatic"), human=bool,
                            maxMobility=integer, mastery=mastery, effect=integer),
      dict(unit=creatureId, count=stock, cost=amount, notice=Text(240),
           action=Choice("normal stop recruit"), weekly=bool, movement=stock, sound=Text(32)), query=True)


weekKind = Choice("ordinary monster resource player inferno")
# Each hero has seven entries starting at hero * 7. A value of -1 means
# an unavailable creature, an unowned hero or an unoccupied slot.
calendarDraw = Choice("schedule refresh sample seer")
calendarStory = record("CalendarStory", requested=bool, hero=Text(80), female=bool, forecast=Text(140))
calendarDecision = Choice("pass keep set")
event("CalendarPlan", dict(phase=calendarDraw, current=weekKind, subject=Range(-1,196),
                           previous=weekKind, preceding=Range(-1,196), pending=weekKind, grail=bool,
                           alive=Array(bool,8), owners=Array(Range(-1,7),156),
                           troops=Array(Range(-1,196),156*7), values=Array(integer,197),
                           ordinary=Array(bool,197), wandering=Array(integer,197), levels=Array(integer,197),
                           weekday=integer, ranks=Array(mastery,8), story=calendarStory),
      dict(decision=calendarDecision, kind=weekKind, subtype=Range(0,196),
           reader=Range(-1,8), message=Text(640)), actions=True)
# Descriptions and right-click reports never draw. "week" counts completed weeks.
calendarPhase = Choice("describe notice")
event("Calendar", dict(kind=weekKind, subtype=Range(0,196), width=integer, week=integer,
                       stats=Array(integer,7), value=integer, dragon=integer, banner=bool,
                       single=Text(48), plural=Text(48), familiars=Text(48),
                       phase=calendarPhase, first=bool, report=Text(420), seer=Text(32), next=Text(140)),
      dict(extra=Array(amount,7), companion=Range(-1,196), refugees=bool, production=Range(0,100),
           wandering=bool, bannerOdds=Range(0,1000), placements=Range(0,48),
           minimum=Range(0,4095), maximum=Range(0,4095), hostility=Range(0,10), ceiling=Range(0,10),
           report=Text(420), forecast=Text(140), text=Text(700)), query=True)


event("NeutralLeader", dict(options=challenge), dict(lead=bool))
# WoG 69. The questions before the first turn. answer: the row for "one", a bit for each
# player for "some". The result goes into the next question.
event("Alliances", dict(step=Choice("start count team"), active=Array(bool,8), human=Array(bool,8),
                        teams=Array(Range(-1,7),8), total=Range(0,8), left=Range(0,8), round=Range(0,9),
                        answer=Range(0,255), text=Text(400)),
      dict(ask=Choice("none pair one some confirm"), teams=Array(Range(-1,7),8), total=Range(0,8),
           left=Range(0,8), round=Range(0,9), title=Text(440), options=Array(Text(40),8),
           hints=Array(Text(120),2), text=Text(400)))


event("Coffers", dict(subtype=integer), dict(traps=bool, scrolls=bool))
# Every chest of the two new types gets its contents once, when the objects of
# the map have been converted. level is 0 for a spell the map does not allow.
event("ChestFill", dict(subtype=integer, mines=integer, level=Array(Range(0,5),70)),
      dict(rolls=Array(integer,9), artifacts=bool))
event("ChestCurse", dict(mask=Range(0,15)), dict(spells=Array(Range(0,80),4), duration=Range(0,255)))


# WoG 47, once for each pair of kinds that hate or teach each other.
event("CompanyRelations", dict(pair=Range(0,11), hero=Text(16), morale=integer, diplomacy=mastery,
                               luck=mastery, troops=Array(troop,7)),
      dict(units=Array(creatureId,7), counts=Array(stock,7), notes=Array(Text(512),3)))
battleLeader = record("BattleLeader", id=integer, human=bool, hero=Text(32), female=bool,
                      prayer=Range(0,69), spellName=Text(40), supplies=Array(stock,3))
# System options precede supplies. Route selection follows reseeding.
# The two effect stages describe one hero at a time, in side order.
# At auras, army belongs to side, enemy to its rival. Fortune contains
# the current two heroes' signed bonuses indexed by battle side.
prepareStage = Choice("opening supplies route effects recruit reserve blessings encounter auras")
heroFortune = record("HeroFortune", morale=Range(-128,127), luck=Range(-128,127))
event("BattlePrepare", dict(stage=prepareStage,
                            encounter=battleEncounter, options=challenge,
                            attacker=integer, defender=integer, leftHuman=bool, rightHuman=bool,
                            tutorial=bool, remote=bool, preference=Choice("manual spells conserve menu"),
                            quick=bool, autoSpells=bool, show=bool, full=bool, shortcut=bool,
                            armies=bool, leftTroops=bool, rightTroops=bool,
                            localAttacker=bool, defendingPlayer=integer, army=Array(gift,7), enemy=Array(gift,7),
                            bribe=Range(0,100), lure=Range(0,100),
                            side=Range(-1,1), id=integer, hero=Text(16), human=bool, rival=integer,
                            enemyHuman=bool, difficulty=Range(0,4), step=Range(0,5), leaders=Array(battleLeader,2),
                            level=integer, opponentLevel=integer, mana=integer, capacity=integer,
                            scrolls=Array(integer,64), worn=Array(bool,171), power=Array(integer,4),
                            mysticism=mastery, capacityByKnowledge=Array(stock,256), unsignedStats=bool,
                            continuousAuras=bool),
      dict(mode=Choice("keep manual spells conserve menu confirm"), prompt=Text(700),
           setEncounter=bool, counter=stock, roll=Range(0,9), seed=stock,
           recipient=Range(0,1), fountain=Range(0,99), pictures=Array(picture,3),
           morale=Range(0,3), luck=Range(0,3), sealMana=bool,
           route=Choice("keep play estimate"), shortcut=bool, take=Array(stock,7),
           consume=bool, slot=Range(0,63), more=bool, mana=Range(-32767,32767),
           change=Array(Range(-512,512),4), borrowed=Range(-32767,32767), artifact=Range(0,170), notice=Text(400),
           fortune=Array(heroFortune,2)), actions=True)
# "spare" reports whether the map excludes Xeron and hero 0 from recruitment.
# "commanderAbsent" turns off his Commander while keeping the record (CO:E0).
event("Asmodeus", dict(spare=Array(bool,156), restoring=bool),
      dict(leader=Range(-1,155), name=Text(13), level=Range(1,75), experience=Range(0,100000000), stats=Range(0,99),
           skills=Array(Range(-1,27),10), spells=Array(bool,70), notice=Text(900), commanderAbsent=bool,
           profession=Range(-1,17), specialty=Range(-1,27)))
event("Hourglass", dict(human=bool, equipped=bool), dict(prompt=Text(420)))
# "power" is the hero's own, "current" the one with artifacts. "forfeit" takes the troops.
event("Offering", dict(victory=bool, escaped=bool, stat=integer, power=integer, current=integer,
                       empty=bool, female=bool, name=Text(13)),
      dict(increase=bool, forfeit=bool, cost=Range(0,1), surrenderItem=bool, imps=Range(0,7),
           devils=Range(0,7), gift=Text(420), notice=Text(420)))


event("Metamorph", dict(phase=Choice("turn kill end"), origin=creatureId, unit=creatureId,
                         initial=stock, current=stock, count=stock, victim=creatureId, hero=integer,
                         level=Array(integer,197), hp=Array(integer,197), high=Array(integer,197),
                         fight=Array(integer,197), room=Array(bool,197),
                         lost=stock, wound=stock),
      dict(unit=creatureId, count=stock, notice=Text(128)), actions=True)


# The level counts from 0. Only the trainer counts from 1, as the scripts do.
companion = record("Commander", status=Choice("absent alive dead"), faction=Range(0,8),
                   level=Range(0,75), experience=integer, skills=Array(Range(0,5),6),
                   abilities=Range(0,32767), lessons=stock, equipment=Array(Range(-1,155),6),
                   battles=Array(Range(0,32767),6),
                   # Power Stones: magic power, attack, defense, speed.
                   stones=Array(Range(0,100000),4),
                   # The next experience after a survived battle pays a Brute.
                   spoils=bool,
                   resistanceRank=Range(0,5))
# Starting ranks only apply before a hero's first saved Commander. A faction
# of -1 follows the hero. Resistance -1 follows the initial Magic rank.
# The saved spell is one-based, with zero meaning the class default.
event("CommanderRules", dict(hero=integer, faction=Range(0,8), changing=bool, selection=wrapping, purchased=bool,
                              starting=bool, profession=Range(-1,17)),
      dict(enabled=bool, starts=bool, choose=bool, enhanced=bool, limit=Range(0,6), initialAbilities=Range(0,32767),
           startingFaction=Range(-1,8), initialSkills=Array(Range(0,5),6), initialResistance=Range(-1,5),
           guards=bool, resurrect=bool, maxLevel=Range(0,74), maxRank=Range(0,5), forgetSpell=bool,
           title=Text(64), automatic=Text(64), cancel=Text(80)), query=True)
# Both the hero's lesson and the commander's own promotion can train a
# class. Only newly earned credits draw on the bounded award for the level.
officerLesson=record("OfficerLessonResult", train=bool, path=officerClass, retained=Range(0,9999), earned=Range(0,6),
                     inherit=bool, second=Range(0,511))
# First valid action owns each award or level. Training may promote directly
# or offer a choice. An offer resumes the same listener after the player
# selects a skill or switches to automatic choices.
# Initial XP precedes the map scripts. A replacement starting total can reduce it.
event("CommanderProgress", dict(npc=companion, hero=Range(0,155), owner=Range(-1,7), memory=memoryCells,
                                phase=Choice("award train answer equip"), earned=integer, human=bool,
                                limit=Range(0,6), archetype=Range(0,17), choice=Range(-1,20), initial=bool,
                                maxLevel=Range(0,74), maxRank=Range(0,5), pack=Array(Range(-1,170),64),
                                leader=adventurer, inherited=officerClass, second=Range(0,511)),
      # Choices 0..5 are basic skills, 6..20 the extra abilities.
      dict(action=Choice("pass credit offer promote equip"), experience=stock,
           consume=bool, gold=stock, remaining=bool, automatic=bool, offers=Range(0,6),
           options=Array(Range(0,20),6), learn=Range(-1,20), resistance=bool,
           equip=Array(Range(-1,63),6), officer=officerLesson, memory=memoryEdits), actions=True)
wornItems = Array(Range(0,19),171)
# A row binds one item to a primary bonus and optional skill. A zero
# slot leaves it unused. The binding persists across reloads.
event("GearRoll", dict(available=Array(bool,28), warfare=bool, present=Array(bool,171)),
      dict(items=Array(Range(-1,170),10), enable=Array(bool,10),
           slots=Array(Range(0,9),10), values=Array(Range(0,5),10),
           mask=Array(Range(0,15),10), lessons=Array(Range(-1,27),10)))
event("GearText", dict(item=Range(0,170), value=Range(1,5), skill=Text(40)), dict(text=Text(500)))
# The inventory is the final layout. A removal also reports the former occupant of slot.
# A loan is a skill ID, -1 for no grant or -2 for a legacy save without a slot record.
# Only a saved slot can request a review by the provider of hero careers.
equipmentPhase = Choice("remove equip restore combat")
equipmentRank = Choice("none lend teach release")
event("Equipment", dict(phase=equipmentPhase, hero=integer, owner=integer, human=bool,
      inventory=inventory, slot=Range(-1,18), changed=itemSlot, temporary=bool, skills=Array(mastery,28),
      assigned=Range(-1,27), loan=Range(-2,27), week=Range(0,46), nativePower=integer,
      saved=bool, chosen=careerPath),
      dict(stats=Array(Range(-50,50),4), morale=Range(-2,2), luck=Range(-1,1), extraPower=Range(0,249),
           rank=equipmentRank, skill=Range(0,27), review=bool), actions=True)
event("HeroBlast", dict(worn=wornItems, damage=damage), dict(damage=damage))
# A tower consults the defender first. A volley of -1 passes to the next
# participant. Relics identifies the expanded versions of the last three
# Complete artifacts. A positive summoning budget buys at least one unit.
event("BattleRelic", dict(moment=Choice("towers morale summon answer strike study"), worn=wornItems, defending=bool,
                          level=Range(-32768,32767), ballistics=mastery, terrain=integer, magic=integer,
                          relics=Array(bool,3), unit=creatureId, dragon=bool, undead=bool, shooting=bool),
      dict(shots=Range(-1,5), cheerful=bool, unit=creatureId, health=stock, retaliate=bool, extraStrike=bool, study=bool))
event("GearPower", dict(worn=wornItems, diplomacy=mastery, unit=creatureId,
                        level=integer, living=bool, undead=bool),
      dict(diplomacy=mastery, strength=Range(1,10), attack=stat, defense=stat, health=amount, speed=stat))
event("GearAuras", dict(worn=wornItems), dict(friendly=Array(Range(-1,80),12),
      hostile=Array(Range(-1,80),12), duration=Range(0,100), mastery=mastery))


henchRules = record("HenchSettings", enhanced=bool, minimum=amount, maximum=amount,
                    base=amount, random=amount, battlePercent=Range(0,100), perLevel=amount,
                    level=amount, daily=amount, ai=Range(0,1000), loss=Range(0,100),
                    ranks=bool, banners=bool, free=bool, magic=Range(0,100), extra=Range(0,100),
                    returnUnit=bool, scaled=bool, campaign=bool, guards=bool, revive=bool,
                    startingBanner=Range(0,9))
hench = record("Henchman", unit=creatureId, status=Choice("new declined active dead"),
               experience=stock, stackXP=amount, banner=Range(-1,8))
# Nine map preferences. A missing value is -1. The script interprets the
# saved numbers and decides which ranks, banners and bonuses are active.
event("HenchRules", dict(hero=integer, day=integer, saved=Array(Range(-1,1000000),9)), dict(settings=henchRules))

# Capture runs for the victory roster. Arrival uses the new map's profile
# and the actual seat chosen by a named or ranked hero placeholder.
campaignActor = record("CampaignActor", hero=Range(0,155), owner=Range(-1,7), human=bool,
                       localPlayer=bool, arriving=bool)
event("CampaignHero", dict(actor=campaignActor, hench=henchRules, banner=wrapping),
      dict(primary=bool, scholar=bool, mastery=bool, commander=bool, reborn=bool,
           henchman=bool, banner=bool), query=True)
# Equipment arrives after the scenario's own inventory filter. A replacement
# item can occupy the same slot without being the object that traveled.
event("CampaignEquipment", dict(actor=campaignActor, levels=bool, numbers=bool,
                                worn=Array(bool,3), retained=Array(bool,3), equipped=Array(bool,3)),
      dict(upgrades=bool, copies=Array(bool,3)), query=True)
# Settings edits stay in the local preview until an explicit save. The
# request starts at row -1. Row -2 redraws after a number was entered.
henchMenu = record("HenchMenu", title=Text(100), rows=Array(Text(120),10), values=Array(amount,9),
                   action=Choice("close show edit save"), limit=amount,
                   caption=Text(100), prompt=Text(160), warning=Text(200))
event("HenchTexts", dict(settings=henchRules, configuring=bool, row=Range(-2,9), values=Array(amount,9)),
      dict(help=Text(900), cannot=Text(80), ask=Text(420), choose=Text(80), dismiss=Text(40),
           decline=Text(40), poor=Text(80), title=Text(80), give=Text(100), none=Text(160),
           effects=Array(Text(100),11), menu=henchMenu))
henchField = record("HenchField", unit=creatureId, shots=integer, fight=integer)
event("HenchSelect", dict(settings=henchRules, npc=hench, troops=Array(troop,7),
                          shots=Array(integer,7), field=Array(henchField,21), human=bool,
                          slot=Range(-2,6), empty=bool, hasBanner=bool),
      dict(npc=hench, slots=Array(bool,7), remove=Range(-1,6), give=creatureId, banner=bool))
event("HenchStats", dict(settings=henchRules, npc=hench, day=amount, level=integer,
                         spells=integer, power=integer, knowledge=integer,
                         attack=integer, defense=integer, speed=integer, low=integer, high=integer,
                         health=integer, fight=integer, ai=integer, gold=integer,
                         difficulty=integer, human=bool, faction=integer, tier=integer,
                         rank=Range(0,10), tactics=integer, offer=bool,
                         deploying=bool, side=Range(0,1), wide=bool, fortified=bool, defenderAtTwo=bool,
                         enemyTactics=integer, tacticsSpeed=bool), dict(level=stock, experience=stock,
                         requirement=stock, price=stock, info=Text(700), revive=Text(180),
                         hint=Text(80), attack=amount, defense=amount, speed=Range(0,99),
                         low=amount, high=amount, health=amount, stackXP=amount,
                         bonusCasts=amount, bonusDamage=integer, guards=amount,
                         hex=Range(0,186), troopLimit=amount))
event("HenchReward", dict(settings=henchRules, npc=hench, human=bool, level=integer, tier=integer,
                          alive=bool, gain=stock), dict(npc=hench))


# Original army slot and ordinal among occupied slots are distinct. A
# proposal uses side * 7 + slot and zero means leave the current hex alone.
deploySlot = record("DeploySlot", unit=integer, count=stock, ordinal=Range(-1,6), wide=bool, hex=Range(0,186))
support = Choice("none tent ballista")
deployLeader = record("DeployLeader", id=integer, specialty=integer, skills=Array(mastery,28),
                      worn=Array(bool,171), plan=workshopPlan)
# Once field troops exist, stacks use side * 21 + slot. A nonzero unit
# places one machine at a vacant slot. Extra requires a second empty cell,
# even for a single-hex tent. Stat changes apply to the resulting stack.
deployChange = record("DeployChange", unit=Range(0,148), hex=Range(0,186), extra=Range(0,186),
                      morale=bool, health=stat, attack=stat, defense=stat)
blocker = record("Obstacle", id=Range(0,90), hex=Range(0,186))
champion = record("BattleChampion", slot=Range(0,41), unit=creatureId, hp=amount, speed=Range(0,99),
                  bonus=stat, counters=amount, twice=bool, flying=bool, melee=bool,
                  adjacent=bool, freeAttack=bool, fire=bool)
terrain = record("BattleTerrain", cavern=bool, fog=bool, noTactics=bool, noMachines=bool,
                 walls=Array(blocker,90), guards=Array(stock,7), champion=champion)
arrivals = record("BattleArrivals", stacks=Array(reinforcementHex,15), radius=Range(0,19),
                  mines=Array(Range(0,186),20), sand=Array(Range(0,186),10))
event("BattleDeploy", dict(stage=Choice("formation commander rescue opening field opened arena guards placed reinforce"),
                           encounter=battleEncounter, options=challenge,
                           footprint=Array(Range(0,2),197), roster=Array(creatureId,112),
                           site=integer, severity=amount, terrain=terrain,
                           leaders=Array(deployLeader,2), human=Array(bool,2), wide=Array(bool,3),
                           stacks=Array(battleStack,42), vacant=Array(bool,42),
                           surrounded=bool, fortified=bool, side=Range(-1,1), hero=integer,
                           slots=Array(deploySlot,14), blocked=Array(bool,187),
                           level=integer, faction=integer, limit=amount,
                           commanderHex=Range(0,186), support=support, number=amount,
                           enemy=integer, enemies=stock, groups=Range(0,7), rescueHex=Range(0,186),
                           left=battleCells, right=battleCells, attach=siteAttach),
      dict(left=battleEdits, right=battleEdits,
           setTerrain=bool, terrain=terrain, arrivals=arrivals,
           positions=Array(Range(0,186),14), commanderHex=Range(0,186), support=support, number=amount,
           groups=Range(0,7), rescueHex=Range(0,186), skillChanges=Array(Range(-3,3),56),
           stacks=Array(deployChange,42)), actions=True)

townOrder = record("TownOrder", unit=creatureId, name=Text(40), count=stock, unitCost=Array(stock,7), experience=stock)
event("TownList", dict(human=bool, count=stock, towns=Array(integer,11), names=Array(Text(32),11)),
      dict(title=Text(120), labels=Array(Text(60),12), selected=Range(-1,127)), actions=True)
# The last label is the row that takes nothing.
event("TownOrders", dict(human=bool, garrison=bool, town=Text(32), choice=Range(-1,6),
                         offers=Array(townOrder,7), guard=integer, wallet=wallet),
      dict(title=Text(200), labels=Array(Text(310),8), selected=Range(-1,6), message=Text(310),
           pictures=Array(picture,2), payment=resourceDelta), actions=True)


# Replay a species' purchased lessons in order after a load or purchase.
# In battle the same trait edits affect just the arriving stack.
event("SpeciesTitle",dict(id=stock, described=bool, shooter=bool, gained=Array(integer,11),
                          unit=creatureId, battle=bool, traits=Array(bool,11)),
      dict(prefix=Text(40), details=Text(400), changes=Array(Range(-1,1),11)), query=True)


# The contracts provider selects the site whose first four personal cells
# are the journal lessons. Each legal target is offered separately. Highest
# positive score wins, with ties going to the first candidate in pool order.
contractSubject = Choice("journal mine hero")
contractTroop = record("ContractTroop", unit=creatureId, count=stock, health=stock)
event("RogueTarget", dict(subject=contractSubject, site=Range(0,99), visitor=integer, player=integer,
                          candidate=integer, owner=integer, resource=Range(-1,6), position=stock,
                          army=Array(contractTroop,7), items=Array(Range(-1,170),19)),
      dict(site=Range(0,99), mine=stock, ambush=stock, strength=stock, slot=Range(-1,18), priority=stock),
      actions=True)
# "leads" has a bit for each chamber whose rogue spoke of a treasure. "here" is
# the number of the visited obelisk, counted from one.
event("CaveTrail",dict(obelisks=amount, here=amount, leads=Range(0,15), hero=integer, player=Range(0,7),
                       allowed=Array(bool,171), goldLimit=stock),
      dict(leads=Range(0,15),gold=stock,prizes=Array(Range(-1,170),2),prompt=Text(400)), actions=True)
# Lines for the quest log about one hero.
event("HeroNotes",dict(lessons=Array(integer,4),cargo=Array(stock,8)),dict(lines=Array(Text(100),12)))

event("MithrilFind", dict(site=Choice("resource campfire garden mill wheel mine"),
                          resource=integer, amount=integer,
                          interval=Range(0,35), bonus=integer, locked=bool, guarded=bool),
      dict(doubled=bool, bars=amount, interval=Range(0,35)))
# WoG 42. current: the resource, creature, spell or skill of the place, target: the upgrade of the creature.
# level counts from 0 for creatures and from 1 for shrines. name: the place, for monoliths the hero, whose
# sex is "female". choice: the row of the second window, -1 before it. title: that window's line.
event("Enhance", dict(object=integer, subtype=integer, allied=bool, owned=bool, nearHero=bool,
                      visited=bool, balance=integer, current=integer, target=integer, options=integer,
                      roll=integer, level=integer, existing=bool, evolved=bool, choice=Range(-1,9),
                      changing=bool, noTerrain=bool, female=bool, name=Text(64), allowed=Array(bool,70)),
      dict(action=Choice("skip mine upgrade terrain shrine skill study mill reveal lighthouse refuse"),
           price=Range(0,7), value=integer, prompt=Text(700), title=Text(60), choices=Array(Text(40),10)))
# lesson: what follows the first or the second skill. Without a second one there is no choice.
event("University", dict(offered=Array(integer,4), skill=Array(mastery,28), human=bool, gold=integer),
      dict(first=Range(-1,27), second=Range(-1,27), price=amount, prompt=Text(230), choice=Text(200),
           lesson=Array(Text(200),2)))
event("MithrilInfo", dict(balance=integer), dict(notice=Text(140), prices=Text(1300)))


event("Champion",dict(hero=Range(0,155), policy=policy, ability=integer, subject=integer),
      dict(kind=Range(-1,7), target=integer, alternate=creatureId, upgrade=creatureId,
           attack=Range(-20,50), defense=Range(-20,50), damage=Range(-20,50),
           title=Text(66), detail=Text(480), picture=Range(-1,356), afterMap=bool))
event("Recruits",dict(hero=Range(0,155), policy=policy, day=integer, random=bool),
      dict(unit=Array(creatureId,3), low=Array(Range(0,32767),3), high=Array(Range(0,32767),3)))
# Sent twice for each hero: while the scripts load ("loading"), with the map's own settings
# for him still to follow, and when the map is complete.
event("HeroStart",dict(hero=Range(0,155), policy=policy, random=bool, owner=integer, loading=bool),
      dict(primary=Array(Range(-128,127),4), skill=Array(mastery,28), spell=Array(bool,70),
           machines=Array(bool,3), unit=Array(creatureId,7), count=Array(stock,7)))
# "!#HE" and "!#CO" after the map is read, before the map's own settings for its heroes.
event("HeroPreset",dict(hero=Range(0,155), absent=bool),
      dict(skill=Array(Range(-1,27),5), level=Array(mastery,5), spell=Array(Range(-1,69),2), known=Array(bool,2),
           primary=Array(Range(-128,255),4), book=bool, machines=Array(bool,3),
           unit=Array(creatureId,7), count=Array(stock,7), grandmaster=Range(-1,27),
           commanderAbilities=Range(0,32767), mana=Range(-32768,32767)))
# The blessings (HE:Y) that a hero starts with, for 999 days.
event("LegacyBonus",dict(hero=Range(0,155), policy=policy),
      dict(gold=amount, experience=amount, mana=stat, movement=amount))
# WoG 67. move: the right end of the new object, counted from the old entrance. squares: left of,
# on and right of that entrance, then the same three one row above.
event("Settlement",dict(site=integer, policy=policy),
      dict(site=Range(-1,150), unit=creatureId, move=Range(-1,1), guards=bool,
           squares=Array(Choice("keep free stump"),6)))


event("HeroNote",dict(hero=Range(0,155), policy=policy),dict(biography=Text(640), notice=Text(720)))


# The Orb of Vulnerability suppresses immunity, but innateResistance
# applies even under the Orb. A zero revivalTier imposes no tier limit.
event("MonsterPerk", dict(unit=creatureId, trained=bool),
      dict(spell=Range(-1,80), rank=mastery, counters=stat, reach=stat,
           penetration=Range(0,100), slowImmune=bool, decay=bool, duration=stat, reachBelow=stat,
           spellImmune=bool, innateResistance=Range(0,100), massThreshold=Range(0,100),
           revivalTier=Range(0,8)))
event("TroopLoss", dict(unit=creatureId, count=damage), dict(lost=damage))
event("MagicExposure", dict(unit=creatureId, spell=integer), dict(percent=Range(0,1000)))
# Reactions can apply a short influence, cast as the attacker, or just
# check resistance before applying secondary damage. A hold on a cast
# requires the chosen target stat to drop. Revival restores at most the
# missing creatures and leaves the stated wound on the leading one.
instinctStep = Choice("aim shot harm blow answer curse rest")
instinctCaster = Choice("current attacker touch resist")
instinctWatch = Choice("health defense")
event("Instinct", dict(step=instinctStep, unit=creatureId,
      other=creatureId, kind=creatureId, count=damage, initial=damage, wounds=damage, ward=Range(0,4),
      living=bool, fireproof=bool, mindproof=bool, begun=bool, roll=Range(0,99), luck=Range(0,9),
      defense=integer),
      dict(spell=Range(-1,80), rank=mastery, power=damage, by=instinctCaster,
           hold=bool, damage=damage, effect=Range(-1,86), always=bool, heal=stat,
           revive=stock, wound=stat, halve=bool, note=Text(200), watch=instinctWatch))


event("Specialist", dict(ability=integer, subject=integer, level=integer, tier=integer,
                         hp=integer, spellLevel=integer, damage=bool, anyHex=bool),
      dict(damage=stat, hp=amount, commander=Range(0,32767), mana=stat, drain=stat,
           flyingTiers=Range(0,10), opening=Range(-1,69), hostile=bool, spell=Range(-1,69),
           openingPower=Range(0,1000), openingRank=mastery))
# hostile, casterSpell and atOnce: the spell's karma and its flags 0x800 and 0x4000.
# A turn rolls the battle die once and presents only legal targets. Pick a
# zero-based target index or leave -1 to draw uniformly from that list.
automaticTarget = record("AutomaticTarget", unit=creatureId, count=stock, hex=Range(0,186))
event("AutomaticSpell", dict(original=integer, spell=integer, level=integer, damage=bool,
                             hostile=bool, casterSpell=bool, atOnce=bool, hero=Range(0,155),
                             step=Choice("plan turn"), interval=Range(0,100), remaining=Range(0,100),
                             roll=Range(0,100), count=Range(0,21), targets=Array(automaticTarget,21)),
      dict(interval=Range(0,100), side=Choice("none own enemy"), skipDisabled=bool,
           remaining=Range(0,100), cast=bool, target=Range(-1,20)))

machine = Choice("ballista cart tent catapult")
# levels: machines have levels. field: heroes bring catapults to battles in the open. numbers: heroes have
# any number of a machine. The three options of WoG can be on together.
event("MachineRules", dict(expanded=bool), dict(levels=bool, field=bool, numbers=bool,
      landMovement=Array(stat,3), waterMovement=Array(stat,3), prices=Array(amount,3), extraLimit=stat,
      skills=Array(Range(-1,27),4), dailyLimit=amount, firstDelivery=amount, interval=amount))
# A source offers equipment slots 13–15. A town has one or two counters.
# A factory offers all three. No state keys or mutable inventory cross the boundary.
orderPhase = Choice("click visit morning evening weekly founded")
orderStep = Choice("open repeatOffer selection")
orderAction = Choice("pass improve browse deliver refill")
orderCounter = Choice("none smithy yard factory")
stockOffer = record("StockOffer", machine=machine, counter=orderCounter, built=bool,
                    stock=Range(0,32767), owned=amount, room=amount, level=stock, skill=mastery,
                    price=Array(stock,7), title=Text(64), building=Text(96), selected=Range(0,32767))
event("StockOrder", dict(phase=orderPhase, step=orderStep, day=stock, town=integer, owner=Range(-1,7),
                         hero=integer, human=bool, garrison=bool, visitor=bool, heroLevel=integer,
                         name=Text(32), wallet=wallet, used=stock, slot=Range(-1,2), offers=Array(stockOffer,3),
                         dailyLimit=amount),
      dict(action=orderAction, quantities=Array(Range(0,32767),3), payment=resourceDelta,
           cost=stock, text=Text(500), item=Text(100), details=Text(500), ceiling=Range(0,1000001)), actions=True)
# The number of machines in a popup. title: the machine's name.
event("MachineCount", dict(kind=Choice("hero kingdom"), name=Text(32), count=integer, title=Text(48)),
      dict(text=Text(200)))
# A tent can explain a player's target or choose among legal wounded stacks
# for an automatic order. Both use the same prepared treatment.
patient = record("Patient", unit=creatureId, loss=damage, health=integer, count=stock,
                 initial=stock, siege=bool)
event("TentNote", dict(low=damage, high=damage, few=integer, many=integer, choose=bool,
                       power=damage, patients=Array(patient,21)),
      dict(text=Text(200), target=Range(-1,20)), query=True)
# hint: under the mouse in battle. popup and question: a click on the machine of a hero. stack: the
# description in battle, with the old one and the spell points a cart can restore.
event("MachineNote", dict(kind=Choice("hint popup question stack"), machine=machine, level=stock, heroLevel=integer,
                          skill=mastery, name=Text(32), female=bool, disabled=bool, title=Text(48), old=Text(300),
                          mana=integer, maximum=integer, equipped=bool, commander=Range(-1,8)),
      dict(text=Text(1000)))
# A machine reports either each shot or the completed volley. Both
# occupants must still be present. Unit, count and speed describe the target.
machineReport = Choice("shot volley off")
event("MachineDone", dict(machine=machine, skill=mastery, unit=creatureId, count=stock, speed=stock,
                          moment=machineReport),
      dict(speed=stock, cue=battleCue, cast=battleSpell))
# owned: the machine's level. away: the player keeps the hero's own machine out of battles. full: the number
# that a tent may bring back, if it is not count.
# Armor and damage are pure calculations, including AI estimates. The
# draft starts with the accepted deployment profile and the live value.
machineOrigin = Choice("equipment troop support field")
machineCalc = Choice("profile armor damage")
event("MachineStack", dict(machine=machine, level=integer, attack=integer, defense=integer,
                            skill=mastery, amount=stock, owned=integer, trained=bool, away=bool,
                            origin=machineOrigin, side=Range(0,1), bank=bool, fortified=bool, wild=bool,
                            enhanced=bool, phase=machineCalc, value=wrapping, base=wrapping,
                            estimate=bool, shot=bool),
      dict(count=stock, full=stock, health=amount, low=stat, high=stat, shots=stat,
           damagePercent=Range(0,20000), penetration=Range(0,100), noRange=bool,
           mana=stat, value=wrapping, report=machineReport), query=True)
# Sharing uses a signed transfer from left to right. At the end of battle
# only an explicit return can change the inventory and only survivors fit.
machinePhase = Choice("deploy share capture round supply settle")
event("MachineNumber", dict(machine=machine, amount=stock, owned=stock, bank=bool, crowd=stock,
                            phase=machinePhase, site=integer, wild=bool, won=bool, surrendered=bool,
                            retreated=bool, captor=bool, left=Array(stock,7), right=Array(stock,7),
                            round=integer, mana=integer, initial=integer, maximum=integer, rate=stat),
      dict(count=stock, transfer=Range(-1000000,1000000), keep=bool, restore=Range(0,65535), cue=battleCue))
# Resolve a committed impact before shields and casualty accounting.
event("MachineHit", dict(machine=machine, count=stock, level=integer, targets=stock, health=integer,
                         fortified=bool, damage=damage), dict(damage=damage, cue=battleCue))
event("Contracts",dict(units=Array(bool,197)),dict(offers=Array(creatureId,6)))
event("Freelancers",dict(unit=creatureId,tier=integer,day=integer,price=amount,one=Text(40),many=Text(40)),
      dict(count=amount,cost=stock,line=Text(120)))
# What the Freelancer's Guild says. "names" are the title of a window or the names of two pictures.
event("HirerTalk",dict(topic=Choice("guild busy noEnemy nobody offers leave tooPoor confirm thanks whom "
      "still refund whichHero unknownHero heroAway ownSelf ownHero huntHero whichPlayer huntPlayer words "
      "betrayed"),unit=creatureId,count=amount,female=bool,one=Text(40),many=Text(40),name=Text(64)),
      dict(text=Text(600),names=Array(Text(80),2),details=Array(Text(160),2)))


# At the start of a map. "last" is marked at first.
event("GarrisonPlan",dict(last=Range(0,3)),dict(box=box))
event("Garrison",dict(terrain=Range(0,7)),dict(wings=creatureId,flanks=stat,center=creatureId,line=stat))
event("GarrisonWeek",dict(count=Array(amount,7)),dict(add=Array(amount,7)))
event("GarrisonField",dict(terrain=Range(0,7)),dict(rocks=Array(blocker,19)))
hexSpell=record("HexSpell",hex=Range(0,186),mastery=mastery)
event("GarrisonFight",dict(terrain=Range(0,7),round=amount),
      dict(mines=Array(Range(0,186),22),sand=Range(0,186),walls=Array(hexSpell,10),
           fields=Array(Range(0,186),9),cold=Array(hexSpell,4),forget=bool))
event("GarrisonLoot",dict(terrain=Range(0,7)),
      dict(first=Range(0,7),firstCount=stat,second=Range(-1,7),secondCount=stat,
           gold=stock,artifact=Range(-1,143),message=Text(160)))


# The town, its owner and the seven upgraded dwelling tiers are fixed
# across selection and confirmation. Day projects precede production.
projectStep = Choice("hall menu dwelling daily")
projectAction = Choice("pass notice choose buy lock grant")
projectTier = record("ProjectTier", unit=integer, built=bool, issued=amount,
                     growth=integer, weekBonus=integer, price=Array(stock,7))
event("TownProject", dict(step=projectStep, town=integer, faction=Range(0,8), slot=Range(0,6),
                          day=stock, locked=bool, hall=bool, reserve=amount, computer=bool,
                          sale=bool, mithril=bool, tiers=Array(projectTier,7),
                          wallet=wallet, memory=memoryCells),
      dict(action=projectAction, slot=Range(-1,6), increase=amount, cost=Array(stock,8),
           message=Text(640), memory=memoryEdits), actions=True)
# A marketplace row sends one or more identical lots to a chosen player.
# An empty quantity prompt means one fixed lot. The host displays the exact
# resources and recipient for confirmation before either wallet changes.
marketLot = record("MarketLot", label=Text(96), title=Text(64), question=Text(160),
                   maximum=stock, amounts=Array(stock,8))
marketOrders = record("MarketOrders", prompt=Text(180), full=Text(180), recipient=Array(bool,8),
                      count=Range(0,9), rows=Array(marketLot,9))
event("TownNote", dict(kind=Choice("dwellings hall growth castle income marketplace"),
                       number=amount, owner=Range(-1,7), wallet=wallet, mithril=bool,
                       active=Array(bool,8), resources=Array(Text(64),8)),
      dict(message=Text(300), orders=marketOrders), query=True)


# The assignments provider owns a hero's saved posting. It sees the target
# only after the town and access checks. A posted guard may still be traveling.
# Attempts are the last saved count. The rule decides when to reset or record
# it. Radio rows return stable positive keys. Zero is the Cancel row.
townTask = Choice("none post guard withdraw report resource scroll garrison dwelling sabotage")
townTarget = record("TownTarget", action=Choice("report resource scroll garrison dwelling sabotage"),
                    affiliation=Range(-1,8), town=Range(0,8), fort=Range(0,3), guard=bool,
                    guardElapsed=integer, success=amount, attempts=amount, sameDay=bool,
                    index=Range(0,7), available=damage, units=Array(creatureId,7),
                    tiers=Array(Range(0,10),7), counts=Array(damage,7), spell=Range(-1,69), built=Array(bool,44))
townOutcome = record("TownOutcome", exposure=Range(0,100), lost=bool, attempts=amount, success=amount,
                     recordAttempts=bool, copied=bool, amount=damage, left=damage, slot=Range(-1,6),
                     resources=bool, demolish=Range(-1,43),
                     retry=bool, note=Range(0,158087))
townSurvey = record("TownSurvey", kind=Choice("none treasury building guild garrison visitor"),
                    revealed=bool, building=Range(0,43), name=Text(100), values=Array(wrapping,8),
                    guild=Range(0,5), library=bool, spells=Array(Text(40),30),
                    skills=Array(Text(64),28), items=Array(Text(64),19))
event("HeroAssignment", dict(stage=Choice("open answer authorize resolve survey"), hero=Range(0,155),
                             owner=Range(0,7), skills=Array(mastery,28), trained=bool, waiting=bool, guarding=bool,
                             elapsed=integer, success=amount, city=Range(-1,71), name=Text(100), town=Range(0,8),
                             home=bool, neutral=bool, occupied=bool, revealed=bool, spell=Range(-1,69),
                             scrollSpace=bool, step=turnStep, reply=integer, line=Text(64),
                             task=townTask, target=townTarget, survey=townSurvey),
      dict(step=turnStep, box=box, keys=Array(Range(0,65535),12), caption=Text(128),
           task=townTask, index=Range(0,69), accept=bool, outcome=townOutcome,
           follow=Array(Text(1600),2)), actions=True)


event("DisarmNotice",dict(hero=Text(32),female=bool,defender=Text(32)),dict(message=Text(200)))
# At the start of the player's turn, level is zero for known or banned spells.
event("Research",dict(day=integer,weekday=integer,ranks=Array(mastery,28),book=bool,
                      level=Array(Range(0,5),70),hero=Text(16)),
      dict(spell=Range(-1,69),notice=Text(300)))
# One temporary substitution per occupied slot. A base must upgrade
# directly to that slot's original creature. -1 leaves it unchanged.
event("Disarm",dict(ranks=Array(mastery,28),unit=Array(creatureId,7),count=Array(stock,7),
                    upgrade=Array(creatureId,197),gold=Array(wrapping,197)),
      dict(base=Array(creatureId,7)))
event("FieldTactics",dict(ranks=Array(mastery,28)),dict(speed=mastery,replace=bool))


fieldMastery = record("FieldMastery", level=integer, skills=Array(mastery,28), worn=Array(bool,171))
# The responding hero sees a legal cast before the original caster pays.
event("CounterSpell",dict(caster=Range(0,1), hero=Text(64), victim=Text(64),
      leader=fieldMastery, heroSpell=bool, spell=integer,
      target=Range(-1,1), karma=integer, cost=stock),
      dict(cancel=bool, resume=bool, log=Text(300)))
event("SkillClash",dict(leader=fieldMastery,mana=amount,hero=Text(16),rival=Text(16)),
      dict(sealed=amount,notice=Text(300),skill=Range(-1,27)))
openingBonus = record("OpeningBonus", attack=stat, defense=stat, spell=battleSpell)
event("LuckyRanks",dict(leader=fieldMastery,unit=Array(creatureId,7)),dict(bonus=Array(openingBonus,7)))
event("FieldRescue",dict(leader=fieldMastery,health=Array(stock,7),
      losses=Array(damage,7),hero=Text(16)),dict(slot=Range(-1,6),count=amount,notice=Text(300)))
wanderingPool = record("WanderingPool", available=Array(bool,197), tier=Array(integer,197),
                       growth=Array(stock,197), low=Array(stock,197), high=Array(stock,197),
                       fight=Array(stock,197))
# A step chooses a find. Recruitment and combat get a second call for their
# captions. Study sees the available, unknown spells and their levels.
event("ScoutStep",dict(part=Choice("step recruit patrol prize study"), human=bool, level=integer,
      rank=Range(0,5), hero=integer, profession=integer, attack=integer,
      specialty=bool, worn=Array(bool,171), gear=Array(Range(-1,170),19), troops=Array(creatureId,7), mithril=bool,
      name=Text(16), female=bool, water=bool, open=bool, strays=wanderingPool, day=stock,
      wisdom=mastery, spells=Array(Range(0,5),70), discoveries=Array(stat,6),
      count=stock, singular=Text(64), plural=Text(64)),dict(mana=stat,gold=amount,resource=Range(-1,7),quantity=stat,
      event=Choice("none recruit patrol treasure study insight"),morale=stat,luck=stat,
      experience=amount,movement=stat,radius=Range(0,30),quality=Range(0,4), unit=creatureId,
      amount=stock, reward=Range(0,6), spell=Range(-1,69),
      prize=Range(0,4), points=Range(0,99), sight=Range(0,30), limit=stat, picture=Range(-1,36), item=integer, text=Text(600),
      victory=Text(120)))


# The selected mask belongs to the pack. Resolve the marks once before
# saving. Apply the same passive effects again on loading a saved map.
charterPhase = Choice("picker resolve apply review")
charterEffects = record("CharterEffects",creatures=bool,grails=bool,banners=bool,companions=bool,
                        pairs=bool,movementPercent=Range(0,1000),shroud=bool,capitols=bool,
                        changingMines=bool,plains=bool,prices=bool)
event("MapCharter",dict(conflux=bool,banner=bool,selected=Range(-1,2097151),log=bool,
                        phase=charterPhase,grailGoal=bool,expanded=bool),
      dict(mask=Range(0,2097151),prompt=bool,announce=bool,eligible=Array(bool,21),
           heading=Array(Text(100),2),title=Array(Text(100),21),story=Text(2600),effects=charterEffects))
ruleTime = Choice("day morning price mine")
event("RuleCalendar",dict(mask=Range(0,2097151),phase=ruleTime,day=integer,weekday=integer,week=integer,
                          player=Range(-1,7),human=bool,resource=integer,boosted=bool),
      dict(companies=bool,resetVisits=bool,growBanners=bool,changeMines=bool,
           experience=stock,includeOffers=bool,plains=bool,priceDivisor=Range(0,100),
           resource=Range(-1,6),clearBoost=bool))
event("RuleCreature",dict(mask=Range(0,2097151),id=creatureId,speed=stat,maximum=stat,
      flying=bool,shooting=bool,health=damage,price=stock,divisor=Range(0,100)),
      dict(speed=stat,health=damage,ground=bool,melee=bool,doubleStrike=bool,breath=bool,price=stock))
event("RuleCompany",dict(mask=Range(0,2097151),creature=creatureId,count=damage,level=integer,neutral=bool),
      dict(unit=creatureId,quantity=damage,companion=creatureId,stock=amount))
event("RulePair",dict(item=Text(80),id=Range(0,170),copies=Range(0,83),human=bool),
      dict(text=Text(200),grant=bool))
event("RuleBanner",dict(town=Range(0,8),difficulty=Range(0,4),week=Range(1,4),
      defenders=Array(creatureId,14),owner=Range(-1,7)),dict(unit=creatureId,
      defended=bool,guards=Range(0,16383),growth=Range(0,16383)))


# A private flag set belongs to one selectable feature. The game presents
# the choices, remembers them in the profile and restores them on load.
optionFlag = record("OptionFlag", bit=Range(0,1<<29), label=Text(128))
event("Preferences", dict(original=stock, value=stock, applied=bool),
      dict(title=Text(128), flags=Array(optionFlag,12), describe=Array(bool,171)), actions=True, preview=True)

# Battle digits name the actions a stack can select by keyboard. Shift
# reserves a declared digit over a pinned spell. The command itself still
# goes through ScreenCommand and the current stack's legal action list.
event("EngineOptions",dict(commanders=bool),
      dict(normalDwellings=bool,towers=bool,leaveTroops=bool,leaveArtifacts=bool,rejoin=bool,
           demolition=bool,gatherCreatures=bool,gatherGuards=bool,centaurs=bool,noCheats=bool,
           everyMap=bool,battleKeys=Array(screenMode,10),moveInstead=Array(bool,197)))
event("MapOptions",dict(randomMap=bool,trained=bool,commanders=bool),
      dict(artifacts=Array(Range(-1,1),171),noAssembly=Array(bool,171),
           spells=Array(bool,70),substitute=Array(Range(-1,69),70),boxOrder=Array(Range(0,70),70),
           guild=bool,shrines=bool,scholars=bool,scrolls=bool,starting=bool,extensions=bool,
           messages=bool,muted=Range(0,15)))
# A town that nobody owns, before the first turn. "tiers" are the levels of its troops, -1 for an
# empty place and 7 above the usual ones. "level" is the level its Mage Guild is said to have.
# The types that towns without an owner may have, a bit for each: "last" are those of the
# map before, -1 the first time. "deny" is said after an answer without any.
event("TownTypes",dict(last=Range(-1,511),names=Array(Text(24),9)),dict(box=box,deny=Text(160)))
event("TownSelection",dict(faction=Range(0,8),allowed=Range(0,511),tiers=Array(Range(-1,7),7),
      disabled=Array(bool,70)),
      dict(faction=Range(-1,8),line=Array(Range(-1,13),7),allowFourth=bool,allowFifth=bool,
           level=Range(0,5),fourth=Array(Range(-1,69),3),fifth=Array(Range(-1,69),2)))
event("Construction",dict(built=Range(0,2),difficulty=Range(0,4),ai=bool,
      prices=Array(amount,7)),dict(allowSecond=bool,refund=Array(amount,7)))
orderLine=record("RecruitmentLine",unit=creatureId,stock=Range(0,32767),cost=Array(stock,8),
      one=Text(40),many=Text(40))
event("BulkOrder",dict(town=Text(64),funds=Array(integer,8),lines=Array(orderLine,7),troops=Array(gift,7)),
      dict(purchase=Array(Range(0,32767),7),notice=Text(240),ask=Text(900),picture=Range(-1,5)))
# One step of a click on the experience of a hero. "order" is the place of a skill on the screen,
# 0 for a hidden one. "list" asks for a page of hidden skills, "swap" what the hidden skill "step"
# could take the place of, where "slot" is the next place that was not offered yet.
event("HiddenSkill",dict(click=Choice("list rotate swap"),step=Range(0,27),slot=Range(1,9),count=Range(0,10),
      order=Array(Range(0,10),28),level=Array(Range(0,3),28),hero=Text(32),names=Array(Text(40),28)),
      dict(text=Text(300),pictures=Array(Range(-1,86),8),more=bool,found=bool,other=Range(-1,27),
           order=Array(Range(0,10),28)))
event("HeroBar",dict(spells=bool,points=integer,visited=bool,name=Text(32)),
      dict(text=Text(300),label=Text(64)))
event("SignPost",dict(owner=Range(0,7)),dict(ask=Text(240),title=Text(80)))
event("MessageMenu",dict(owner=Range(0,7)),dict(title=Text(80),none=Text(160),rows=Array(Text(100),4)))


# Option 231 can turn on stack experience just for this battle. These
# queries leave the map's option 900 and permanent experience records alone.
event("GuardTraining", dict(object=integer, subtype=integer, human=bool, options=challenge,
                           owned=bool, townOwned=bool),
      dict(enabled=bool, neutral=bool), query=True)
# WoGification. One pass replaces some objects of up to eight kinds by a
# random entry of one table. The footprint says which ground the old object
# fills around its entrance E: "single" E, "left" #E, "right" E#, "both" #E#.
# A Dragon Utopia is larger than its replacements, "dreams" and "academy" say
# which gaps to fill.
conversionSite=record("ConversionSite",object=Range(0,231),subtype=Range(0,255),
      footprint=Choice("single left right both dreams academy"),terrain=Range(-1,9),
      wall=Range(0,2),dx=Range(0,7),dy=Range(0,5),firstResource=Range(0,5),lastResource=Range(0,5),
      low=Range(0,15),high=Range(0,15),excluded=Array(bool,28))
conversionSource=record("ConversionSource",object=Range(0,231),subtype=Range(-1,255),chance=Range(0,100),
                        keep=Range(0,255))
# placed: a random map, whose generator has placed the objects already.
event("ConversionPass",dict(step=amount,stones=bool,placed=bool),
      dict(run=bool,seedChests=bool,sources=Array(conversionSource,8),sites=Array(conversionSite,16)))
event("WorldPlan",dict(trained=bool,generated=bool,width=amount),
      dict(monsters=bool,artifacts=bool,patches=Range(0,256),banners=bool,scrolls=bool,
           before=box,after=box,scatterLimit=Range(0,255),retain=Range(0,255)))
event("WorldItems",dict(count=amount,copies=Array(amount,171)),dict(counters=Array(stock,8)))
event("WorldItem",dict(id=Range(0,170),quality=integer,custom=bool,banned=bool,commanders=bool,
      available=Array(bool,171)),dict(id=Range(-1,170),minor=bool,counters=Array(stock,8)))
event("WorldStack",dict(unit=creatureId,count=amount,tier=Range(-1,7),custom=bool,locked=bool,
      mood=integer,width=amount),dict(unit=creatureId,count=Range(0,4095),
      mood=Range(0,10),stationary=bool,locked=bool))
event("TerrainPatch",dict(width=amount),
      dict(x=Range(0,255),y=Range(0,255),land=Range(0,231),single=bool,water=Range(0,231)))
event("BankBanner",dict(object=integer),dict(banners=Range(0,2)))
event("WorldScroll",dict(spell=Range(-1,69),level=Range(0,5),guarded=bool),
      dict(action=Choice("keep chest artifact gold"),amount=Range(0,4095)))
# The question first, and after a yes the text for the message in the bottle.
event("LostBottle",dict(message=Text(1024)),dict(text=Text(1100)))
event("TrainingRates", dict(difficulty=Range(0,4), choice=wrapping, custom=bool, saved=Array(wrapping,4)),
      dict(rates=training, custom=bool), query=True)
# Only the player ending a turn has a training budget. Baselines
# include unowned tavern candidates so hiring carries no prior gains.
event("TrainingBudget", dict(player=Range(0,7), human=bool, rates=training, owned=Array(bool,156),
                             baseline=Array(wrapping,156), current=Array(wrapping,156)),
      dict(army=Array(stock,156), garrison=stock), query=True)
# WoG 229, custom. Army, town garrison, extra experience and human percentage.
event("TrainingMenu",dict(values=Array(rate,4),last=Range(0,4)),
      dict(box=box,prompts=Array(Text(1024),4),title=Text(128),wrong=Text(512)))


# One step of the WoG cheat menu or of TrainerX. The game shows the menu, asks
# for the text, looks the name up or changes one thing, and asks again.
# In the trainer "menu" is a window with round buttons, "value" the one that is
# marked, and "pick" one with a picture for each label. A caption that is "own"
# has its name and its right-click text from the script.
caption = record("Caption", kind=Range(-1,36), id=integer, own=bool, name=Text(80), text=Text(480))
event("EditDialog",dict(trainer=bool,command=editCommand,slot=Range(-1,6),index=integer,
        hero=integer,level=integer,owner=integer,town=integer,active=bool,uses=stock,
        subject=Text(80),answer=Text(96),choice=Range(-1,10),
        x=integer,y=integer,z=integer,object=integer,subtype=integer,flags=Array(bool,6),
        month=integer,week=integer,day=integer,units=Array(creatureId,7),counts=Array(stock,7),
        asked=bool,agreed=Range(-1,1),ctrl=bool,alt=bool,shift=bool,popup=bool,
        found=integer,name=Text(96),owned=bool,book=Range(0,2),names=Array(Text(48),10),
        mana=integer,movement=integer,primary=Array(integer,4),stocks=Array(integer,8),
        skills=Array(Range(0,5),28),top=Range(3,5),faction=Range(0,8),
        mithril=bool,veterans=bool,officers=bool,helpers=bool,mills=bool,own=bool,color=Text(40),
        current=integer,holder=Range(0,8),recipient=Range(0,8),tool=Range(0,9),
        commander=companion,henchman=hench),
      dict(action=Choice("cancel menu text apply find confirm pick popup"),command=editCommand,index=integer,
           target=Text(96),value=integer,mode=Choice("add set remove"),title=Text(1600),
           prompt=Text(256),labels=Array(Text(80),10),options=Array(editCommand,10),
           ids=Array(integer,10),month=Range(0,65535),week=Range(0,4),day=Range(0,7),
           object=Range(0,231),subtype=Range(-1,65535),level=Range(0,6424),
           amount=stock,back=editCommand,notice=Text(400),log=bool,sound=Text(24),
           count=Range(0,5),pictures=Array(caption,5),failures=Array(Text(80),3)))


# Weights and reserves are the bits of 32-bit floats, as ERM counts them.
mixShare = record("MixShare", unit=creatureId, weight=integer, spread=Range(0,5))
event("MixSeed", dict(unit=creatureId, count=stock, tier=Array(integer,197), faction=Array(integer,197),
                      fight=Array(stock,197), preset=Range(-1,4), rules=mixRules),
      dict(known=bool, count=stock, slots=Array(mixShare,7)))
# "map" asks for the name over the map while Alt is held.
event("MixView",dict(unit=creatureId, count=stock, full=stock, parts=Array(integer,7), hint=bool, map=bool, name=Text(84),
                     names=Array(Text(84),7), counts=Array(stock,7), units=Array(creatureId,7), rules=mixRules,
                     saved=bool, identified=bool, scouting=Range(0,5)),
      # A title and seven full rows take up to 751 bytes before the terminator.
      dict(text=Text(768),exact=bool,single=bool,hide=bool))


# Human AI actions use ordered game operations. Heroes, artifacts and
# garrisons retain their normal inventory, experience and ownership rules.
aiActivity = Choice("morning evening combat meeting town passage")
event("AIPlan", dict(player=Range(0,7), generated=bool, activity=aiActivity,
                     day=integer, rank=Range(0,20), danger=bool, lastThreat=stock, crossings=stock),
      dict(equipment=bool, troops=bool, open=bool, upgrades=Range(0,2),
           reserve=Range(-1,7), mana=Range(0,2), halt=bool, share=bool, assemble=bool,
           leadersFirst=bool, clearThreat=bool))
# Gate selection runs in exposed map order. Offers and the ordered roster
# are refreshed after hiring and before spare artifacts can be distributed.
tavernStage = Choice("gate offers spares")
rankedHero = record("RankedHero", id=integer, value=integer, mobile=bool)
event("TavernOrder",dict(stage=tavernStage, player=Range(0,7), generated=bool,
                         town=integer, owner=integer, visitor=integer, tavern=bool,
                         limit=Range(0,8), mobile=Range(0,8), capacity=Range(0,8),
                         count=Range(0,20), ranked=Array(rankedHero,20), offers=Array(turnCandidate,2),
                         danger=bool, dwellings=Range(0,14), difficulty=Range(0,4),
                         cost=integer, gold=wrapping, day=stock, memory=memoryCells),
      dict(visit=bool, stop=bool, hire=bool, slot=Range(0,1), value=integer, insert=Range(0,20),
           release=bool, drop=Range(0,19), distribute=bool, strip=Array(bool,2),
           preference=stock, price=Range(-1,2147483647), memory=memoryEdits), actions=True)
event("AILink",dict(unit=creatureId,upgrade=creatureId,base=creatureId,target=creatureId,upgrades=Range(0,2)),
      dict(join=bool,improve=bool,pay=bool))
aiStack=record("AITroop",unit=creatureId,count=stock,hp=stock,tier=integer,faction=integer,
               alive=bool,upgrade=creatureId)
# Recover each computer's losses before its other post-battle effects.
# Reinforce the attacking hero later, from that hero's own initial army.
recoveryStack = record("RecoveryStack", unit=creatureId, count=stock, tier=integer)
recoveryPhase = Choice("recover reinforce")
event("ArmyRecovery",dict(phase=recoveryPhase, options=challenge, player=Range(0,7),
                          hero=Range(0,155), attacker=bool, beforeMana=Range(-1,32767),
                          original=Array(recoveryStack,7),survivors=Array(recoveryStack,7)),
      dict(restore=Array(stock,7), returnMana=bool), actions=True)
event("AISacrifice",dict(specialty=integer,specialtyUpgrade=creatureId,army=Array(aiStack,7),
                         health=Array(stock,197)),
      dict(gain=stock,slot=Range(-1,6),count=stock,product=creatureId))
itemStage = Choice("appraise dress surplus")
event("AIItem",dict(hero=integer, town=integer, day=integer, night=bool, battle=bool,
                    id=integer, mod=integer, cost=integer, combination=integer, piece=integer, equipped=integer,
                    skills=Array(mastery,28), worn=Array(integer,19), mana=integer, maximum=integer,
                    dragons=bool, knows=bool, armageddon=bool, refill=Range(0,2),
                    stage=itemStage, weekday=integer, step=Range(0,15), success=Array(bool,16),
                    copies=Range(0,83), seen=Range(0,64), rank=Range(0,20), allies=Range(0,20),
                    useful=bool),
      dict(worth=integer, swap=bool, collect=bool, wear=Range(-1,170), finish=bool,
           recipient=Range(0,20), sale=stock))


event("Retinue", dict(leader=creatureId, unit=creatureId, originalSlot=integer, hp=stock, shots=stock),
      dict(hp=stock, shots=stock))
event("FiringEffect", dict(unit=creatureId, target=creatureId, hero=integer, blind=stock),
      dict(preserveBlind=bool))
event("SkeletonGain", dict(start=Array(stock,7), finish=Array(stock,7)), dict(remove=Array(stock,7)))


event("HeroTemplate",dict(hero=Range(0,155)),
      dict(skills=Array(Range(-1,27),2), ranks=Array(mastery,2), book=bool, spell=Range(-1,69),
           unit=Array(creatureId,3), low=Array(Range(0,32767),3), high=Array(Range(0,32767),3),
           expansion=bool, special=bool))

# The rank-zero entry chooses a workshop upgrade for each benefit. A
# machine requirement applies while that machine is equipped.
supplySource=record("SupplySource", upgrade=Range(0,23), machine=Choice("none ballista cart tent"))
# A skill value of -1 keeps the game's own value, including any specialty.
# Zero is an explicit replacement. Teach and learn use the same convention.
# Grail and orb adjustments are percentage points added to the game's
# Necromancy and spell damage bonuses. Specialty receives the unscaled
# amount and the ordinary level-dependent result in the draft.
skillContext = Choice("rates arrival resistance specialty")
event("SkillRules",dict(rank=advanced, phase=skillContext, skills=Array(advanced,28),
    unit=creatureId, sailing=bool, worn=Array(bool,171), opposing=Array(bool,171),
    level=integer, ability=integer, subject=integer, targetLevel=integer, base=wrapping),dict(
    skill=Array(Range(-1,10000),28), rate=Array(Range(0,50000),28),
    speed=Array(Range(0,20),21), stackAttack=stat, stackDefense=stat, resistance=Range(0,100),
    specialist=Range(0,25), manaPercent=Range(0,100), movementSupplies=stat, manaSupplies=stat,
    movementSource=supplySource, manaSource=supplySource,
    minLand=Range(0,5000), deploy=bool, clearPlacement=bool, raiseOther=bool, grade=Text(36),
    raisePercent=Range(0,100), usual=creatureId, alternate=creatureId, raiseItem=Range(-1,170),
    undead=Array(Range(0,196),6), raiseRate=Array(Range(0,100),6),
    aim=Range(0,5), unity=Range(0,5), teach=Range(-1,5), learn=Range(-1,5),
    extraGrail=Range(-20,80), extraOrb=Range(-50,150), specialtyAmount=wrapping), query=True)
# A conquest uses the town's record. Guests and departing heroes use
# their own record, so a traveling hero can carry a cooldown across towns.
recruitOccasion = Choice("guest departure conquest")
recruitAction = Choice("pass remember grant offer")
event("TownRecruits",dict(leader=adventurer, name=Text(36), occasion=recruitOccasion,
                          day=stock, weekday=Range(1,7), town=integer, faction=Range(0,8),
                          fort=bool, humanTown=bool, allied=bool, units=Array(creatureId,7),
                          population=Array(integer,7), memory=memoryCells),
      dict(action=recruitAction, bonus=Array(stat,7), text=Text(580), gold=amount,
           memory=memoryEdits, declined=memoryEdits), actions=True)
# Each listener sees the previous accepted quantity. No award or travel
# refund is committed until the visitor takes the offer.
event("AdventureQuote", dict(visit=adventure, goods=adventureGoods, leader=adventurer, classes=bool,
                             name=Text(32), month=integer, sorcery=mastery, notices=bool, lessons=Array(integer,4),
                             progress=stock, computer=bool, difficulty=integer, follow=bool),
      dict(increase=stock, atPickup=stock, refund=amount, prompt=Text(420), notice=Text(600)), actions=True)
# A zero rank requests no change. Both purchases and lessons advance one
# selected upgrade from its observed rank, at most to rank three.
rankChange=record("EngineeringChange", index=Range(0,23), expected=mastery, rank=mastery)
equipmentLesson=record("EquipmentLesson", upgrade=rankChange, note=Text(1100), primary=Range(0,4), praise=Text(200))
# Live computer heroes after the setup pass. A retraining listener gets
# the hero's own ranks in one fresh view with the equipment removed.
levelRival = record("LevelRival", active=bool, tyrant=bool, rank=Range(0,20),
                    ability=integer, subject=integer, schools=integer, bare=bool,
                    skills=Array(mastery,28), options=challenge)
levelStudy = record("LevelStudy", portal=bool, fly=bool, steps=Range(0,48),
                    skill=Array(Range(0,27),48), level=Array(mastery,48))

# At each phase every listener receives a fresh proposal against the accepted
# state of this level. In a native pair -2 leaves the draw to the game.
# Start the level before evaluating career eligibility. Ranks include any
# earlier accepted changes. Spell levels are -1 when known or forbidden.
event("HeroLevel", dict(phase=Choice("prepare lessons award learned batch enter"),
                        name=Text(32), female=bool, interactive=bool, vacant=bool, book=bool,
                        spells=Array(Range(-1,5),70), stats=Array(Text(24),4), worn=wornItems,
                        mapRules=integer, trained=bool, representative=Range(0,27),
                        hero=Range(0,155), owner=Range(-1,7), profession=Range(0,17), level=integer,
                        previous=integer, target=integer, human=bool, owned=bool, setup=bool, started=bool,
                        combat=bool, lastWisdom=integer, lastSchool=integer, third=bool, selected=Range(0,2),
                        career=bool, solo=bool, difficulty=Range(0,4), scholar=mastery, primary=Range(0,3),
                        limit=Range(0,28), levels=Array(mastery,28), ranks=Array(advanced,28),
                        room=Array(Range(0,255),4), forbidden=Array(bool,28), warfare=bool, land=bool, path=Range(0,2),
                        options=Array(Range(-2,27),3), learned=Range(-1,27), banked=bool,
                        leader=adventurer, plan=workshopPlan, officer=companion, rival=levelRival),
      dict(action=Choice("pass prepare choices grant review spell recruit warfare gifts train travel retrain"),
           primary=Range(0,3), gains=Array(Range(0,3),4), note=Text(80), prompt=Text(420),
           first=Range(-1,69), second=Range(-1,69), retire=bool, studySkill=Range(0,27), representative=Range(0,27),
           qualities=Array(Range(0,4),75), single=Text(160), multiple=Text(160),
           officer=officerLesson, lesson=equipmentLesson,
           options=Array(Range(-2,27),3), selected=Range(0,2),
           credit=Range(0,1000), lessons=damage, notice=Text(120), study=levelStudy), actions=True)
materialCost=record("MaterialCost", units=Array(stock,6))
# Luck of an attack: chance and damage in percent. The same numbers stand in
# the message behind the luck picture of the hero window.
# Recovery, spoils, trophies and supplies each start at the attacker. A listener
# can advance to either participant up to five times. Each step reads the
# actor again. An extra creature, spell or artifact request resumes that
# same step once. Human means either combatant is human, interactive means
# the current player is local. A defeated hero can still recover equipment.
recipient = record("BattleRecipient", side=Range(0,1), id=integer, owner=integer,
                   retained=bool, atTurn=bool, seated=bool, leader=adventurer, name=Text(36),
                   selected=bool, guarding=bool, experience=stock, claimed=stock, rings=stock,
                   plan=workshopPlan, materials=Array(materialCost,7), troops=Array(troop,7),
                   mithril=bool, lost=Array(stock,7), vitality=Array(stock,7), crowd=Array(stock,7),
                   names=Array(Text(64),7), vacant=Array(bool,3), healed=stock,
                   mana=integer, maximum=integer, movement=stock, day=integer, wisdom=integer,
                   strays=wanderingPool,
                   spells=Array(Range(0,5),70))
# Restore bits address slots 13, 14 and 15. Credit names the gold counter
# that tracks a resource award. The artifact pool reserves the first draw
# before the second call. A zero quality there keeps the reserved item.
# Stow grants a specific item without a draw. A nonzero token (1..31)
# marks its bit in claimed only when the item entered the backpack.
# The careers provider owns the tokens and may advance each progress
# field once per retained participant in spoils.
fieldProgress = record("FieldProgress", sets=Array(bool,3), ring=bool, chamber=bool, battle=bool, duel=bool)
fieldAward = record("FieldAward", kind=Choice("none offer recover restore mana resource creature experience artifact spell primary stow movement"),
                    recruit=Range(-1,6), count=amount, cost=Array(stock,7), denied=bool, compensation=amount,
                    offer=Text(480), insult=Text(420), slot=Array(Range(-1,6),3),
                    healed=Array(stock,3), notes=Array(Text(200),3), mana=integer, restore=Range(0,7),
                    time=amount, service=stat, credit=Choice("none estates treatment loot"),
                    item=integer, amount=stock, quality=Range(0,16), show=Choice("none map coins find notice"),
                    token=Range(0,31), progress=fieldProgress,
                    hint=Text(200), text=Text(300))
# Final runs after recovery. Outcomes there use the original participants
# even after a hire. The wallet and army are the winning map hero's.
event("BattleReward", dict(stage=Choice("final recovery trophies supplies earnings defeat adventure spoils"), recipient=recipient,
                           encounter=battleEncounter, options=challenge,
                           request=Choice("direct creatures spells artifact"), simulated=bool, finishHeroes=bool, surrendered=bool, retreated=bool,
                           town=bool, fortified=bool, side=Range(-1, 1),
                           attacker=integer, defender=integer, winner=integer, loser=integer,
                           human=bool, interactive=bool, hero=Text(64), level=integer, loserLevel=integer,
                           bounty=stock, room=bool, canHire=bool, defeated=bool, training=bool, followers=amount,
                           siege=mastery, artillery=mastery, aid=mastery, ability=integer, subject=integer,
                           machines=Array(rewardMachine, 4), step=Range(0, 5), wallet=wallet,
                           troops=Array(troopSlot, 7), memory=memoryCells,
                           left=battleCells, right=battleCells),
      dict(left=battleEdits, right=battleEdits,
           next=Choice("stop attacker defender creatures spells artifact"), field=fieldAward,
           setCounter=bool, counter=stock,
           payment=resourceDelta, troops=Array(troopChange, 7), memory=memoryEdits,
           claim=bool, hire=bool, offer=Choice("none question captive gold"), followers=Choice("none enlist offer"),
           followerUnit=Range(0,196),
           title=Text(64), prompt=Text(360), hints=Array(Text(80), 4),
           equip=bool, slot=Range(0, 3), time=amount, more=bool,
           ranks=Choice("none survivors both"), merits=Array(rewardMerit, 2)), actions=True)

# Prepare the army before deployment. At the opening volley and the first
# stack's turn, the prepared bonuses are the initial draft again, with an
# empty order. The shooter is a friendly slot and the target an enemy slot.
# Each shot sees the accepted volley again, including its target. Only its
# roll applies, so a reaction can spend battle draws between successive shots.
openingOrder=record("OpeningOrder", enabled=bool, blocked=bool, target=Range(-1,20),
                    shooter=Range(-1,20), shots=Range(0,20), permanent=bool, roll=amount, cue=battleCue)
event("BattleTraining",dict(leader=adventurer, specialtyKind=integer, specialtySubject=integer,
                            enemy=bool, other=adventurer, attack=bool, plan=workshopPlan, week=Range(0,46),
                            phase=Choice("prepare volley ray shot"), shot=Range(0,20), known=Array(bool,70),
                            army=Array(battleStack,21), foes=Array(battleStack,21)),
      dict(omen=Range(0,3), volleyMin=amount, volleyMax=amount, boltBase=stock, boltTimes=Range(0,20), shots=Range(0,20),
           efficiency=Range(0,2000), foresight=foresight, order=openingOrder))


# What Check_Com_Masteries says about a commander: the eight percentages
# (attack, defense, damage, health, speed, spell, passive, aura), the constant
# speed and the two kinds of magic resistance. "inherited" is the class an
# Ancient had before, "second" the added passive abilities as bits by town,
# "memory" the current companion record and "pendant" the battles with a Pendant of Sorcery.
# Only a purchased selection overrides the current faction spell. Otherwise selected is -1.
event("OfficerCareer",dict(leader=adventurer, npc=companion, ancient=officerBonus, inherited=officerClass,
                         memory=memoryCells, pendant=stock, selected=Range(-1,69)),
      dict(maximum=Range(0,9999), master=bool, traits=officerBonus, constant=integer, dwarf=stat, golem=stat, spell=Range(0,69)),
      actions=True, preview=True)
# A defeat, burst or cast can earn a credit. A rule can choose a path
# directly or request a menu. A pick must match the player's actual answer.
# At wear each equipped slot sees the item's new win total.
officerStep=Choice("nothing first promotion passive")
event("OfficerGrowth",dict(kind=Choice("kill pick burst wear cast"), step=officerStep, path=officerClass, kills=Range(0,9999),
                         maximum=Range(0,9999), unlock=stock, answer=Range(-1,29),
                         credits=stock, human=bool, inherited=officerClass,
                         interactive=bool, leader=adventurer, npc=companion, officer=officer,
                         equipment=Array(Range(-1,155),6), wins=Array(stock,6)),
      dict(path=officerClass, kills=Range(0,9999), counted=bool, gain=Range(-1,7), amount=stat, step=officerStep,
           inherit=bool, second=Range(0,511), sound=Text(32), battles=Array(Range(0,32767),6)))
# The texts of the windows in which a commander gets its class. Names and hints
# stand at the number of the class, "offered" marks what may be chosen now. With
# "about" only the five texts of the window for a right click on this class.
# "aura" is that of the commander now, the last four are as in StackDescription.
# Illustrated menus have nine or eighteen places. Zero leaves a place blank.
# A text-only menu lists the named offers without requiring any portraits.
officerPlace=record("OfficerPlace", path=officerClass, picture=Range(0,28))
event("OfficerMenu",dict(step=officerStep, path=officerClass, faction=Range(0,8), unlock=stock, about=Range(0,29),
                         aura=integer, chance=stat, distance=stock, summons=integer, spell=Text(64),
                         officer=officer, leader=adventurer, npc=companion, proposed=officerClass),
      dict(title=Text(480), info=Text(480), former=Text(200), confirm=Text(80), names=Array(Text(80),30),
           hints=Array(Text(120),30), offered=Array(bool,30), page=Array(Text(480),5),
           places=Array(officerPlace,18), bases=Array(officerClass,9),
           later=Text(80), question=Text(200)))
# The career owner can award permanent profile flags. The partial progress
# toward another discovery is saved with the current game.
event("OfficerSecret",dict(kind=Choice("kills click"), unlock=stock, number=integer, progress=stock),
      dict(unlock=stock, progress=stock, sound=Text(24), message=Text(420), picture=bool, unit=Range(0,196)),
      actions=True)
# Training and bonuses are gameplay facts. The installed Commander sheet
# chooses their wording for the artifact already present in the slot.
bowStage = Choice("ordinary archer archerTrained trainee ranged walls trained")
commanderSheet = Choice("standard custom")
gearProgress = record("GearProgress", bonus=stock, nextBonus=stock, winsToNext=stock,
                      bow=bowStage, winsToShoot=stock, winsToClearWalls=stock, winsToLongShot=stock)
# "next" is the experience for the next level, "classText" what the window tells of the first
# power of the class when it is not the text of the table.
# The panel and deployment include a current officer when available. During
# a mid-battle promotion previous is the profile before the change.
# A custom sheet uses title for the role, classText for its short summary
# and description for right-click help. Only learned talents appear.
event("CommanderStats", dict(npc=companion, memory=memoryCells, enhanced=bool, heroAttack=Range(0,255), heroDefense=Range(0,255),
                             context=Choice("plain panel deployment estimate promotion"), hero=Range(0,155),
                             officer=officer, previous=officer, heroResistance=advanced, axe=stock, boots=stock, shield=stock),
      dict(attack=stat, defense=stat, hp=amount, low=amount, high=amount, speed=Range(0,99),
           resistance=Range(0,100), power=amount, spell=Range(-1,69), casts=Range(0,20),
           additional=Range(-1,69), ranged=bool, flight=bool, twice=bool, freeAttack=bool,
           adjacent=bool, breath=bool, block=Range(0,100), charge=bool, penetration=Range(0,100),
           paralyze=Range(0,100), deathStare=bool, ward=Choice("none fireShield mirror"),
           wardRounds=stat, wardMastery=mastery, counters=stat, regeneration=bool,
           shots=Range(0,255), spellRank=mastery, mixedSummons=bool, aim=bool,
           absorb=Range(0,100), intercept=bool, heal=bool, poison=bool,
           fear=bool, undead=bool, next=stock, sheet=commanderSheet, title=Text(48), description=Text(640), classText=Text(80),
           # "share" is the percent of the hero's attack and defense that counts again.
           share=Range(0,100), bribe=Range(0,100), lure=Range(0,100), overWalls=bool, longShot=bool,
           # The window and the creature table show magic power before cast-time modifiers.
           displayPower=amount, worth=stock, gear=Array(gearProgress,6),
           enchantments=Array(hitCast,3), closeShot=bool, refresh=bool), actions=True, preview=True)
# A Commander reacts to a new round, a stack's turn or a successful attack.
# A turn may choose a fixed spell or a range for the battle's own draw.
event("CommanderAction", dict(phase=Choice("round turn strike"), faction=Range(0,8), hero=Range(-1,155),
                              level=Range(0,75), abilities=Range(0,32767), enhanced=bool, record=bool,
                              mana=integer, previous=integer, knowledge=integer, intelligence=integer,
                              target=creatureId, tier=integer, count=stock, paralyzed=bool),
      dict(restore=Range(0,32767), remember=bool, spell=Range(-1,69), through=Range(-1,69),
           kills=stock, poison=Range(0,100), clearEffect=bool))
# One stack that defends a place. "attacker" is a person's hero, "owned" a stack
# of a player. A stack is asked for as the field is set up, after the placement and
# in the first round, or once as it joins a running battle. Health grows after the
# rank: by "fifteenths", then by each "percent". A neutral captain has the same
# combat attributes as a hero's Commander, without a permanent training record.
event("GuardForce",dict(day=amount,difficulty=Range(0,4),heroLevel=integer,object=integer,
      subtype=integer,side=Range(0,1),human=bool,neutral=bool,ai=bool,unit=creatureId,
      tier=Range(-1,7),faction=Range(-1,8),health=stock,shooter=bool,living=bool,options=challenge,
      attacker=bool,stage=Choice("setup placed round joined"),owned=bool,
      leader=bool,summoned=bool,original=integer),
      dict(rank=Range(0,10),attack=amount,defense=amount,health=stock,speed=stat,
           bless=bool,precision=bool,extra=Range(-1,69),mastery=Range(0,3),
           mind=bool,fire=bool,abilities=Range(0,32767),commander=bool,spell=Range(-1,69),
           casts=Range(0,1),exact=bool,fifteenths=amount,info=Text(48),percent=Array(amount,2),
           captain="CommanderStatsResult"))
# A commander preview can have no field slot. For a live inspection,
# reserve is this listener's own side and the stack includes current stats.
event("StackDescription",dict(stack=battleStack, commander=bool, gear=gearDetails,
                              commanded=bool, officer=officer, capacity=stock,
                              distance=stock, chance=stat, reserve=battleCells, spell=Text(64)),
      dict(text=Text(1400)), query=True)
# Aura of Command. "helm" is the Helm of Immortality on the hero, "leading" the
# attacking side and "first" the time when the battle opens.
event("OfficerAura",dict(officer=officer, worn=Array(bool,171), first=bool, leading=bool),
      dict(active=bool, radius=Range(0,20), strength=stat, speed=stat, effect=Range(0,86), delay=Range(0,1000)))
# The stacks of both sides as the battle scripts of the Advanced Classes Mod
# count them: 0..20 attack, 21..41 defend. treated holds what the First Aid
# Tent taught this creature: Attack, Defense, Health, Damage, Speed.
fighter=record("Fighter", unit=creatureId, count=stock, hex=integer, attack=integer, defense=integer, health=integer,
               low=integer, high=integer, speed=integer, tier=integer, shooter=bool, living=bool, undead=bool,
               summoned=bool, treated=Array(stat,5), casts=integer, shots=integer, circling=bool, steady=bool)
fighterStats=record("FighterStats", attack=integer, defense=integer, health=integer, low=integer, high=integer,
                    speed=integer, casts=integer, shots=integer, shooter=bool, undead=bool,
                    circling=bool, steady=bool)
# One entry per neighbouring hex in beside. A wide stack can receive both bonuses.
machineAura=record("MachineAura", bonus=stock, glow=Range(0,99))
stageSpell=record("StageSpell", enabled=bool, side=Range(0,1), targets=Array(bool,21),
                  spell=Range(0,80), turns=Range(0,999), rank=Range(0,3), effect=Range(0,100))
stageDialog=record("StageDialog", text=Text(600), picture=Range(-1,40), item=integer)
# field: the stacks stand, before the tactics phase. ready: after deployment
# has placed any extra stacks, still before tactics. visible: the battlefield
# opens ("aided": the commander helps the tent, maybe a dead one). deployed: the tactics phase is over; without one this comes before the
# first stack is chosen and before visible. opening: the first round starts, up
# to the opening shot. first: the rest of the first round up to the commanders'
# auras, last: behind them. second: the second round starts.
event("BattleStage",dict(stage=Choice("field visible deployed opening first last second ready"), human=bool, shown=bool, fort=Range(0,3), tactics=bool,
                         defenderHuman=bool, ai=Array(bool,2),
                         specialtyUnit=Array(creatureId,2), present=Array(bool,2), leaders=Array(adventurer,2),
                         names=Array(Text(36),2), plans=Array(workshopPlan,2),
                         officers=Array(officer,2), officerSlot=Array(Range(-1,20),2), aided=Array(bool,2),
                         stacks=Array(fighter,42), beside=Array(Range(-1,41),36),
                         foresight=Array(foresight,2), toggle=Array(bool,2)),
      dict(stacks=Array(fighterStats,42), casts=Array(stageSpell,16), auras=Array(machineAura,36), notes=Array(Text(160),8),
           budget=Array(stock,2), saveBudget=Array(bool,2), dialogs=Array(stageDialog,2), sound=Text(13)))
# A blow or shot. Estimates use "weigh" too. The two live impact phases
# bracket spell reactions. "indirect" can credit damage from another source
# during the action. Charge arrays identify spells still carrying a single
# use. Return the corresponding spell ID to consume one. A tracked victim's
# losses and the proposed power are available again at HitOver.
hitStack=record("HitStack", hex=integer, unit=creatureId, side=Range(0,1), control=Range(0,1), count=stock, initial=stock, health=stock, life=stock,
                tier=integer, attack=integer, defense=integer, speed=integer, low=integer, high=integer, living=bool, undead=bool, done=bool,
                shooter=bool, dragon=bool, fireproof=bool, steadfast=bool, summoned=bool, turns=Array(integer,70), rank=Array(integer,70))
hitSide=record("HitSide", present=bool, human=bool, leader=adventurer, name=Text(36), officer=officer, mana=integer, maximum=integer,
               efficiency=integer, distance=stock, gold=stock, experience=stock, chance=Range(0,100), hardened=bool)
event("Hit",dict(part=Choice("weigh strike finish indirect"), kind=hitKind,
                 action=Choice("none attack shoot"), preview=bool, visible=bool, quick=bool, aimed=bool, answer=bool,
                 shooting=bool, targetSlot=Range(0,20), acting=Range(0,1), luck=integer, constant=stock, damage=stock, blocked=bool, officer=bool,
                 sourceCharges=Array(bool,81), targetCharges=Array(bool,81), block=bool, guard=stock, guardDistance=integer,
                 saver=bool, neighbors=impactNeighbors,
                 attacker=hitStack, target=hitStack, sides=Array(hitSide,2)),
      dict(damage=stock, blocked=bool, notes=Array(Text(200),16), sounds=Array(Text(13),8),
           shown=Array(Range(0,86),4), casts=Array(hitCast,4),
           mana=stock, gold=stock, experience=stock, goods=Array(stock,7), chance=Range(0,100),
           attack=integer, defense=integer, speed=integer, burn=stock, drain=stock, cloud=bool, splash=stock,
           # A zero transfer still updates damaged stacks and resurrects Phoenixes.
           transfer=Range(-1,2147483647), absorbed=Text(200), saved=bool,
           hardened=bool, sourceCharge=Range(0,80), targetCharge=Range(0,80), spent=bool, dealt=stock,
           spread=Array(bool,6), track=bool, trackPower=Range(0,50000)))
# A stack begins an order. The physical secondary skill levels are separate
# from effective career ranks. Trained shots come from BattleTraining.
event("HitStart",dict(action=hitOrder, visible=bool, quick=bool, aimed=bool, distance=stock, name=Text(64), foe=Text(64),
                      actor=hitStack, target=hitStack, side=hitSide, trainedShots=Range(0,20), skills=Array(mastery,28)),
      dict(strikes=Range(0,20), distance=integer, influence=hitCast, charmLimit=stock, cue=battleCue, teach=bool, resurrect=amount))
# Settle the blow before the game counts casualties. At "next" the game
# has selected another actor and the same two stacks may react to the order.
# "before" and "after" count the last tracked victim. Eligible permanent
# stacks belong to the side that dealt the hit, even during a retaliation.
boneStack=record("BoneStack",unit=creatureId,room=stock)
afterCast=record("AfterCast", spell=Range(0,80), rank=mastery, power=stat)
rallyBonus=record("RallyBonus", attack=stat, defense=stat, speed=stat)
event("HitOver",dict(phase=Choice("settle next"), action=hitOrder, visible=bool, before=stock, after=stock, shooting=bool,
                     passive=stock, bones=Array(boneStack,8), ready=bool, acting=hitStack, side=hitSide,
                     target=battleActor, original=creatureId, answers=bool, freeAttack=bool, rally=bool,
                     poison=bool, retaliationPoison=bool, allies=Array(battleStack,21), foes=Array(battleStack,21),
                     distance=Array(integer,21)),
      dict(raised=stock, slot=Range(0,7), raiseCue=battleCue, frighten=Array(bool,21), fearCue=battleCue, again=bool,
           rally=bool, rallyCue=battleCue, bonuses=Array(rallyBonus,21), attack=afterCast, answer=afterCast))
# A script can award at most the amounts earned by this hero. When the
# hero no longer has an owner, paying the current player is an explicit choice.
event("HitPrize",dict(gold=stock, experience=stock, survived=bool, hero=Range(0,155), owner=integer),
      dict(gold=Text(200), experience=Text(200), pay=stock, award=stock, currentPlayer=bool))
event("SpellShare",dict(leader=adventurer, other=adventurer, opposed=bool, spell=Range(0,69), battle=bool, effects=spellState,
                         power=spellPower, week=Range(0,46), upgrade=stat, officer=officer),
      dict(percent=integer, chance=integer, power=integer))
# A commander casts. "heal" are the hit points of Animate Dead, "effect" the
# changed effect of the spell, "flat" without a part for spell power.
event("OfficerSpell",dict(officer=officer, casting=Range(0,69), target=bool, worn=Array(bool,171),
                          phase=Choice("cast automatic"), quick=bool, automatic=bool, casts=stat, unit=creatureId),
      dict(scaled=bool, flat=bool, effect=integer, heal=amount, haste=stat, charge=bool,
           summonedHP=amount, low=amount, high=amount, rank=mastery, remaining=stat,
           summon=creatureId, speed=Range(0,99), mark=Range(0,69), turns=stat, markRank=mastery))



# A single read-only view for one hero or for the ordinary descriptions.
# The hero's extra casts this round affect the mana surcharge. Each
# spell can change one rank and label any combination of the four ranks.
event("SpellBook", dict(view=Choice("hero guild commander price summary target study"),
                        leader=adventurer, officer=officer, name=Text(36), hint=Text(300), force=castForce,
                        ward=Range(-1,100), spent=bool, prophecy=Text(40),
                        power=spellPower, week=Range(0,46), area=integer, boosted=bool, terrain=Range(0,15),
                        casts=stat, effect=Array(integer,280), revive=Array(integer,2),
                        upgrade=Array(stat,70), progress=Array(stock,70)),
      dict(cost=stat, effect=Array(integer,70), rank=Array(mastery,70),
           text=Array(Text(700),70), places=Array(Range(0,15),70), pages=Array(Text(700),6),
           labels=Array(Text(40),5)), query=True)
# Named notices are shown once per feature and profile. Empty keys repeat.
notice = record("Notice", key=Text(64), text=Text(1600), unit=creatureId)
event("Greeting",dict(campaignId=Range(-1,20), generated=bool),
      dict(notices=Array(notice,8)), actions=True, preview=True)
# The table of all bonuses of a hero, by the numbers of its fields from 1, the
# window about the class of the commander, and that about the ability it has by
# its town. "hint" 0 is that of the button. "limit" is the last chance to find
# something on the way, "capacity" what the tent could heal in the last attack,
# "threshold" the health up to which a Succubus charms. "distance", "chance" and
# "summons" are those of the attacker's commander in the last battle, "goods"
# the finds of its Prospectors and "found" the gold by scouting, Estates, the
# Brute, treated troops and goblins. "plain" means that only "more" is shown.
# "spell" refreshes only the selected spell after the commander window closes.
event("BonusTable",dict(part=Choice("table class ability spell"), side=hitSide, commanded=bool, plan=workshopPlan, power=spellPower,
                        upgrade=Array(stat,70), week=Range(0,46), area=integer, boosted=bool, specialtyKind=integer,
                        specialtySubject=integer, necromancy=integer, limit=integer, capacity=integer, threshold=integer,
                        distance=stock, chance=stat, reserve=battleCells, spell=Text(64),
                        goods=Array(integer,7), found=Array(integer,5), battles=integer, heroes=integer, chambers=integer,
                        weapons=integer, spells=integer, minutes=integer),
      dict(text=Array(Text(480),13), hint=Array(Text(80),13), more=Text(700), plain=bool))


# count: the blows so far and one, for the look before the first.
event("TimeMarket",dict(phase=Choice("welcome choose blow forgotten"), skill=Range(0,27), rank=advanced, gold=stock,
                        count=stock, helmet=bool),
      dict(text=Text(1000), accept=Text(32), cancel=Text(32), cost=amount, lower=bool, go=bool,
           sounds=Array(Text(40),2)))
# saved: the movement points before the last step or the last click on the map.



# The right click on the system options: a question, or why it is too early.
event("DifficultyMenu",dict(options=challenge, note=bool, locked=bool), dict(text=Text(700)))
# Relative to the victorious side. A draw, a neutral hero or a missing
# participant still reaches the local screen with winner or loser set to -1.
# Settle runs once per deployed Commander after the accepted results window.
# The hero may have leveled since the stacks left. Only survival was captured then.
# A surviving Commander can earn one battle per occupied equipment slot.
event("BattleResult", dict(stage=Choice("casualties experience screen aftermath settle"), options=challenge,
                           npc=companion, survived=bool,
                           subject=Range(-1,1), id=integer, hero=Text(32), human=bool, power=integer,
                           spent=Array(bool,3),
                           side=Range(-1,1), winner=integer, loser=integer, town=bool, computer=bool,
                           simulated=bool, retreated=bool, surrendered=bool, own=bool,
                           experience=stock, ceiling=stock, attempt=stock, eligible=bool, offered=bool,
                           left=battleCells, right=battleCells),
      dict(left=battleEdits, right=battleEdits,
           raiseFrom=Choice("keep own enemy"), setExperience=bool, experience=stock,
           replay=Choice("keep offer hide"), powerLost=Range(0,255), notice=Text(220),
           commander=Choice("pass survive protect fall"), credit=Array(bool,6)), actions=True)


# The first day of a map and each Monday. The new settings go into the save.
event("ChallengeWeek",dict(options=challenge),
      dict(promote=bool, armies=bool, doubled=bool, banks=bool, guards=integer, reward=integer))
event("StackGrowth",dict(options=challenge, unit=creatureId, tier=Range(0,7),
                         count=stock, capDay=stock, upgrade=creatureId, upgrades=amount, monsters=amount,
                         stored=stock),
      dict(unit=creatureId, count=stock, capDay=stock))
# How far a stack of 4000 has grown. "slots" is 0 for the name on the map and
# -1 for the number itself.
event("Legion",dict(options=challenge, tier=Range(-1,7), count=Range(0,4095), capDay=stock, slots=Range(-1,7)),
      dict(each=amount, grown=bool, total=stock, name=Text(80)))
event("BankGrowth",dict(options=challenge, tiers=Array(Range(-1,7),7)),dict(extra=Array(stat,7)))

# Resource loading starts with the spreadsheet's four weighted encounters.
# The two formations use combat hexes, one per army slot on each side.
bankLevel = record("BankLevel", chance=Range(0,100), upgrade=Range(0,100),
                   guards=Array(gift,7), resources=Array(stock,7), rewardUnit=creatureId,
                   troops=Range(0,127), artifacts=Array(Range(0,127),4))
bankHexes = Array(Range(0,186),7)
event("BankDefinition", dict(kind=Range(0,32767), named=bool),
      dict(install=bool, name=Text(96), levels=Array(bankLevel,4), surrounded=bool,
           attackers=bankHexes, defenders=bankHexes), query=True)

# The chosen state identifies this encounter even if an earlier listener
# changed its treasure. Each replacement covers all guards and resources.
event("BankStock", dict(kind=Range(0,32767), object=integer, state=Range(0,3),
                        available=Array(bool,197)),
      dict(replace=bool, guards=Array(gift,7), resources=Array(stock,7)), actions=True)
bankStage = Choice("battle challenge lair")
event("BankEncounter", dict(object=integer, subtype=integer, growing=bool, stage=bankStage, empty=bool),
      dict(pictures=bool, listGuards=bool, skipEmpty=bool, noMorale=bool), query=True)


guardStats=record("GuardStats",attack=stock,defense=stock,low=stock,high=stock,hp=stock,speed=stock)
# Before a battle: may a Commander lead the neutral army? "officer" is the type
# of the Commander a random neutral hero has.
event("Visitor",dict(options=challenge,level=integer,officer=creatureId),
      dict(commander=creatureId,text=Text(120)))
event("VisitorStats",dict(options=challenge,level=integer,attack=integer,defense=integer,health=stock),
      dict(stats=guardStats,protections=Array(Range(0,69),5)))
# "owned" marks the entries of the list of 30 abilities that the creature has by
# itself, "room" is the number of free lines. A pick counts from one.
event("GuardTalent",dict(options=challenge,unit=creatureId,object=integer,subtype=integer,shots=stat,casts=stat,owned=stock,
        room=Range(0,14)),
      dict(picks=Array(Range(0,30),4)))
# Four spells for the living without and with shots, then for the undead.
event("GuardBuffs",dict(options=challenge,stacks=Range(0,21),shooter=Array(bool,21),undead=Array(bool,21)),
      dict(count=Range(0,4),buffs=Array(Range(0,69),84)))
event("OfficerStats",dict(options=challenge,ai=bool,commander=bool,visited=bool,
        stats=guardStats,mirror=guardStats),
      dict(stats=guardStats,clear=bool))
event("ChallengePrize",dict(options=challenge,commander=bool,level=integer,experience=stock,
        book=bool,lost=bool,name=Text(40)),
      dict(resource=Range(-1,6),count=amount,primary=Range(-1,3),experience=stock,spell=bool,
           artifact=Range(0,4),text=Text(200)))


event("TravelShroud",dict(units=Array(creatureId,7),upgrades=Array(creatureId,197),width=integer),
      dict(radius=Range(-1,255)))
event("GroupOrder",dict(options=gemFlags,command=Choice("wait defend"),begin=bool,opposing=bool,
      human=bool,controlled=bool,phase=bool,waited=bool,siege=bool,versus=bool,unit=creatureId),
      dict(order=Choice("cancel skip issue"),question=Text(260)))
# The settings of the Game Enhancement Mod for all maps, read at the start of a
# map and after loading. "stored" are those of the file or -1, "launcher" is the
# choice of the launcher when they were written, or now in the result.
# A running map keeps its initialized research queues. Only a new map (-1)
# uses the profile's research preference for both defaults and effective play.
event("EnhancementStore",dict(stored=gemFlags,launcher=gemFlags,research=Range(-1,1)),
      dict(options=Range(0,511),launcher=Range(0,511),defaults=Range(0,511),research=bool))


event("CombatPortrait",dict(profession=integer,female=bool),dict(sprite=Text(15)))
event("ManaVortex",dict(activate=bool,popup=bool,present=bool,human=bool,owned=bool,available=bool,
      name=Text(40),mana=integer,maximum=integer,choosing=bool),dict(action=Choice("normal block confirm"),
      mana=Range(0,32767),text=Text(232),recipient=Choice("visitor governor choose")))
stockItem=record("PreviewItem",label=Text(64))
# How a right click shows the object: the window "market" with "values" of seven
# artifacts and their costs, the game's window of the university, the guards as
# pictures, or the quick view of the creatures of a camp.
previewKind=Choice("text market school guards camp")
# Inspect a trigger from the adventure map or an AI destination. Hover and
# popup supply known stock only. Prefix and suffix compose the visible hint.
# A remote visit needs the same live target again after any confirmation.
lookPhase=Choice("inspect hover popup prefix suffix routes")
routePoint=record("RoutePoint",x=Range(0,255),y=Range(0,255),z=Range(0,1))
routePage=record("RoutePage",incoming=bool,first=stock,count=Range(0,10),total=stock,
                 places=Array(routePoint,10))
siteDefender=record("SiteDefender",unit=creatureId,count=stock,name=Text(41))
event("AdventureLook",dict(phase=lookPhase,object=integer,subtype=integer,x=integer,y=integer,z=integer,
      player=integer,hero=integer,city=integer,active=Range(-1,1),locked=bool,improved=bool,popup=bool,
      options=gemFlags,seen=bool,map=bool,available=bool,quantity=integer,title=Text(96),items=Array(stockItem,7),
      level=integer,skills=Array(mastery,28),sameLevel=bool,distanceSquared=integer,visible=bool,human=bool,
      canReveal=bool,canVisit=bool,flagged=bool,owner=integer,award=Choice("none primary skill spell resource artifact"),
      item=integer,amount=integer,rarity=integer,rank=integer,known=bool,
      name=Text(80),label=Text(120),text=Text(900),guarded=Text(60),guards=Array(siteDefender,7),routes=routePage),
      dict(prefix=Text(20),suffix=Text(112),text=Text(612),show=previewKind,
           action=Choice("none inspect reveal visit"),seen=bool,prompt=Text(1600),pictures=Array(picture,2),
           movement=Range(0,1),radius=Range(0,3),caption=Text(168),destinations=Array(Text(96),10),
           previous=Text(64),next=Text(64)),query=True)


guildSpell=Range(-1,69)
researchDeck=record("ResearchDeck",count=Range(0,70),cards=Array(guildSpell,70))
researchLevel=record("ResearchLevel",title=Text(40))
guildShelf=record("GuildShelf",level=Range(0,5),slot=Range(0,29),spell=guildSpell,name=Text(48),permanent=bool,
      active=Range(-1,29),spent=bool,turn=bool,owned=bool,wallet=Array(integer,7),deck=researchDeck)
guildLabels=record("GuildLabels",enabled=bool,maximum=Range(0,5),help=Text(1600),greeting=Text(1600),
      head=Text(64),leave=Text(48),levels=Array(researchLevel,5))
guildTerms=record("GuildTerms",open=bool,price=Array(stock,7),offers=Range(0,2),
      hint=Text(128),popup=Text(260),title=Text(128),about=Text(128),
      notice=Text(80),pay=Text(48),finish=Text(48),cancel=Text(24),head=Text(48),
      accept=Text(48),decline=Text(48))
studyScroll=record("StudyScroll",slot=stock,known=bool,asked=bool,level=Range(0,5),mana=stat)
guildStudent=record("GuildStudent",guild=Range(0,5),spells=Array(studyScroll,70))
scrollOffer=record("ScrollOffer",offer=bool,spell=Range(0,69),price=stock,ask=Text(256),insufficient=Text(160))
# A quote cannot shuffle a list, charge the player or reveal a spell.
guildView=Choice("hall shelf book scroll")
event("GuildQuote",dict(view=guildView,options=gemFlags,faction=Range(0,8),
      cost=stock,campaignId=Range(-1,20),hero=Range(-1,155),hasBook=bool,gold=integer,shelf=guildShelf,student=guildStudent),
      dict(labels=guildLabels,terms=guildTerms,sale=Choice("skip reject poor offer"),
           message=Text(256),bookPrice=stock,lesson=scrollOffer),query=True)
# Seed once at map start. Building a library consumes its reserve. A choice
# takes a fresh quote for the same slot and can rotate only that level's deck.
event("GuildAction",dict(stage=Choice("seed library choose"),faction=Range(0,8),library=bool,
      level=Range(0,5),current=Array(guildSpell,6),required=Array(bool,6),eligible=Array(bool,70),
      prior=researchDeck,shelf=guildShelf,choose=Range(-1,1),finish=bool,offers=Range(0,2)),
      dict(commit=bool,locked=Array(bool,6),deck=researchDeck,spell=guildSpell,permanent=bool),actions=True)


# A click on a building or a selected row. The listener opening a
# panel receives its input and close, including Escape. It can submit one
# purchase on a click. A successful purchase returns a fresh snapshot for
# repainting before the next click. Window.values persist within the panel.
# Menu and building commands describe city.visiting, -1 for no visitor.
# The Commander offer belongs to the arriving, visiting or garrison hero in
# leader. The same listener receives the selected class in input (9 = default).
# Its private cells belong to that hero and commit only with a paid offer.
townSource=Choice("menu building commander activate arrival")
townStep=Choice("start input purchased closed")
townResponse=Choice("none panel timeMarket offer construct secure")
townRecruit=Choice("none hire revive")
candidate=record("TownCandidate",status=Choice("absent alive dead"),faction=Range(0,8),
     level=Range(0,74),mage=Range(0,5),guild=Array(Text(300),3),bonus=Range(0,32767),
     enhanced=bool,select=bool,choice=Range(-1,9),mapRules=Range(0,2097151),memory=memoryCells)
commanderOffer=record("CommanderOffer",operation=townRecruit,prompt=prompt,faction=Range(0,8),
     abilities=Range(0,32767),experience=stock,memory=memoryEdits)
# A left click can pay for a legal set of buildings with one visible
# artifact. Only heroes owned by the active player supply items here.
townWorks=record("TownWorks", available=Array(bool,44), garrison=Array(Range(-1,170),19),
                 visitor=Array(Range(-1,170),19))
townPayer=Choice("none garrison visitor")
townConstruction=record("TownConstruction", payer=townPayer, slot=Range(0,18), count=Range(0,4),
                        buildings=Array(Range(0,43),4), prompt=prompt)
# An arrival can pledge one equipped item. Locked days run first, then
# the recovery period. Zero days is a notice and never takes the item.
townArrival=record("TownArrival", inventory=inventory, locked=stock, recovery=stock)
gateOffer=record("GateOffer", slot=Range(0,18), building=Range(0,43), text=Text(420),
                 days=Range(0,365), recovery=Range(0,365))
event("TownCommand",dict(city=townContext,origin=townSource,building=integer,npc=candidate,works=townWorks,
     demolition=bool,built=Array(bool,44),arrival=townArrival,
     key=Text(24),step=townStep,
     leader=adventurer,plan=workshopPlan,wallet=wallet,skillSheet=Text(16),input="Window"),
     dict(action=townResponse,view="WindowResult",payment=resourceDelta,
          upgrade=rankChange,resumeDemolition=bool,offer=commanderOffer,construction=townConstruction,gate=gateOffer),actions=True)
event("StackWalk",dict(creature=creatureId,wide=bool,start=integer,goal=integer),
       dict(cancel=bool))


event("FestivalMix",dict(mode=Choice("new saved legacy"),sources=Array(Range(0,8),126)),dict(
      sources=Array(Range(0,8),126),undeadDragons=bool,disarm=creatureId,
      slow=creatureId,speed=Range(0,99),reverseDiscount=bool))
event("FestivalAction",dict(kind=Choice("arrow action sacrifice"),targets=Range(0,21)),
      dict(index=Range(-1,20),prank=bool))


event("ArtifactWork",dict(slot=Range(0,82),items=Array(Range(-1,170),83),
      parts=Array(bool,171),product=Range(0,170),split=bool),
      dict(selected=Array(bool,83),complete=bool,packFirst=bool))

event("ArtifactDetails",dict(options=gemFlags),dict(skills=bool,list=bool))
# Price includes the enemy's surcharges, terrain and caster's discounts.
event("TacticalSpell",dict(spell=Range(0,69),fire=Range(0,3),known=bool,valid=bool,
      mana=integer,price=integer),dict(berserk=bool))
event("KeymasterHint",dict(visited=bool),dict(text=Text(96)))
event("GuildRestoration",dict(faction=Range(0,8),generated=bool),dict(level=Range(0,5)))


# Shared defaults precede generation and individual scenario Creature events.
event("CreatureDefaults", dict(generating=bool, ranks=bool),
      dict(tiers=Array(Range(-1,6),145), shots=Array(stat,145), shooters=Array(bool,145)), query=True)

# Generation queries are also available while the scenario picker is open.
event("GenerationHeroes", dict(original=bool, campaign=bool, special=Array(bool,156),
      classic=Array(bool,156), expansion=Array(bool,156)), dict(allowed=Array(bool,156)), query=True)
event("GenerationSeat", dict(player=Range(0,7), original=bool, legal=Range(0,65535),
      town=Range(-1,8), bonus=Range(0,4), saved=bool, savedTown=wrapping, savedHero=wrapping, savedBonus=wrapping),
      dict(legal=Range(0,511), town=Range(-1,8), hero=Range(-1,155), bonus=Range(0,4)), query=True)
generationSelections = Array(Range(-1,155),8)
generationPlayers = Array(Range(0,255),156)
event("GenerationSelection", dict(generated=bool, towns=Array(Range(-1,8),8),
      chosen=generationSelections, remembered=generationSelections, classes=Array(Range(-1,17),156),
      players=generationPlayers, roster=Array(bool,156), preview=Array(bool,156)),
      dict(players=generationPlayers, chosen=generationSelections), query=True)
event("GenerationSpells", dict(water=bool, levels=Array(Range(0,5),70),
      disabled=Array(bool,70), hasSchool=Array(bool,70)),
      dict(levels=Array(Range(0,7),70), scrolls=Array(bool,70), boxes=Array(bool,70)), query=True)
generationLimit = Range(-1, 2147483647)
generationKey = record("GenerationKey", kind=Range(0,231), variant=Range(-1,32767),
                       pictures=Range(0,64))
event("GenerationProfile", dict(mapLimit=generationLimit, zoneLimit=generationLimit),
      dict(expansionHeroes=bool, blocked=Array(bool,232), mapLimit=generationLimit, zoneLimit=generationLimit,
           count=Range(0,128), definitions=Array(generationKey,128), snow=Range(0,64), fixes=Range(0,64)),
      query=True)
templateSource = Choice("object snow fixes custom")
objectMask = Array(Range(0,255),6)
generationPicture = record("GenerationPicture", name=Text(16), kind=Range(0,231), variant=Range(0,32767),
                           walk=objectMask, visit=objectMask, allowed=Range(0,511), terrain=Range(0,511),
                           category=Range(0,5), flat=bool)
event("GenerationTemplate", dict(source=templateSource, kind=Range(-1,231), variant=Range(-1,32767),
      index=stock, configured=bool, valid=bool, picture=generationPicture),
      dict(use=bool, picture=generationPicture), query=True)
event("GenerationDwelling", dict(kind=Range(17,20), variant=Range(0,32767),
      creatures=Array(creatureId,4), standard=Range(1,32768), limit=Range(1,32768),
      frames=wrapping, frame=wrapping, imageFrame=wrapping),
      dict(creatures=Array(creatureId,4), frame=Range(-1,32767), imageFrame=Range(0,65535)), query=True)
# Zone prices are resolved together after all main towns have been placed.
generationResident = record("GenerationResident", id=creatureId, town=Range(-1,8),
                            growth=stock, value=stock)
event("GenerationOffer", dict(kind=Range(17,20), variant=Range(0,32767), value=generationLimit,
      units=Array(generationResident,4), towns=stock, counts=Array(stock,9)),
      dict(prices=Array(generationLimit,10)), query=True)
# Inherited settings retain raw densities until after subtype overrides.
generationValues = record("GenerationValues", enabled=bool, mapLimit=generationLimit, zoneLimit=generationLimit,
                          value=generationLimit, density=wrapping)
generationFields = record("GenerationFields", enabled=bool, mapLimit=wrapping, zoneLimit=wrapping,
                          value=wrapping, density=wrapping)
generationOverrides = record("GenerationOverrides", enabled=Range(-1,1), mapLimit=generationLimit,
                             zoneLimit=generationLimit, value=Range(-2,2147483647),
                             hasDensity=bool, density=wrapping)
generationOrder = Choice("ordinary extra last")
event("GenerationRow", dict(kind=Range(0,231), variant=Range(-1,32767), pictured=bool, extended=bool,
      scatter=bool, overrides=generationOverrides,
      commonMap=generationLimit, commonZone=generationLimit, inherited=generationValues,
      creatureValues=Array(stock,4)), dict(install=bool, perKind=bool, order=generationOrder,
      values=generationValues), query=True)
generationMode = Choice("generate edit roll")
event("GenerationEdit", dict(mode=generationMode, kind=Range(0,231), variant=integer, subtype=integer,
      typeLimit=integer, values=generationFields, rolls=Array(Range(0,32767),7)),
      dict(enabled=bool, mapLimit=generationLimit, zoneLimit=generationLimit, value=generationLimit,
           density=Range(-1,99999), page=Range(-1,8), extraRolls=Range(0,2)), query=True)


def cpp_type(t):
    if isinstance(t, str):
        return t
    if isinstance(t, Text):
        return "char"
    return "int"


def generate():
    header = ["// Generated by era/schema.py. The game and rules DLL share this layout.",
              "#ifndef ERA_EVENTS_H", "#define ERA_EVENTS_H", "#pragma pack(push, 4)",
              "namespace Era {"]
    # The editor's command list is shared with the host's dispatch switch.
    for prefix, choice in (("Shortcut", controlKey), ("Replace", replacement), ("Hint", hintKind),
                           ("Input", screenDevice), ("Press", screenKey), ("Target", screenRole),
                           ("Request", screenAction), ("Open", screenPanel), ("Navigate", screenMove),
                           ("WriteSave", screenSave), ("SwitchTo", screenMode), ("OrderAll", screenOrder),
                           ("Box", boxKind), ("Prompt", promptKind), ("WindowKind", windowKind), ("WindowAction", windowAction),
                           ("WindowChange", windowOp), ("WindowClose", windowClose), ("Preview", previewKind), ("Visit", visitAction),
                           ("VisitReply", visitReply), ("VisitUnit", visitOperation), ("VisitJob", visitJob),
                           ("SiteGuard", siteGuard), ("SiteAttach", siteAttach), ("ContractSubject", contractSubject),
                           ("LessonPeriod", lessonPeriod),
                           ("VisitRefresh", visitRefresh), ("VisitSettlement", visitSettlement),
                           ("VisitOrigin", visitOrigin), ("Adventure", adventureMode), ("Outcome", adventureOutcome), ("Cache", cachePrize),
                           ("VisitMark", adventureMark), ("Goods", goodsKind),
                           ("VisitTask", visitTask), ("EntryTask", entryTask),
                           ("QueryPurpose", queryPurpose), ("Look", lookPhase),
                           ("LessonGrant", trainingChoice), ("Pupil", pupilStatus), ("BowStage", bowStage),
                           ("CommanderSheet", commanderSheet),
                           ("TownSource", townSource), ("TownStep", townStep),
                           ("TownResponse", townResponse), ("TownRecruit", townRecruit), ("TownPayer", townPayer),
                           ("SiteStage", siteStage), ("SiteAction", siteAction), ("SiteQuality", siteQuality),
                           ("Hidden", nightKind),
                           ("RebirthCause", rebirthCause), ("RebirthDecision", rebirthDecision),
                           ("Subject", lessonKind), ("Lookup", caveSearch),
                           ("EquipmentPhase", equipmentPhase), ("EquipmentRank", equipmentRank),
                           ("ItemGain", itemGain), ("Prize", turnPrizeKind),
                           ("OrderPhase", orderPhase), ("OrderStep", orderStep), ("OrderAction", orderAction),
                           ("OrderCounter", orderCounter),
                           ("MachinePhase", machinePhase), ("MachineOrigin", machineOrigin),
                           ("MachineCalc", machineCalc),
                           ("SkillContext", skillContext),
                           ("CalendarKind", weekKind), ("CalendarDraw", calendarDraw),
                           ("CalendarDecision", calendarDecision), ("CalendarPhase", calendarPhase),
                           ("TownNumber", townNumber), ("TurnPhase", turnPhase), ("TurnSubject", turnSubject), ("Walk", turnWalk),
                           ("MonsterChange", monsterChange), ("BankStage", bankStage),
                           ("GuardKind", guardKind), ("GuardAction", guardAction),
                           ("HarvestOwner", harvestClaim), ("Contract", contractAction),
                           ("RecoveryPhase", recoveryPhase), ("ManaStage", manaPhase),
                           ("TurnScope", turnScope), ("DoorOrder", doorOrder),
                           ("ActorSubject", actorSubject), ("ActorAction", actorAction), ("TavernStage", tavernStage),
                           ("AIActivity", aiActivity), ("ItemStage", itemStage),
                           ("CharterPhase", charterPhase), ("RuleTime", ruleTime),
                           ("SpellRecipient", spellRecipient), ("SpellTrap", spellTrap),
                           ("Aim", spellAim), ("BookLine", bookLine), ("PreviewLine", previewLine), ("GuildView", guildView),
                           
                           ("ProjectStep", projectStep), ("ProjectAction", projectAction),
                           ("WorkerSource", workerSource),
                           ("RecruitOccasion", recruitOccasion), ("RecruitAction", recruitAction),
                           ("MoveStack", stackMove), ("ArmyRole", armyRole), ("Train", trainingMode),
                           ("TrainingFrom", trainingBattle), ("BannerCommand", bannerCommand),
                           ("BattleCredit", battleCredit),
                           ("Grant", grantDecision),
                           ("Instinct", instinctStep), ("InstinctBy", instinctCaster), ("InstinctWatch", instinctWatch),
                           ("TalentTest", talentTest), ("TalentStep", talentStep),
                           ("TalentScope", talentScope), ("TalentBlock", talentBlock), ("PrepareStage", prepareStage),
                           ("SlayerTarget", slayerTarget), ("DamageScope", damageScope), ("AttackRage", attackRage),
                           ("HourglassScope", hourglassScope), ("StrikeOutcome", strikeOutcome),
                           ("GenerationOrder", generationOrder), ("GenerationMode", generationMode),
                           ("EffectPhase", effectPhase), ("EffectOp", effectOp),
                           ("TemplateSource", templateSource)):
        header.append("enum " + prefix + "Names { " + ", ".join(
            prefix + item[0].upper() + item[1:] for item in choice.names.split()) + " };")
    header.append("enum EditOperation { " + ", ".join(
        "Edit" + item[0].upper() + item[1:] for item in editCommand.names.split()) + " };")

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
        if name in query_events:
            methods.extend([f"inline bool queryMenu(const {view}& e, {result}& r)",
                            f"{{ return dispatchMenu({key}, &e, sizeof(e), &r, sizeof(r)); }}"])
        methods.extend([f"inline bool emitOne(const Listener& who, const {view}& e, {result}& r)",
                        f"{{ return dispatchOne({key}, who, &e, sizeof(e), &r, sizeof(r)); }}"])
    header.extend(["    eventCount", "};", "struct Listener;", "bool handles(Event);",
                   "bool dispatch(Event, const void*, unsigned, void*, unsigned);",
                   "bool dispatchMenu(Event, const void*, unsigned, void*, unsigned);",
                   "bool dispatchOne(Event, const Listener&, const void*, unsigned, void*, unsigned);",
                   "inline const char* eventLabel(Event event) {", "    static const char* const names[] = {",
                   *(f'        "on{name}",' for name in events), "    };",
                   '    return unsigned(event) < eventCount ? names[event] : "unknown event";', "}", *methods])
    from events import layouts
    import world
    channels = layouts()
    manifest = "\n".join(header + channels).encode() + world.manifest()
    # The same marker covers rule snapshots in the VC6 game, the C++17
    # interpreter, the content linker and the public declarations.
    here = Path(__file__).resolve().parent
    catalog = json.loads((here / "rules/catalog.json").read_bytes())
    names = []
    for kind, ids in catalog.items():
        names.append(f'{{"{kind}", {{{", ".join(map(json.dumps, ids))}}}}},')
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
    identifiers = ["namespace " + k.lower() + " { enum { " + ", ".join(values) + " }; }"
                   for k, values in catalog.items() if k in {"Creature", "Skill", "Resource", "Item"}]
    signatures = [f"template<> struct Stage<{view}, {result}> {{ static constexpr Event key = on{name}; }};"
                  for name, (view, result) in events.items()]
    return {f: "\n".join(lines) + "\n" for f, lines in
            (("era_events.h", header), ("era_schema.h", marker), ("rule_names.inc", names), ("event_layouts.inc", channels),
             ("native_signatures.inc", signatures), ("native_ids.inc", identifiers),
             ("era_world.h", world.shared_header()), ("world_members.inc", world.runtime_members()),
             ("world_prototypes.inc", world.game_prototypes()),
             ("world_dispatch.inc", world.game_dispatch()))}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    options = parser.parse_args()
    options.output.mkdir(parents=True, exist_ok=True)
    for file, text in generate().items():
        path = options.output / file
        if not path.exists() or path.read_bytes() != text.encode():
            path.write_bytes(text.encode())
