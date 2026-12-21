"""Single source of truth for the VC6 game, Win32 VM and Luau SDK.

A handler sees an immutable record, edits a separate scoped result, and
receives the integer setting from its profile. Arrays use native game IDs.
Records contain no pointers or compiler-specific C++ types.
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


records = {}
events = {}


def record(name, /, **fields):
    assert name not in records
    records[name] = fields
    return name


def event(name, inputs, outputs):
    assert name not in events
    events[name] = (record(name, **inputs), record(name + "Result", **outputs))


integer = Range(-2147483647, 2147483647)
amount = Range(0, 1000000)
color = Choice("red blue tan green orange purple teal pink")
seat = record("Seat", occupied=bool, human=bool, color=color)
bonus = record("Bonus", wood=amount, mercury=amount, ore=amount, sulfur=amount,
               crystal=amount, gems=amount, gold=amount)
event("NewGame", dict(players=Array(seat, 8)),
      dict(bonuses=Array(bonus, 8), reveal=Array(bool, 8)))

event("Save", dict(key=Choice("endTurn S F5"), weekday=Range(1, 7), color=color),
      dict(slot=Text(48), notice=Text(80)))

event("Scenario", dict(campaign=Text(260), scenario=integer, loading=bool),
      dict(portrait=Range(-1, 155), portraitSmall=Text(13), portraitLarge=Text(13),
           allowTownless=bool, maxHeroes=Range(1, 8), maxSkills=Range(8, 28),
           raiseOwnDead=bool, chooseVisibility=bool, armorBonusPerLevels=Range(0, 100),
           tavernPreview=bool, artifactInfo=bool, singleSlot=bool,
           machineDiscard=Text(128), captureMachines=bool,
           moraleMin=Range(-12, 0), moraleMax=Range(0, 24),
           disableEagleEye=bool, expertResistance=Range(0, 100), criticalMagic=bool,
           townEstates=bool, workerButton=Text(24), workerEmpty=Text(200),
           unarmedSpeed=Range(0, 20), searchDistance=Range(0, 65535),
           veil=bool, veilMorale=Range(-3, 0), visions=Range(0, 196),
           bank=bool, transfers=bool, smallLoans=bool,
           halfSeventh=bool, basicRanks=bool, remagic=bool, mithril=bool, upgradedTent=bool, neutralTown=bool,
           wildStacks=bool, guardGrowth=bool, advanced=bool))

event("LearningStone", dict(level=integer), dict(experience=Range(0, 10000000)))


creatureId = Range(-1, 196)
mastery = Range(0, 3)
stat = Range(0, 1000)
policy = record("FactionPolicy", neutral=bool, enhanced=bool, specialty=bool, rampart=bool, conflux=bool,
           dwellings=bool, eagle=bool, resistance=bool, resistanceII=bool, estates=bool,
           estatesII=bool, learning=bool, rogues=bool)
event("FactionSetup", dict(expanded=bool), dict(options=policy))
event("Creature", dict(id=creatureId, level=integer, expanded=bool, policy=policy,
                       peerFight=amount, peerValue=amount, peerGrowth=stat, peerHorde=stat),
      dict(town=Range(-1, 8), growth=stat, fight=amount, value=amount, alive=bool,
           morale=bool, hitPoints=amount, speed=stat, attack=stat, defense=stat,
           minDamage=stat, maxDamage=stat, shots=stat, casts=stat,
           cost=Array(amount, 7), freeAttack=bool, returnAfterAttack=bool, twice=bool,
           tier=Range(-1,9), horde=stat, flying=bool, mindImmune=bool, breath=bool, shooter=bool,
           noMeleePenalty=bool, wide=bool, fireImmune=bool, high=amount, low=amount,
           undead=bool, dragon=bool, king=bool))
event("HillFort", dict(creature=creatureId, policy=policy), dict(upgrade=creatureId, free=bool))
event("Description", dict(kind=Choice("creature artifact skill specialty spell singular plural artifactName building"),
                          id=integer, rank=integer, ability=integer, subject=integer, scholars=bool, difficulty=Range(0, 4)),
      dict(text=Text(2048)))
event("Health", dict(living=bool, hp=integer, firstAid=mastery, specialist=bool,
                     vitality=bool, life=bool, lifeblood=bool, elixir=bool),
      dict(extra=amount, percent=stat, medicine=stat))
event("FirstAid", dict(mastery=mastery, specialist=bool, tents=integer),
      dict(minHeal=amount, maxHeal=amount))
event("CreatureSpecialty", dict(level=integer, creature=creatureId, machine=bool,
           tier=integer, attack=integer, defense=integer, health=integer),
      dict(replace=bool, attack=stat, defense=stat, speed=stat, health=Range(-100,10000000), damage=stat))
event("Necromancy", dict(mastery=mastery), dict(percent=Range(0, 100)))
event("FortificationDamage", dict(source=Choice("tower moat"), ballistics=mastery),
      dict(damage=Range(0, 2147483647)))
event("MeleeAction", dict(creature=creatureId, count=integer),
      dict(attack=Range(-10000, 10000), defense=Range(-10000, 10000),
           notice=Text(256), frenzy=bool))
ally = record("Ally", alive=bool, human=bool, team=integer)
event("EndTurn", dict(player=Range(0, 7), players=Array(ally, 8)),
      dict(sendResourcesTo=Range(-1, 7)))


event("HeroSkills", dict(mastery=Array(mastery, 28), requested=Range(-1, 4), warfare=Range(0, 27)),
      dict(page=Range(0, 3), pages=Range(1, 4), skills=Array(Range(-1, 27), 8)))
event("Rename", dict(kind=Choice("hero town"), name=Text(64),
                     owner=Range(-1, 7), player=Range(0, 7)),
      dict(title=Text(120), prompt=Text(128), hint=Text(80)))


chance = Range(0, 99)
event("Shrine", dict(level=Range(1, 3), day=integer, lastDay=integer,
                     mana=integer, maximum=integer),
      dict(restore=stat, markVisited=bool))
event("Monolith", dict(week=amount, gold=integer, human=bool),
      dict(toll=Range(0, 100000000), allow=bool, prompt=Text(256)))
event("Treasure", dict(roll=chance), dict(gold=Range(0, 7500)))
event("StartingTown", dict(owner=Range(-1, 7), human=bool, faction=Range(0, 8)),
      dict(removeForts=bool))
event("Market", dict(roll=Range(0, 4), blackMarket=bool),
      dict(quality=Choice("none treasure minor major relic")))
event("Dwelling", dict(creature=creatureId, upgrade=creatureId, level=integer,
                       upgradeLevel=integer, upgradeFight=integer, roll=Range(0, 3)),
      dict(creatures=Array(creatureId, 4), stock=Array(Range(0, 32767), 4),
           guards=Array(creatureId, 4), counts=Array(amount, 4)))


event("TownUpgrade", dict(creature=creatureId, upgrade=creatureId, tier=integer,
                          upgradedDwelling=bool, town=integer), dict(target=creatureId))
event("SkillClick", dict(skill=Range(0, 27), mastery=mastery, disabled=bool),
      dict(prompt=Text(256), disable=bool))
event("Study", dict(phase=Choice("open scroll empty"), visiting=bool, book=bool,
                    guild=Range(0, 5), spell=Range(-1, 80), known=bool,
                    level=Range(0, 5), mana=stat),
      dict(notice=Text(256), ask=Text(256), insufficient=Text(160), price=Range(0, 5000000)))
event("Reorder", dict(kind=Choice("hero town"), selected=Range(0, 71),
                      first=Range(0, 71), shift=bool, alt=bool),
      dict(swapWith=Range(-1, 71)))
event("Divest", dict(subtype=integer, multiple=bool, creatures=Array(creatureId, 4)),
      dict(prompt=Text(256), guards=Array(creatureId, 4), counts=Array(amount, 4),
           stock=Array(Range(0, 32767), 4)))


damage = Range(0, 2147483647)
event("Damage", dict(attacker=creatureId, defender=creatureId, original=damage,
                     targetHp=damage, living=bool, clone=bool, ranged=bool, simulated=bool,
                     indirect=bool, disabled=bool, unitHp=amount, slayer=Range(0, 100),
                     slayerSpecialist=bool),
      dict(damage=damage, blockChance=Range(0, 100), blockLog=Text(160), devour=bool, evade=bool))
event("Counter", dict(attacker=creatureId, defender=creatureId, ranged=bool,
                      blocked=bool, machine=bool, hero=bool, disabled=bool,
                      remaining=integer, attackerAlive=bool, defenderAlive=bool),
      dict(strikeFirst=bool, shoot=bool))
event("AfterHit", dict(attacker=creatureId, defender=creatureId,
                       active=bool, ranged=bool, attackerHp=damage, defenderHp=damage,
                       initialHp=damage, previousHp=damage, attackerCount=damage, devoured=bool,
                       reinforced=bool, acted=bool, living=bool, retaliations=integer),
      dict(stunChance=Range(0, 100), stunLog=Text(160), defense=stat,
           defenseLog=Text(160), restore=damage, healLog=Text(160)))
event("AfterMelee", dict(attacker=creatureId, defender=creatureId,
                         attackerAlive=bool, defenderAlive=bool, morale=bool),
      dict(anotherTurn=bool, notice=Text(160), berserk=Range(0, 100)))
event("WeekArmy", dict(leader=mastery, creature=creatureId, living=bool,
                       number=damage, week=integer), dict(growth=damage))
event("MilitaryDuty", dict(faction=Range(-1, 8), level=integer, fight=integer,
                           upgraded=bool, original=bool, town=Range(-1, 8),
                           baseBuilt=bool, upgradeBuilt=bool), dict(move=bool, upgrade=bool))


event("ManaArrow", dict(mana=integer, power=integer, mastery=mastery,
                         standard=integer, level=integer, specialist=bool),
      dict(damage=amount, prompt=Text(220)))
event("Suppression", dict(mastery=mastery, specialist=bool, bird=bool,
                          watchman=bool, emblem=bool), dict(power=Range(0, 8)))
event("MagicDamage", dict(spell=integer, base=integer, caster=bool, target=bool,
                          sorcery=mastery, sorcerer=bool, collar=bool, ring=bool,
                          cape=bool, magi=bool, resistance=mastery, resistant=bool,
                          garniture=bool, surcoat=bool, boots=bool, roll=Range(0, 99), rebornLevel=integer),
      dict(damage=Range(0, 2147483647), critical=bool))


event("Artifact", dict(id=integer), dict(cost=amount, rarity=Range(0, 5), disabled=bool,
                                     spell=Range(-1, 69), stats=Array(Range(-20, 20), 4),
                                     freeAttack=bool, backpackIncome=bool))
event("ManaRecovery", dict(maximum=integer, mysticism=mastery, specialist=bool,
                           charm=bool, talisman=bool, orb=bool, well=bool,
                           difficulty=Range(0, 4), guild=Range(0, 5), visit=bool),
      dict(rate=amount, details=Text(420), mapHint=Text(300)))
event("StudyMovement", dict(movement=integer, learning=mastery, inTown=bool,
                            survivors=Range(0, 8), level=integer, limit=integer),
      dict(consume=bool, experience=amount))
event("LevelUp", dict(human=bool, profession=Range(0, 17), level=integer,
                      primary=Range(0, 3), scholar=mastery, difficulty=Range(0, 4),
                      gate=Range(0, 3), draw=Range(0, 5)),
      dict(extra=Range(-1, 3), credit=Range(0, 1000), lessons=damage))
event("SpendPrimary", dict(credit=integer, primary=Range(0, 3)),
      dict(prompt=Text(140), title=Text(90), amount=Range(0, 99)))


event("TerrainCost", dict(surface=Range(0, 12)), dict(cost=Array(Range(0, 1000), 4)))
event("MapRules", dict(surface=amount, water=amount),
      dict(land=bool, disableArtifacts=Array(bool, 144), disableSpells=Array(bool, 70),
           disableSkills=Array(bool, 28), logisticsText=Text(256)))
event("Navigation", dict(mastery=mastery, specialist=bool),
      dict(board=Range(-1, 20000), seaPercent=Range(0, 200)))
event("SailingSkill", dict(known=Array(mastery, 28), university=bool), dict(replace=Range(-1, 27)))


event("Combination", dict(slot=Range(0, 3)),
      dict(product=Range(-1, 170), count=Range(0, 12), parts=Array(Range(0, 170), 12)))
event("Backpack", dict(water=bool, gloves=bool, boots=bool, admiral=bool,
                       captain=bool, necklace=bool), dict(movement=Range(0, 3000)))


event("TownIncome", dict(hall=Range(1, 4), grail=bool, workers=integer,
                         estates=integer, base=integer),
      dict(extra=amount, percent=Range(0, 10000)))
event("EconomyHint", dict(mastery=mastery, specialist=bool, income=integer),
      dict(details=Text(128)))
event("Workers", dict(creature=creatureId, fight=integer, count=integer,
                      current=integer), dict(gold=amount, prompt=Text(280)))
event("Treasury", dict(shares=Range(1, 4), total=integer, human=bool,
                       difficulty=Range(0, 4), assets=Array(integer, 8)),
      dict(take=Array(Range(0, 2147483647), 8), message=Text(140)))
event("MineReserve", dict(width=integer, underground=bool), dict(minimum=stat, maximum=stat))
event("MineInfo", dict(resource=Range(0, 6), remaining=integer), dict(details=Text(128)))


event("AIStart", dict(difficulty=Range(0, 4), level=integer), dict(experience=amount))
event("AITown", dict(neutral=bool, human=bool, allied=bool),
      dict(value=Range(0, 10000000), radius=Range(0, 16)))
event("CityCapacity", dict(tier=Range(0, 6), town=Range(0, 8), growth=stat,
                            citadel=bool, castle=bool, horde=bool, secondHorde=bool,
                            basic=integer, upgraded=integer, fight=integer, ai=bool,
                            difficulty=Range(0, 4), workers=bool),
      dict(limit=Range(0, 32767), income=amount))


event("MonsterSeed", dict(creature=creatureId, count=amount, tier=integer, gold=integer,
                          disposition=integer, fixed=bool, custom=bool, artifact=bool,
                          promotion=chance, steps=Range(0, 11), loot=chance),
      dict(replace=creatureId, quality=Choice("none treasure minor major relic")))
event("MonsterCount", dict(creature=creatureId, count=amount, fight=integer,
                           replacement=creatureId, nextFight=integer),
      dict(count=Range(0, 4095)))
event("DropCandidate", dict(artifact=integer, land=bool), dict(accept=bool))
event("MonsterNotice", dict(count=amount, monster=Text(96), artifact=Text(128)),
      dict(text=Text(360)))
event("Encounter", dict(outcome=Choice("won released joined"), creature=creatureId,
                        count=amount, hp=integer, price=integer, heroId=integer,
                        hero=Text(64), monster=Text(96), movement=integer, artifact=integer,
                        difficulty=integer, human=bool, level=integer, learning=mastery,
                        specialist=bool, mithril=bool, phrase=Range(0, 26),
                        group=Range(0, 59), rare=Range(0, 19), favor=Range(1, 10)),
      dict(experience=damage, story=Text(440), award=bool, leave=Text(192),
           resources=Array(damage, 8), cost=amount, collect=bool, prompt=Text(256),
           once=Text(160), skip=Text(160), always=Text(160), never=Text(160), result=Text(270)))
event("LootReminder", dict(player=integer), dict(prompt=Text(256)))
event("DwellingExchange", dict(subtype=integer, hero=Text(64), creatures=Array(creatureId, 7),
                               counts=Array(integer, 7)),
      dict(remove=Array(bool, 7), slot=Range(-1, 6), creature=creatureId, count=damage,
           prompt=Text(900)))
event("Bargain", dict(mastery=mastery, artifacts=Range(0, 3)),
      dict(discount=Range(0, 90), hostile=bool))


event("ShareExperience", dict(teacher=Text(64), student=Text(64), female=bool,
                              mastery=mastery, credit=damage, movement=integer,
                              available=integer, human=bool),
      dict(experience=damage, cost=damage, prompt=Text(440)))
event("ExternalUpgrade", dict(creature=creatureId, upgrade=creatureId,
                              offers=Array(creatureId, 4), difficulty=integer,
                              discount=Range(0, 90), human=bool),
      dict(upgrade=creatureId, percent=Range(0, 300)))
event("StartingArmy", dict(ability=integer, subject=integer, result=creatureId,
                           tier=integer, siege=mastery, artillery=mastery, aid=mastery,
                           neutralUpgrades=bool, tavern=bool, day=integer, returnDay=integer, generated=bool),
      dict(creatures=Array(creatureId, 3), machines=Array(bool, 3), budget=amount))
event("ArmyBudget", dict(fight=Array(integer, 3), budget=amount, second=Range(0, 32767),
                         third=Range(0, 32767)), dict(counts=Array(amount, 3)))


event("Maneuver", dict(creature=creatureId, shooter=bool, twice=bool,
                       human=bool, distance=integer, spent=bool),
      dict(extra=bool))
event("AvoidSpell", dict(creature=creatureId, indirect=bool, disabled=bool),
      dict(evade=bool, log=Text(160)))
event("Intercept", dict(target=creatureId, candidate=creatureId, count=damage,
                        mirror=bool, chance=Range(0, 100), roll=chance, reflect=chance),
      dict(take=bool, redirect=bool))
event("BattleMode", dict(creature=creatureId), dict(toggle=bool))
event("StackAction", dict(creature=creatureId, name=Text(128), count=damage, initial=damage,
                          health=damage, hp=damage, casts=integer, impaired=bool,
                          speed=stat, distance=integer, alternate=bool, computer=bool,
                          enemy=bool, target=creatureId, targetName=Text(128),
                          living=bool, summoned=bool, machine=bool, tier=integer,
                          fight=integer, bloodDragon=integer, targetHp=damage,
                          remaining=damage, number=damage),
      dict(action=Choice("none stare sacrifice"), damage=damage, heal=damage, rank=damage,
           hover=Text(256), log=Text(280)))
event("Repair", dict(hero=Text(64), creature=creatureId, siege=mastery,
                     artillery=mastery, aid=mastery, ability=integer,
                     subject=integer, cost=integer, gold=integer),
      dict(repair=bool, gold=amount, time=amount, prompt=Text(360)))


event("Obelisk", dict(land=bool, roll=Range(0, 31)), dict(lesson=Range(-1, 31)))
event("Scholar", dict(kind=Choice("primary secondary spell"), topic=integer, level=integer,
                      mastery=mastery, full=bool, book=bool, wisdom=mastery,
                      known=bool, gold=integer, discount=Range(0, 90), name=Text(128)),
      dict(learn=bool, price=amount, prompt=Text(480), hint=Text(192)))
event("Harvest", dict(site=Choice("garden wheel windmill warehouse"),
                      visitor=Range(-1, 7), owner=Range(-1, 7), defeated=bool, allied=bool,
                      resource=Range(-1, 7), amount=amount),
      dict(owner=Range(-1, 7), deliver=bool, notice=Text(320)))
event("Corpse", dict(roll=chance), dict(quality=Choice("none treasure minor major")))
event("Guardian", dict(quality=Range(1, 3), difficulty=integer, day=integer),
      dict(monster=creatureId, attack=stat, defense=stat, hp=amount, speed=stat,
           minimum=amount, maximum=amount, spells=stat, counters=stat, free=bool,
           twice=bool, around=bool, prompt=Text(420), description=Text(200)))
event("Reinforce", dict(hp=damage, charges=stat), dict(creature=creatureId,
                         count=amount, notice=Text(128)))


event("Cover", dict(used=bool, seen=bool, known=bool, remaining=stat, popup=bool),
      dict(days=Range(0, 7), notice=Text(420), hint=Text(256)))
event("Tyrant", dict(difficulty=Range(0, 4), towns=Range(0, 72),
                     limit=Range(1, 8), name=Text(48)),
      dict(take=bool, taverns=bool, mines=bool, unguarded=bool, heroes=Range(0, 8),
           resources=bonus, message=Text(256)))
event("Raid", dict(day=integer, human=bool, fort=bool, difficulty=Range(0, 4), roll=chance),
      dict(invade=bool, resources=bonus, days=Range(0, 128), experience=amount,
           spells=Range(0, 10), maxLevel=Range(0, 5), equipment=bool,
           tier=Range(0, 6), weeks=amount))
event("RaiderArmy", dict(weeks=amount, tier=Range(0, 6), base=Array(creatureId, 7),
                         upgrades=Array(creatureId, 7), upgraded=Array(bool, 7),
                         growth=Array(stat, 7), rolls=Array(Range(0, 32767), 7)),
      dict(creatures=Array(creatureId, 7), counts=Array(amount, 7)))


event("Sacrifice", dict(phase=Choice("manual morning battle"), difficulty=Range(0, 4),
                        playerLevel=integer, opponentLevel=integer, mana=integer,
                        capacity=integer, learning=mastery, bonus=amount,
                        item=Range(0, 170), quality=integer, component=bool,
                        spell=integer, level=integer, name=Text(96), passId=Range(0, 2)),
      dict(consume=bool, experience=amount, mana=amount, move=Range(0, 10000),
           days=Range(0, 50), prompt=Text(256)))
event("StartSkills", dict(hero=integer, faction=integer, ability=integer, subject=integer,
                         unit=integer, attack=integer, defense=integer, ranged=bool, schools=integer,
                         first=Range(0, 8), second=Range(0, 8), branch=Range(0, 2), auxiliary=bool),
      dict(first=Range(-1, 27), second=Range(-1, 27), book=bool))
event("Hindrance", dict(human=bool, difficulty=Range(0, 4),
                          roll=Range(0, 999), effect=Range(22, 60)),
      dict(duration=Range(0, 9999), unavailable=Array(Range(-1, 255), 5), subtype=integer,
           lock=bool, mana=stat, gold=amount, movement=amount))
event("TownBan", dict(human=bool, difficulty=Range(0, 4), town=Range(0, 8),
                      roll=Range(0, 999), pick=Range(0, 8)), dict(building=Range(-1, 47)))
event("MineGuard", dict(resource=Range(0, 6), roll=Range(0, 999), width=integer,
                        layers=Range(1, 2), variant=bool, draws=Array(Range(0, 32767), 3)),
      dict(units=Array(creatureId, 3), counts=Array(amount, 3)))
event("VaryGrowth", dict(creature=creatureId, growth=stat, roll=Range(0, 32767)),
      dict(growth=stat, paired=bool))


event("DragonTown", dict(faction=Range(0, 8), towns=Range(0, 72), clear=bool,
                          stock=Array(integer, 7), used=Range(0, 65535), roll=Range(0, 32767)),
      dict(build=bool, price=Array(amount, 7), name=Text(32), names=Range(0, 65535),
           fort=Range(0, 3), guild=Range(0, 5), message=Text(600)))


stock = Range(0, 2147483647)
event("CreditLimit", dict(day=integer, difficulty=Range(0, 4), silos=Array(stat, 9),
                         halls=Array(stat, 4), grails=stat, mines=Array(stat, 7),
                         producers=Array(stat, 7), estates=stat, items=Array(amount, 10)),
      dict(limit=Array(stock, 7), divisor=Range(1, 100000)))
event("Installment", dict(resource=Range(0, 6), debt=stock, due=stock, divisor=Range(1, 100000),
                          stock=stock, gold=stock),
      dict(pay=stock, penalty=stock, divisor=Range(1, 100000)))
event("Loan", dict(kind=Choice("cash construction emergency payoff"), resource=Range(0, 6),
                   offer=Range(0, 6), limit=stock, stock=stock, debt=stock, cost=stock,
                   divisor=Range(1, 100000)),
      dict(receive=stock, owe=stock, daily=stock, repay=stock, divisor=Range(1, 100000)))
event("Lending", dict(kind=Choice("borrow collect send"), day=integer,
                      resource=Range(0, 7), stock=stock, debt=stock, amount=stock),
      dict(maximum=stock, receive=stock, debt=stock, pay=stock, send=stock))


event("BattleExperience", dict(creature=creatureId, tier=Range(1, 7), troops=stock, defeated=stock,
                               human=bool, difficulty=Range(0, 4), elite=bool, halfSeventh=bool,
                               experience=amount, banner=Range(-1, 8)),
      dict(experience=amount, rank=Range(0, 11), maximum=amount, nextRank=amount))
event("BannerOrders", dict(action=Range(0, 10), equipped=Array(Range(-1, 8), 7),
                           saved=Array(Range(0, 8), 7)),
      dict(options=Array(Range(-1, 8), 7), remember=bool))


event("HeroSetup", dict(id=Range(0, 155), profession=Range(-1, 17)),
      dict(primary=Array(Range(-128, 127), 4), mana=Range(-32768, 32767)))
event("Spell", dict(id=Range(0, 80)),
      dict(level=Range(0, 5), schools=Range(0, 15), cost=Array(stat, 4), power=integer,
           effect=Array(integer, 4), probability=Array(Range(0, 100), 9),
           value=Array(integer, 4), damage=bool, text=Choice("stock remagic")))
event("CastEffect", dict(spell=Range(0, 80), power=integer, mastery=mastery,
                         factor=integer, effect=integer, orb=bool,
                         messenger=creatureId, messengerHp=amount),
      dict(quantity=stock, creature=creatureId))


event("ClassIdentity", dict(profession=Range(0, 17), ability=integer, subject=integer),
      dict(name=Text(36), path=Range(0, 2), removeBook=bool))
event("SkillChoices", dict(faction=Range(0, 8), path=Range(0, 2), human=bool, land=bool,
                           warfare=bool, mastery=Array(mastery, 28), limit=Range(1, 28),
                           rolls=Array(Range(0, 99), 5), picks=Array(Range(0, 32767), 3),
                           ai=Range(0, 2)),
      dict(primary=Range(0, 3), options=Array(Range(-1, 27), 3), selected=Range(0, 2)))


event("Rebirth", dict(profession=Range(0, 17), land=bool, expanded=bool, wanderer=bool,
                      primary=Array(Range(0, 1), 4), alternate=bool, special=bool,
                      draw=Range(0, 615), extra=Range(0, 209), units=Array(creatureId, 7),
                      flags=Array(Range(0, 7), 7), banned=Array(bool, 28),
                      unavailable=Array(bool, 27), schools=Array(Range(0, 15), 27)),
      dict(retry=bool, primary=Array(Range(0, 99), 4), book=bool, ability=Range(0, 7),
           subject=Range(0, 196), second=creatureId, upgrade=creatureId, spell=Range(-1, 69),
           mastery=Array(mastery, 28)))
event("BattleTraits", dict(unit=creatureId, aura=Range(-1, 3)),
      dict(attack=integer, defense=integer, speed=integer, low=integer, high=integer))


event("Bounty", dict(day=integer, tiles=amount, active=Range(0, 8), nextDay=integer,
                     human=bool, roll=Range(0, 99)),
      dict(spawn=bool, reward=amount, nextDay=integer, experience=amount, equipment=Range(0, 64),
           patrol=Range(0, 127), grant=bonus))
event("RogueArmy", dict(day=integer, draws=Array(Range(0, 99), 4), fight=Array(amount, 145),
                         knowledge=stat, wisdom=mastery),
      dict(units=Array(Range(0, 144), 4), counts=Array(Range(0, 32767), 4),
           book=bool, spells=Range(0, 50), maxLevel=Range(0, 5)))
event("RogueDay", dict(tier=Array(Range(-1, 7), 7), rolls=Array(Range(0, 59), 7)),
      dict(grant=bonus, experience=amount, increase=Array(Range(0, 100), 7)))
event("BountyReward", dict(freeSlot=bool, human=bool, winner=integer, loser=integer, gold=stock),
      dict(offer=bool, hire=bool, payment=stock))


achievement = Choice("treasure collector dragonbane raider wisdom inspector punisher inquisitor "
                     "ruffian courier witcher defender invader slayer scholar")
event("Achievement", dict(kind=achievement, hero=Text(64), progress=stock, gain=integer,
                          human=bool, difficulty=Range(0, 4), roll=chance, detail=bool),
      dict(progress=stock, rank=Range(0, 9), effect=Range(0, 4500), increase=bool,
           extra=Range(0, 3), trigger=bool, message=Text(420), title=Text(64)))


event("NightPatrol", dict(squares=stock, scouting=mastery, speculum=bool, spyglass=bool),
      dict(attempts=amount, radius=Range(0, 25), dx=Array(Range(-2, 2), 25), dy=Array(Range(-2, 2), 25)))
nightKind = Choice("stash merchant instructor mentor ghost necromancer hoarder conflict assassins")
nightSite = record("NightSite", kind=nightKind, resource=Range(0, 6), quantity=stock,
                   unit=creatureId, other=creatureId, subtype=integer, variant=integer)
event("NightSeed", dict(day=amount, draw=Array(Range(0, 65535), 9),
                        artifact=Range(-1, 170), rarity=integer, troops=Array(creatureId, 126)),
      dict(place=bool, site=nightSite))
troop = record("Company", unit=creatureId, count=stock, level=integer, fight=integer, hp=integer,
               price=integer, experience=stock, maximum=stock, living=bool,
               shooter=bool, flyer=bool, undead=bool)
event("NightEncounter", dict(site=nightSite, human=bool, day=amount, funds=Array(stock, 8),
                             mana=integer, movement=integer, troops=Array(troop, 7),
                             offer=integer, price=stock, rarity=integer, equipped=bool,
                             mithril=bool, roll=Array(Range(0, 65535), 8),
                             fight=Array(integer, 197), hp=Array(integer, 197),
                             tier=integer, value=integer),
      dict(consume=bool, accept=bool, take=Array(amount, 8), give=Array(amount, 8),
           spendMana=amount, spendMovement=stock, primary=Range(-1, 3), points=Range(0, 3),
           slot=Range(-1, 6), train=bool, exchange=creatureId, amount=Range(0, 32767),
           guards=creatureId, count=Range(0, 32767), ally=creatureId, aided=Range(0, 32767),
           buy=Range(-1, 170), sell=bool, hire=amount, gold=stock, question=Text(128)))
event("Assassins", dict(count=amount, roll=chance),
      dict(strike=bool, attack=stat, defense=stat, hp=stat, low=stat, high=stat, ransom=stock))


editCommand = Choice("close toggle hero town more troops training gear experience bonus spells primary skills owner resources report luck morale movement mana building slot reveal hide scroll levels ranks roster selectHero selectPlayer machines book commander henchman items map tools battle day terrain event fastBuild teleport place inspect multicast damage coordinates passability clear activate deactivate scanner chooseTool selectTown removeAll spellsAll maxMachines limit artifactsAll next reset commandClass commandPower commandLevel commandAbility commandGear henchUnit henchLevel henchRank henchBanner skillTable clearSkills spellTable")
screen = Choice("adventure battle hero meeting town recruit hall kingdom")
event("ScreenInput", dict(screen=screen, device=Choice("keyboard left right"), down=bool,
                          key=Range(0, 255), shift=bool, ctrl=bool, alt=bool,
                          widget=integer, x=integer, y=integer, hero=integer, player=integer,
                          cheatMode=Range(-1,1),clicks=Range(0,2),scanner=bool,tool=Range(0,9),localSide=bool,actor=creatureId,magicWeek=Range(0,46),
                          stockChanges=Array(integer,8),enhancements=Range(-1,511),heldA=bool,
                          general=Range(0,2),friendly=bool),
      dict(consume=bool, action=Choice("none saveDay quickSave repeatCommand edit trainer melee ranged magic career difficulty portals waitAll defendAll enhancements townMenu upgrade load route selectHero dismissHero banner general surrender"),
           entry=editCommand, selection=integer,clicks=Range(0,2),notice=Text(400)))
event("WorldReady", dict(loading=bool, generated=bool, campaign=bool, name=Text(260),
                         width=integer, height=integer, levels=Range(1, 2), day=integer,
                         difficulty=integer, players=Array(seat, 8)),
      dict(notice=Text(400),trainer=bool,coordinates=bool))
event("BattleSetup", dict(x=integer, y=integer, z=integer, attacker=integer, defender=integer,
                          town=integer, visible=bool, terrain=integer, siege=bool),
      dict(notice=Text(200)))
event("ChatCommand", dict(battle=bool, input=Text(256), repeatClick=bool,
                          hero=integer, name=Text(64), level=integer, experience=integer,
                          mana=integer, movement=integer, primary=Array(integer,4),
                          units=Array(creatureId,7), amounts=Array(integer,7),
                          x=integer, y=integer, z=integer, object=integer, subtype=integer),
      dict(action=Choice("normal message build angels machines levelup moves puzzle show "
                         "resources spells knights lose win luck hide morale ai"),
           notice=Text(640)))


event("MapSite", dict(object=integer, subtype=integer, x=integer, y=integer, z=integer,
                      terrain=integer, width=integer, levels=integer),
      dict(replacement=Choice("keep darkness")))
event("JoinOffer", dict(disposition=integer, placedBy=integer, visitor=integer),
      dict(free=bool))
event("DwellingHint", dict(site=Text(100), owner=integer, ally=bool, ownerName=Text(96),
                           heroOnSite=bool, creatures=Array(creatureId, 4), stock=Array(integer, 4)),
      dict(show=bool, notice=Text(320)))


event("Warfare", dict(change=Choice("initialize set cycle choose offer"),
                      current=integer, skill=integer, level=mastery,
                      mastery=Array(mastery, 3), roll=Range(0, 2)),
      dict(representative=Range(-1, 27), level=mastery))
event("WitchHut", dict(human=bool, full=bool, skill=integer, name=Text(84),
                      level=mastery, gold=integer),
      dict(action=Choice("standard stop learn advance forget"), cost=amount, prompt=Text(400)))
event("Estates", dict(level=integer, experience=integer, rank=mastery,
                       specialist=bool, choice=Range(0, 15)),
      dict(extra=amount))
event("EstatePayout", dict(level=integer, rank=mastery, specialist=bool, weekday=Range(1,7),
                            luck=integer, mithril=bool, choice=Range(0, 15), roll=Range(0, 10)),
      dict(choice=Range(0, 15), bonuses=Array(amount, 8), selectable=bool))
event("FieldHospital", dict(rank=mastery, level=integer, specialist=bool,
                            upgraded=bool, equipped=bool),
      dict(tents=Range(0, 1000), cure=mastery, spells=Range(0, 3)))
event("TownRoster", dict(town=Range(0,8), tier=Range(0,6), expanded=bool),
      dict(basic=creatureId, upgrade=creatureId, castleReduction=Range(0, 50)))


event("MorningArmy", dict(weekday=integer, day=integer, town=integer, neutralTown=bool,
                          basic=creatureId, upgrade=creatureId, units=Array(creatureId, 7)),
      dict(units=Array(creatureId, 7)))
event("ElementalWard", dict(spell=integer, school=integer, harmful=bool, enchantment=bool,
                            protection=Array(Range(-1, 3), 4)), dict(rounds=integer))
event("CreatureBank", dict(object=integer, subtype=integer, expanded=bool),
      dict(units=Array(creatureId, 7), counts=Array(amount, 7), loot=Array(amount, 7),
           noMorale=bool))


event("Landmark", dict(id=Range(1, 99)), dict(name=Text(84), hint=Text(240)))
event("Placement", dict(object=integer, subtype=integer, terrain=integer, roll=Range(0, 99),
                         pick=Range(0, 65535), available=Array(bool, 100), traps=bool, scrolls=bool, stones=bool),
      dict(landmark=Range(0, 99), chest=Range(0,10)))
itemInPack = record("PackItem", id=integer, scroll=integer)
caveJournal = record("CaveJournal", cargo=Array(stock,8), pools=Range(0,15), altars=Range(0,15))
caveSearch = Choice("artifact scroll box well obelisk")
event("Visit", dict(site=Range(1, 99), x=integer, y=integer, z=integer, terrain=integer,
                    hero=integer, player=integer, human=bool, day=integer, week=integer,
                    level=integer, experience=integer, movement=integer, mana=integer,
                    maxMana=integer, freeSlots=integer, power=Array(integer,4),
                    base=Array(integer,4), mastery=Array(mastery,28), funds=Array(integer,8),
                    state=Array(integer,8), personal=Array(integer,8),
                    phase=integer, choice=integer, value=integer,
                    roll=Array(Range(0,65535),16), expanded=bool, mithril=bool,
                    town=integer, warfare=Range(0,27), daily=integer, spellbook=bool,
                    troops=Array(troop,7), roster=Array(creatureId,14),
                    costs=Array(integer,197), health=Array(integer,197),
                    items=Array(itemInPack,64), prices=Array(integer,171), spellLevel=Array(integer,70),
                    faction=Array(integer,197), fight=Array(integer,197), basic=Array(creatureId,63),
                    learned=Array(bool,70), allowed=Array(bool,70), rarity=Array(integer,171),
                    randomMap=bool, victory=bool, difficulty=Range(0,4),
                    journal=caveJournal, mine=integer, victim=integer, thief=integer, loot=integer,
                    victimName=Text(32), thiefName=Text(32),
                    worn=Array(Range(-1,170),19), enhanced=bool, boosted=bool,
                    seed=integer, query=Text(84), found=bool, targetX=integer, targetY=integer, targetZ=integer,
                    match=integer, search=caveSearch),
      dict(action=Choice("finish menu amount portal again battle summon input find travel"), prompt=Text(520), choices=Array(Text(114),8),
           phase=Range(0,10000), maximum=amount, state=Array(integer,8), personal=Array(integer,8),
           funds=Array(integer,8), power=Array(Range(-99,99),4), experience=Range(0, 100000000),
           mana=integer, movement=integer, skill=Range(-1,27), rank=mastery, temporary=bool,
           units=Array(creatureId,7), counts=Array(stock,7), remove=Range(-1,63),
           artifact=Range(-1,170), spell=Range(-1,69), reveal=Range(0,60),
           enemy=creatureId, quantity=amount, severity=Range(0,100), renew=bool,
           search=caveSearch, target=Range(-1,170), pick=Range(0,65535),
           journal=caveJournal, job=Choice("none takeMine attack steal trail revealHeroes revealTowns hideHeroes hideTowns"),
           expose=Range(0,60), bring=Range(0,100), scroll=Range(-1,69), consume=Array(bool,19),
           morale=Range(-3,3), luck=Range(-3,3)))


event("Potion", dict(site=Range(1,99), charges=Range(1,3), human=bool, defender=bool,
                     otherHuman=bool, mixed=bool, power=integer, roll=Range(0,100)),
      dict(drink=bool, prompt=Text(220), attack=Range(0,20), defense=Range(0,20),
           morale=Range(0,3), luck=Range(0,3), sealMana=bool, losePower=bool))
event("Prayer", dict(unit=creatureId, spell=Range(0,69), cursed=bool, recanter=bool,
                     inhibition=bool, dragons=bool, vulnerability=bool),
      dict(duration=Range(0,100), mastery=mastery))


event("Battlefield", dict(object=integer, subtype=integer, terrain=integer, magic=integer,
                          opponent=bool, siege=bool, quick=bool), dict(stem=Text(7)))
event("Backdrop", dict(variants=Range(1,101), tile=Range(0,255), roll=Range(0,100)),
      dict(index=Range(0,100)))
event("Defense", dict(unit=creatureId, enemy=creatureId, defense=integer, aimed=bool),
      dict(value=integer))
event("Bolt", dict(source=Range(0,186), target=Range(0,186)), dict(hex=Range(-1,186)))
event("Piercing", dict(attack=integer, defense=integer, count=stock, archery=mastery,
                       bow=bool, string=bool, arrows=bool, bless=Range(-1,3),
                       curse=Range(-1,3), shield=Range(-1,3), primaryShield=bool),
      dict(damage=stock))
challenge = record("Challenge", day=stock, ai=integer, guards=integer)
reinforcement = record("Reinforcement", unit=creatureId, count=amount,
                       hex=Range(0,186), pick=stock)
event("Karma", dict(counter=stock, roll=Range(0,9), human=bool, expanded=bool, seed=stock,
                     roster=Array(creatureId,112), random=Array(Range(0,65535),3), options=challenge),
      dict(counter=stock, stacks=Array(reinforcement,6), bonus=stock))


event("SpellLoot", dict(seed=Range(11,55), x=integer, y=integer, z=integer, human=bool,
                        luck=mastery, wisdom=mastery, levels=Array(integer,70),
                        allowed=Array(bool,70), random=Array(Range(0,65535),11)),
      dict(learn=Array(bool,70), notice=Text(420)))
event("Rune", dict(roll=Range(0,65535), spell=Range(0,9), human=bool, allowed=Array(bool,10)),
      dict(spell=Range(0,9), prompt=Text(200), cast=bool, mana=Range(0,100)))
event("AdventureSummon", dict(spell=Range(-1,69), terrain=integer, power=integer, mana=integer,
                              used=bool, human=bool, skills=Array(mastery,4), fits=Array(bool,4),
                              learned=Array(bool,4), costs=Array(integer,16)),
      dict(unit=creatureId, count=amount, cost=amount, notice=Text(240)))


weekKind = Choice("ordinary monster resource player inferno")
event("Forecast", dict(current=weekKind, subtype=integer, grail=bool, roll=Range(0,65535),
                       playerUnit=creatureId, eligible=Array(bool,197), fallback=Array(bool,197)),
      dict(kind=weekKind, subtype=Range(-1,196)))
event("WeekEffect", dict(kind=weekKind, subtype=Range(0,196), width=integer, week=integer,
                         stats=Array(integer,7), danger=bool, banner=bool),
      dict(extra=Array(amount,7), refugees=bool, mines=bool, wandering=bool, banner=bool,
           placements=Range(0,48), minimum=Range(0,4095), maximum=Range(0,4095),
           report=Text(320), forecast=Text(140)))
event("Mysticism", dict(rank=mastery, level=integer, mana=integer, limit=integer,
                         specialist=bool, human=bool), dict(mana=integer))
event("Divination", dict(kind=Choice("guild hero week"), rank=mastery, guild=integer,
                          town=integer, mana=integer, name=Text(80),
                          dist2=integer, radius=integer, level=integer),
      dict(allow=bool, mana=amount, movement=bool, prompt=Text(240)))


event("NeutralLeader", dict(human=bool, wandering=bool, vacant=bool, roll=Range(0, 99), options=challenge), dict(lead=bool))
event("Alliances", dict(active=Array(bool, 8), teams=Array(Range(-1, 7), 8),
                        count=Range(0, 8), player=Range(-1, 7)),
      dict(action=Choice("keep ask assign accept"), total=Range(0, 8),
           possible=Array(bool, 8), teams=Array(Range(-1, 7), 8), prompt=Text(200)))
event("Transfer", dict(object=integer, subtype=integer, owner=Range(-1, 7), player=Range(0, 7),
                       capture=bool, active=Array(bool, 8), visitor=bool, full=Array(bool, 8)),
      dict(allow=bool, recipient=Array(bool, 8), neutral=bool, prompt=Text(180)))


event("Coffers", dict(subtype=integer), dict(traps=bool, scrolls=bool))
reward = record("ChestReward", kind=Choice("none gold upgrade resource primary artifacts skill mine scroll mana experience"),
                id=integer, amount=Range(0,100000000), label=Text(116))
event("Chest", dict(subtype=integer, x=integer, y=integer, human=bool, level=integer, wealthy=bool,
                    mastery=Array(mastery,28), warfare=Range(0,27), troops=Array(troop,7),
                    upgrades=Array(creatureId,7), prices=Array(integer,7), roll=Array(Range(0,65535),10),
                    items=Array(Range(-1,170),2), spells=Array(Range(0,69),5), mine=integer),
      dict(rewards=Array(reward,2), prompt=Text(400), defaultChoice=Range(0,1), gold=amount,
           curses=Range(0,15)))
event("ChestCurse", dict(mask=Range(0,15)), dict(spells=Array(Range(0,80),4), duration=Range(0,255)))


event("CompanyRelations", dict(morale=integer, diplomacy=mastery, luck=mastery,
                               troops=Array(troop,7), rolls=Array(Range(1,100),16)),
      dict(units=Array(creatureId,7), counts=Array(stock,7), report=Text(520)))
event("Prophecy", dict(difficulty=Range(0,4), power=Array(integer,4), pick=Range(0, 65535),
                       shuffle=Range(0,65535)),
      dict(power=Array(Range(0,99),4), card=Range(0,34), notice=Text(182)))
event("Hourglass", dict(spare=Array(bool,3), human=bool, equipped=bool,
                        summoned=Range(0,100), power=integer),
      dict(leader=Range(-1,155), name=Text(13), prompt=Text(420),
           level=Range(1,75), experience=Range(0,100000000), stats=Range(0,99),
           mana=Range(0,32767), mastery=Array(mastery,28), spells=Array(bool,70)))
event("Offering", dict(victory=bool, stat=Range(0,99), power=integer, empty=bool),
      dict(increase=bool, cost=Range(0,1), surrenderItem=bool, imps=Range(0,7),
           devils=Range(0,7), notice=Text(420)))


event("Metamorph", dict(phase=Choice("turn kill end"), origin=creatureId, unit=creatureId,
                         initial=stock, current=stock, count=stock, victim=creatureId,
                         pick=Range(0,65535), level=Array(integer,197), hp=Array(integer,197)),
      dict(unit=creatureId, count=stock))
event("Scroll", dict(spell=Range(0,69), flags=integer, karma=integer),
      dict(target=Choice("none enemy ally dispel teleport scatter obstacle wall siege"),
           description=Text(228)))
event("LivingScrolls", dict(phase=Choice("round action target"), seed=integer, x=integer, y=integer, z=integer,
                            round=integer, scrolls=Range(0,5), chance=integer, stacks=Range(0,42),
                            actor=Range(0,41), hero=integer, roll=Range(1,100),
                            spells=Array(Range(0,69),5), targets=Range(0,187)),
      dict(chance=Range(0,200), cast=bool, index=Range(0,4), target=Range(-1,186)))


event("VeteranTrait", dict(unit=creatureId, rank=Range(0,10)),
      dict(resistance=Range(0,100), regenerate=Range(0,100), healing=amount))


companion = record("Commander", status=Choice("absent alive dead"), faction=Range(0,8),
                   level=Range(0,74), experience=stock, skills=Array(Range(0,5),6),
                   abilities=Range(0,32767), lessons=stock, equipment=Array(Range(-1,155),6),
                   battles=Array(Range(0,10000),6))
event("CommanderRules", dict(hero=integer, faction=Range(0,8)),
      dict(starts=bool, choose=bool, enhanced=bool, limit=Range(4,6)))
event("CommanderVisit", dict(kind=Choice("create town sanctuary hut stone afterBattle"),
                             npc=companion, hero=integer, human=bool, faction=Range(0,8),
                             town=Range(-1,8), mage=Range(0,5), skill=Range(-1,27), stone=integer,
                             choice=Range(-1,9), limit=Range(4,6), enhanced=bool, select=bool,
                             roll=Range(0,65535), alive=bool, funds=Array(integer,7)),
      dict(npc=companion, action=Choice("skip pay choose accept"), payment=Range(0,6),
           amount=amount, prompt=Text(420), notice=Text(410)))
event("CommanderLevel", dict(npc=companion, earned=stock, human=bool, limit=Range(4,6),
                             archetype=Range(0,17), choice=Range(-1,7), roll=Range(0,65535)),
      dict(npc=companion, remaining=bool, prompt=Text(180), options=Array(Text(66),8)))
event("CommanderStats", dict(npc=companion, enhanced=bool, heroAttack=integer, heroDefense=integer,
                             roll=Range(0,65535)),
      dict(attack=stat, defense=stat, hp=amount, low=amount, high=amount, speed=Range(0,99),
           resistance=Range(0,100), power=amount, spell=Range(-1,69), casts=Range(0,20),
           additional=Range(-1,69), ranged=bool, flight=bool, twice=bool, freeAttack=bool,
           adjacent=bool, breath=bool, block=Range(0,100), charge=bool, halveDefense=bool,
           paralyze=Range(0,100), deathStare=bool, shield=bool, unlimited=bool, regeneration=bool,
           fear=bool, undead=bool, title=Text(48), description=Text(640)))
event("CommanderHint", dict(skill=Range(0,27)), dict(text=Text(130)))


wornItems = Array(Range(0,19),171)
event("GearRoll", dict(available=Array(bool,28), draw=Array(Range(0,65535),20), warfare=bool),
      dict(slots=Array(Range(0,9),10), values=Array(Range(0,5),10),
           mask=Array(Range(0,15),10), lessons=Array(Range(-1,27),10)))
event("GearChange", dict(skill=Range(0,27), mastery=mastery, equip=bool, full=bool),
      dict(mastery=mastery))
event("GearToggle", dict(item=Range(0,170), disabled=integer), dict(mask=stock))
event("GearPower", dict(worn=wornItems, diplomacy=mastery, unit=creatureId,
                        level=integer, living=bool, undead=bool),
      dict(diplomacy=mastery, strength=Range(1,10), attack=stat, defense=stat, health=amount, speed=stat))
event("GearAuras", dict(worn=wornItems), dict(friendly=Array(Range(-1,80),12),
      hostile=Array(Range(-1,80),12), duration=Range(0,100), mastery=mastery))
gift = record("Gift", unit=creatureId, count=stock)
event("WeeklyGear", dict(worn=wornItems, hero=integer, human=bool, difficulty=Range(0,4),
      disabled=integer, phase=Range(0,4), troops=Array(troop,7), flags=Array(integer,7),
      defense=integer, skills=Array(mastery,28), full=bool, spells=Array(bool,70),
      spareBoots=bool, roll=Array(Range(0,65535),6), path=Range(0,6), career=Range(0,5),
      victories=stat), dict(
      gifts=Array(gift,9), units=Array(creatureId,7), extra=Array(stock,7), gold=stock,
      experience=amount, knowledge=Range(0,10), reveal=Range(0,64), spell=Range(-1,69),
      artifact=Range(-1,170), spend=Range(-1,170), prompt=Text(220), movement=amount,
      lesson=Range(-1,27), modify=creatureId, power=Choice("none twice freeAttack"),
      enemy=creatureId, count=amount))
event("Medal", dict(faction=Range(0,8), built=Array(bool,48)), dict(build=Array(integer,4)))


henchRules = record("HenchSettings", enhanced=bool, minimum=amount, maximum=amount,
                    base=amount, random=amount, battlePercent=Range(0,100), perLevel=amount,
                    level=amount, daily=amount, ai=Range(0,1000), loss=Range(0,100),
                    ranks=bool, banners=bool, free=bool, magic=Range(0,100), extra=Range(0,100),
                    returnUnit=bool, scaled=bool, campaign=bool, guards=bool, revive=bool)
hench = record("Henchman", unit=creatureId, status=Choice("new declined active dead"),
               experience=stock, stackXP=amount, banner=Range(-1,8))
event("HenchRules", dict(hero=integer), dict(settings=henchRules))
event("HenchOptions", dict(settings=henchRules, option=Range(-1,8), value=Range(-1,1000000)),
      dict(settings=henchRules, labels=Array(Text(70),9), maximum=amount))
event("HenchSelect", dict(settings=henchRules, npc=hench, troops=Array(troop,7),
                          shots=Array(integer,7), human=bool, slot=Range(-2,6),
                          hasBanner=bool, roll=Range(0,65535)),
      dict(npc=hench, slots=Array(bool,7), remove=Range(-1,6), give=creatureId, banner=bool))
event("HenchStats", dict(settings=henchRules, npc=hench, day=amount, level=integer,
                         spells=integer, power=integer, knowledge=integer,
                         attack=integer, defense=integer, speed=integer, low=integer, high=integer,
                         health=integer, fight=integer, ai=integer, gold=integer,
                         difficulty=integer, human=bool, faction=integer, tier=integer,
                         tactics=integer), dict(level=stock, experience=stock, requirement=stock,
                         price=stock, attack=amount, defense=amount, speed=Range(0,99),
                         low=amount, high=amount, health=amount, stackXP=amount,
                         bonusCasts=amount, bonusDamage=integer, guard=creatureId, count=amount))
event("HenchReward", dict(settings=henchRules, npc=hench, human=bool, level=integer, tier=integer,
                          alive=bool, gain=stock, roll=Range(0,65535)), dict(npc=hench))


reinforcementHex = record("GuardHex", unit=creatureId, count=amount, hex=Range(0,186), ally=bool)
blocker = record("Obstacle", id=Range(0,90), hex=Range(0,186))
event("SiteBattle",dict(site=Range(0,99), severity=Range(0,100), human=bool, level=integer, round=integer,
                        stage=Choice("setup round action"), side=integer, index=integer,
                        action=Choice("other move attack shoot defend"), roll=Range(0,65535), expanded=bool),
      dict(terrain=Range(-1,9), noTactics=bool, hp=amount, speed=Range(0,99), bonus=stat, counters=amount,
           twice=bool, flying=bool, melee=bool, adjacent=bool, freeAttack=bool, fire=bool,
           walls=Array(blocker,90), stacks=Array(reinforcementHex,15), clear=bool, noMachines=bool,
           start=Array(Range(0,186),14), spread=bool, mirror=bool,
           flames=Array(Range(0,186),20), sand=Array(Range(0,186),10), remove=Array(Range(0,186),3),
           stone=Range(0,5), poison=Range(0,5), protect=creatureId, volley=creatureId,
           waves=Array(Range(0,200),3), ward=bool, weaken=Range(-1,69), age=bool, power=Range(0,100)))
townOrder = record("TownOrder", unit=creatureId, count=stock, price=Array(integer,7), experience=stock)
event("TownOrders", dict(human=bool, garrison=bool, choice=Range(-1,6),
                         offers=Array(townOrder,7), funds=Array(integer,7), capacity=Array(bool,7)),
      dict(labels=Array(Text(112),7), selected=Range(-1,6), message=Text(310)))


species = record("Species", unit=creatureId, count=stock, level=integer, value=stock, growth=integer,
                 damage=integer, hp=integer, speed=integer, charges=integer, shots=integer,
                 attack=integer, defense=integer, hits=Array(bool,11), shooter=bool, weekly=bool,
                 times=Range(0,10000), steps=Array(stock,5), acquired=Array(bool,11))
event("EmeraldTower",dict(human=bool, mithril=bool, day=stock, used=stock, phase=integer, choice=integer,
                          species=Array(species,7), funds=Array(integer,8), total=Range(0,197),
                          roll=Array(Range(0,65535),4)),
      dict(action=Choice("finish menu deposit enhance"), prompt=Text(520), choices=Array(Text(114),8),
           phase=Range(0,10000), slot=Range(-1,6), price=Array(Range(-7,100000000),8),
           sacrifice=amount, steps=Array(amount,5), ability=Range(0,11), title=Range(0,76),
           attack=stat, defense=stat, damage=stat, hp=amount, speed=stat, growth=stat,
           shots=stat, charges=stat, value=stock))
event("SpeciesTitle",dict(id=Range(1,76), acquired=Array(bool,11)),
      dict(prefix=Text(30), details=Text(256)))


event("RogueTarget",dict(items=Array(Range(-1,170),19)),dict(slot=Range(-1,18),priority=Range(0,30)))
event("CaveSale",dict(object=integer, market=bool, cargo=Array(stock,8), trail=bool, roll=Array(Range(0,65535),4)),
      dict(item=Range(-1,7),gold=stock,prizes=Array(Range(-1,170),2),prompt=Text(320)))
event("CavePowers",dict(lessons=Array(Range(0,3),4),pools=Range(0,15),altars=Range(0,15),round=integer),
      dict(wealth=bool,retaliate=bool,extraSpell=bool,steal=bool,enchant=Array(Range(0,69),4),
           venom=bool,fork=bool,vitality=bool,gain=Range(0,10)))


event("MithrilFind", dict(site=Choice("resource campfire garden mill wheel mine income"),
                          resource=integer, amount=integer, roll=Range(0,65535),
                          interval=Range(0,35), bonus=integer, locked=bool),
      dict(doubled=bool, bars=amount, interval=Range(0,35), gold=stock))
event("Enhance", dict(object=integer, subtype=integer, allied=bool, owned=bool, nearHero=bool,
                      visited=bool, balance=stock, current=integer, options=integer, roll=integer,
                      level=integer, existing=bool, evolved=bool, choice=Range(-1,8),
                      changing=bool, noTerrain=bool),
      dict(action=Choice("skip mine upgrade terrain shrine skill study mill reveal lighthouse"),
           price=Range(0,7), value=integer, prompt=Text(420), choices=Array(Text(70),9)))
event("University", dict(offered=Array(integer,4), skill=Array(mastery,28), human=bool, gold=integer),
      dict(first=Range(-1,27), second=Range(-1,27), price=amount, prompt=Text(230)))


event("Champion",dict(hero=Range(0,155), policy=policy, ability=integer, subject=integer),
      dict(kind=Range(-1,7), target=integer, alternate=creatureId, upgrade=creatureId,
           attack=Range(-20,50), defense=Range(-20,50), damage=Range(-20,50),
           title=Text(66), detail=Text(480)))
event("Recruits",dict(hero=Range(0,155), policy=policy, day=integer),
      dict(unit=Array(creatureId,3), low=Array(Range(0,32767),3), high=Array(Range(0,32767),3)))
event("HeroStart",dict(hero=Range(0,155), policy=policy, random=bool, owner=integer, roll=Array(Range(0,65535),4)),
      dict(primary=Array(Range(-128,127),4), skill=Array(mastery,28), spell=Array(bool,70),
           machines=Array(bool,3), unit=Array(creatureId,7), count=Array(stock,7)))
event("LegacyBonus",dict(hero=Range(0,155), policy=policy, day=integer),
      dict(gold=amount, experience=amount, mana=stat, movement=amount))
event("Settlement",dict(site=integer, policy=policy, roll=Range(0,3)),
      dict(site=Range(-1,150), unit=creatureId))
event("Mature",dict(day=integer, last=integer, policy=policy),
      dict(unit=creatureId, gold=amount, hp=amount, stage=Range(0,100)))


event("HeroNote",dict(hero=Range(0,155), policy=policy),dict(biography=Text(640), notice=Text(720)))


event("MonsterPerk", dict(unit=creatureId, trained=bool),
      dict(spell=Range(-1,80), rank=mastery, counters=stat, reach=stat,
           penetration=Range(0,100), slowImmune=bool, decay=bool, furious=Range(0,100)))
event("TroopLoss", dict(unit=creatureId, count=damage), dict(lost=damage))
event("MagicExposure", dict(unit=creatureId, spell=integer), dict(percent=Range(0,1000)))
event("MonsterHit", dict(unit=creatureId, target=creatureId, count=damage,
      ranged=bool, active=bool, living=bool, fireImmune=bool, mindImmune=bool, antiMagic=integer,
      sourceFireImmune=bool, sourceProtection=integer, roll=Range(0,99)),
      dict(spell=Range(-1,80), turns=Range(0,255), damage=damage, area=bool, suppress=bool, curse=bool))
event("MonsterRecovery", dict(unit=creatureId, count=damage, original=damage, roll=Range(0,99)),
      dict(spell=Range(-1,80), turns=Range(0,255), rank=mastery, healing=stat, revive=bool, wound=stat))


event("Specialist", dict(ability=integer, subject=integer, level=integer, tier=integer,
                         hp=integer, spellLevel=integer, damage=bool, anyHex=bool),
      dict(damage=stat, hp=amount, commander=Range(0,32767), mana=stat, drain=stat,
           flight=bool, opening=Range(-1,69), hostile=bool, spell=Range(-1,69)))
event("AutomaticSpell", dict(original=integer, spell=integer, level=integer, damage=bool),
      dict(interval=Range(0,100)))


machine = Choice("ballista cart tent catapult")
event("MachineRules", dict(expanded=bool), dict(mode=Choice("ordinary upgrade field multiple"),
      cartMovement=stat, prices=Array(amount,3), extraLimit=stat))
event("Workshop", dict(machine=machine, factory=bool, price=amount, stock=integer, age=integer,
                        built=bool, level=integer, owned=integer, upgrades=integer,
                        gold=integer, ai=bool, day=integer),
      dict(stock=stat, cost=amount, maximum=stat, upgrade=bool, autoBuy=stat, note=Text(220)))
event("MachineStack", dict(machine=machine, level=integer, attack=integer, defense=integer,
                            skill=mastery, amount=integer, owned=integer, trained=bool),
      dict(count=stat, health=amount, low=stat, high=stat, shots=stat, speedLoss=stat, fireball=bool,
           damagePercent=Range(0,20000), crit=Range(0,100), penetration=Range(0,100), noRange=bool,
           mana=stat, shotsUnlimited=bool))
event("TentPower", dict(level=integer, skill=mastery, specialist=bool, defense=integer, tents=integer,
                         owned=integer), dict(low=damage, high=damage, rolls=stat, step=stat))


event("CardGame",dict(day=integer,last=integer,score=integer,players=Range(2,5),
      luck=integer,skill=mastery,trinkets=stat,hourglass=bool,fortune=bool,air=mastery,mana=integer,
      gold=integer,movement=integer,cast=bool,high=bool,roll=Range(1,100),extra=Range(0,50),
      prize=Range(100,108),deal=bool),dict(allow=bool,low=amount,high=amount,cost=stat,
      luck=integer,score=integer,last=integer,gold=integer,prize=Range(-1,108),
      fight=bool,spent=stat,result=Text(220)))
event("Contracts",dict(units=Array(bool,197),roll=Array(Range(0,65535),6)),dict(offers=Array(creatureId,6)))
event("Freelancers",dict(unit=creatureId,tier=integer,day=integer,price=amount),
      dict(count=Range(0,4095),cost=damage,delay=stat))
event("Pursuit",dict(remaining=integer,allied=bool,active=bool,reached=bool),
      dict(action=Choice("stay move attack release dismiss")))


event("Garrison",dict(width=integer,ordinal=stat,terrain=Range(0,7),roll=Range(0,65535),
      expanded=bool,vertical=bool,anti=bool),dict(spawn=bool,reset=bool,subtype=Range(0,4),
      wings=creatureId,flanks=stat,center=creatureId,line=stat))
event("GarrisonWeek",dict(count=Array(amount,7)),dict(add=Array(amount,7)))
event("GarrisonFight",dict(terrain=Range(0,7),round=amount),
      dict(rocks=Array(blocker,19),mines=Array(Range(0,186),22),sand=bool,
           walls=Array(Range(0,186),10),fields=Array(Range(0,186),3),cold=Array(Range(0,186),4),forget=bool))
event("GarrisonLoot",dict(roll=Array(Range(0,65535),9)),
      dict(funds=Array(stat,8),gold=Range(0,2500),artifact=Range(-1,143)))


event("TownExpansion",dict(town=Range(0,8),slot=Range(-1,6),built=bool,locked=bool,
      issued=amount,growth=amount,price=Array(amount,7),mithril=bool,ai=bool,roll=Range(0,1000)),
      dict(increase=amount,cost=Array(amount,8),lock=bool,message=Text(140)))


mission = Choice("report resource scroll garrison dwelling sabotage")
event("SpyOrders",dict(scouting=mastery,training=bool,trained=bool,home=bool,guard=bool,
      elapsed=integer,waiting=bool,occupied=bool,revealed=bool),
      dict(recruit=bool,send=bool,recall=bool,delay=Range(0,3),operations=Array(bool,6)))
event("SpyMission",dict(action=mission,hero=integer,town=Range(0,8),fort=mastery,guard=bool,
      success=amount,attempts=amount,dice=Array(Range(1,21),5),index=Range(0,7),
      available=damage,unit=creatureId,spellLevel=Range(0,5),built=Array(bool,44),
      building=Range(0,32)),dict(exposure=Range(0,100),lost=bool,attempts=amount,
      success=amount,amount=damage,report=bool,resources=bool,steal=bool,
      demolish=Range(-1,43),retry=bool))


event("Scry",dict(object=integer,level=integer,mastery=mastery,sameLevel=bool,
      distanceSquared=integer,visible=bool,ready=bool,claimed=bool),
      dict(action=Choice("none inspect reveal visit")))
event("EnrichPickup",dict(level=integer,mastery=mastery,resource=Range(-1,7),
      original=damage),dict(extra=amount))


event("Lesson",dict(weekly=bool,eagle=mastery,wisdom=mastery,scholar=mastery,book=bool,
      vacant=bool,level=Array(Range(0,5),70),draw=Array(Range(0,65535),3)),
      dict(first=Range(-1,69),second=Range(-1,69),retire=bool))
event("ExtraTraining",dict(learning=mastery,roll=Range(1,100),primary=Range(0,3)),
      dict(increase=Range(-1,3)))
event("SkillMorning",dict(day=integer,weekday=Range(1,7),skills=Array(mastery,28),
      ai=bool,rivals=bool,spyglass=bool,speculum=bool,disabled=bool,
      estate=Array(Range(-1,5),3),roll=Array(Range(0,65535),6)),dict(rogues=stat,
      estate=Array(Range(-1,5),3),payout=Array(stat,6),experience=amount))
event("Disarm",dict(resistance=mastery,loss=Array(damage,7)),
      dict(replace=Array(bool,7)))
event("FieldTactics",dict(tactics=mastery),dict(speed=mastery,replace=bool))


event("SkillFactors",dict(rank=mastery),
      dict(defense=chance,sorcery=chance,resistance=chance,setBonus=chance,minimumSpeed=Range(0,20)))
event("CounterSpell",dict(rank=mastery,bird=bool,watchman=bool,emblem=bool,roll=Range(0,99)),
      dict(cancel=bool))
event("SkillClash",dict(mysticism=mastery,mana=amount),dict(sealed=amount))
event("LuckyRanks",dict(luck=mastery,navigation=mastery,aboard=bool,live=Array(bool,7),
      pick=Array(Range(0,65535),3),roll=Array(Range(1,100),3)),
      dict(bonus=Range(0,3),fortune=Array(bool,7)))
event("FieldRescue",dict(rank=mastery,level=integer,ammo=bool,health=Array(amount,7),
      losses=Array(damage,7),roll=Range(1,50),first=Range(0,6)),dict(slot=Range(-1,6),count=amount))
event("OpeningShot",dict(artillery=mastery,targets=Array(damage,21)),
      dict(target=Range(-1,20),factor=Range(0,4)))
event("ScoutStep",dict(scouting=mastery,human=bool,level=integer,week=amount,draw=Range(0,2399),
      roll=Array(Range(0,65535),3), rank=Range(0,5), hero=integer, profession=integer, attack=integer,
      specialty=bool, worn=Array(bool,171), day=integer, localTroop=creatureId, mithril=bool,
      wisdom=Range(0,5), seed=Range(0,65535)),dict(mana=stat,gold=amount,resource=Range(-1,7),quantity=stat,
      event=Choice("none recruit patrol camp treasure study insight"),tier=Range(0,7),morale=bool,luck=bool,
      experience=amount,movement=stat,radius=Range(0,30),quality=Range(0,4), unit=creatureId,
      drawGrowth=Range(0,2), reward=Range(0,6), maximum=Range(0,5),
      prize=Range(0,4), text=Text(148)))


event("MapCharter",dict(conflux=bool,banner=bool,selected=Range(-1,2097151),
      toggle=Range(-1,20),draw=Array(Range(0,65535),2)),
      dict(mask=Range(0,2097151),prompt=bool,announce=bool,eligible=Array(bool,21),
           title=Array(Text(128),21)))
event("RuleCreature",dict(mask=Range(0,2097151),id=creatureId,speed=stat,maximum=stat,
      flying=bool,shooting=bool,health=damage),
      dict(speed=stat,health=damage,ground=bool,melee=bool,doubleStrike=bool,breath=bool))
event("RuleCompany",dict(mask=Range(0,2097151),creature=creatureId,count=damage,level=integer,neutral=bool),
      dict(unit=creatureId,quantity=damage,companion=creatureId,stock=amount))
event("RuleVisit",dict(object=integer,water=bool,human=bool,level=integer,week=amount,
      draw=Range(0,63)),dict(enemy=creatureId,count=amount,gold=damage))
event("RuleGift",dict(level=integer,human=bool),dict(quality=Range(0,4)))
event("RuleBanner",dict(town=Range(0,8),difficulty=Range(0,4),week=Range(1,4),
      defenders=Array(creatureId,14)),dict(unit=creatureId,grow=bool))


event("MapOptions",dict(randomMap=bool,trained=bool,commanders=bool),
      dict(artifacts=Array(Range(-1,1),171),noAssembly=Array(bool,171),
           spells=Array(bool,70),substitute=Array(Range(-1,69),70),
           guild=bool,shrines=bool,scholars=bool,scrolls=bool,starting=bool,extensions=bool,
           movement=bool,mana=bool,hidden=bool,signs=bool,quickChoice=bool,
           messages=bool,muted=Range(0,15)))
event("TownSelection",dict(faction=Range(0,8),draw=Range(0,65535),
      tiers=Array(Range(-1,7),7),roll=Array(Range(0,1),7)),
      dict(faction=Range(-1,8),line=Array(Range(-1,13),7),guild=Range(0,5)))
event("Construction",dict(built=Range(0,2),difficulty=Range(0,4),ai=bool,
      prices=Array(amount,7)),dict(allowSecond=bool,refund=Array(amount,7)))
orderLine=record("RecruitmentLine",unit=creatureId,stock=Range(0,32767),cost=Array(stock,8))
event("BulkOrder",dict(funds=Array(integer,8),lines=Array(orderLine,7),troops=Array(gift,7)),
      dict(purchase=Array(Range(0,32767),7),notice=Text(192)))
event("SkillOrder",dict(shift=bool,control=bool,count=Range(0,28),sequence=Array(Range(-1,27),28)),
      dict(sequence=Array(Range(-1,27),28),display=bool))


event("WildStack",dict(unit=creatureId,tier=Range(-1,7),strong=bool,locked=bool,
      count=Range(0,4095),mood=Range(0,15),roll=Range(0,65535)),
      dict(count=Range(0,4095),mood=Range(0,15)))
event("GuardForce",dict(day=amount,difficulty=Range(0,4),heroLevel=integer,object=integer,
      subtype=integer,side=Range(0,1),human=bool,neutral=bool,ai=bool,unit=creatureId,
      tier=Range(-1,7),faction=Range(-1,8),health=stock,shooter=bool,living=bool,options=challenge),
      dict(rank=Range(0,10),attack=amount,defense=amount,health=stock,speed=stat,
           low=amount,high=amount,bless=bool,precision=bool,extra=Range(-1,69),mastery=Range(0,3),
           mind=bool,fire=bool,abilities=Range(0,32767),commander=bool))
event("GuardGrowth",dict(kind=Choice("town mine event bank"),week=amount,ai=bool,
      guards=Array(gift,7),base=Array(creatureId,7),upgraded=Array(creatureId,7),
      growth=Array(amount,7),roll=Array(Range(0,65535),7),commander=creatureId,
      expanded=bool,rewards=Array(stock,7),troops=Range(0,127)),
      dict(guards=Array(gift,7),rewards=Array(stock,7),troops=Range(0,127)))
event("Replenish",dict(kind=Choice("standard utopia crypt chamber"),empty=bool,
      timer=amount,monday=bool,enhanced=bool,expanded=bool),
      dict(reset=bool,timer=amount,loot=amount,quality=Range(0,4),artifacts=Range(0,7),
           guards=Array(gift,7)))


event("WorldPlan",dict(expanded=bool,trained=bool,commanders=bool),
      dict(dwellings=bool,elite=bool,banks=bool,hives=bool,creatures=bool,ghosts=bool,
           artifacts=bool,terrain=bool,scrolls=bool,announce=bool))
event("WorldChange",dict(object=integer,subtype=integer,surface=integer,width=integer,
      count=Range(0,4095),tier=Range(-1,7),locked=bool,mood=integer,level=integer,
      quality=integer,available=Array(bool,171),counters=Array(stock,8),draw=Array(Range(0,65535),3),
      trained=bool,commanders=bool),
      dict(action=Choice("keep dwelling bank camp mill witch scroll chest gold unit item terrain"),
           target=Range(0,231),count=Range(0,4095),counters=Array(stock,8),banners=Range(0,2),
           scattered=bool))
rate = Range(0,10000)
training = record("TrainingPolicy", army=rate,garrison=rate,base=rate,human=rate)
event("TrainingRates",dict(difficulty=Range(0,4)),dict(rates=training))
event("ExperienceRate",dict(earned=stock,town=bool,human=bool,rates=training),dict(value=stock))


event("EditDialog",dict(trainer=bool,command=editCommand,slot=Range(-1,6),index=integer,
        hero=integer,level=integer,owner=integer,town=integer,active=bool,uses=stock,
        subject=Text(80),answer=Text(96),choice=Range(-1,7),
        x=integer,y=integer,z=integer,object=integer,subtype=integer,flags=Array(bool,6),
        month=integer,week=integer,day=integer,units=Array(creatureId,7),counts=Array(stock,7)),
      dict(action=Choice("cancel menu text apply"),command=editCommand,index=integer,
           target=Text(96),value=integer,mode=Choice("add set remove"),title=Text(180),
           prompt=Text(256),labels=Array(Text(80),8),options=Array(editCommand,8),
           ids=Array(integer,8),month=Range(0,65535),week=Range(0,4),day=Range(0,7),
           object=Range(0,231),subtype=Range(0,65535),level=Range(0,6424),
           amount=stock,repeatMenu=bool))


event("TileHint",dict(x=integer,y=integer,z=integer,object=integer,subtype=integer,
        hero=integer,city=integer,active=Range(-1,1)),dict(suffix=Text(96)))


mixShare = record("MixShare", unit=creatureId, weight=Range(0,420000000), spread=Range(0,5))
mixUnit = record("MixUnit", unit=creatureId, count=stock, fight=stock)
event("MixSeed", dict(unit=creatureId, count=stock, x=integer, y=integer, z=integer,
                      seed=stock, tier=Array(integer,197), faction=Array(integer,197),
                      fight=Array(stock,197), preset=Range(-1,4)),
      dict(count=Range(0,4095), scale=Range(0,41000000), slots=Array(mixShare,7),
           aggression=Range(-10,10), relentless=bool))
event("MixArmy", dict(unit=creatureId, count=stock, fight=stock, scale=Range(0,41000000),
                      seed=stock, slots=Array(mixShare,7), values=Array(stock,7)),
      dict(units=Array(creatureId,7), counts=Array(stock,7), reserve=stock))
event("MixResult",dict(unit=creatureId, count=stock, x=integer, y=integer, z=integer, reserve=stock,
                       original=Array(mixUnit,7), survivors=Array(mixUnit,7)),
      dict(count=Range(0,4095)))
event("MixView",dict(unit=creatureId, count=stock, scale=Range(0,41000000), hint=bool, name=Text(84),
                     names=Array(Text(84),7), counts=Array(stock,7), units=Array(creatureId,7)),
      # A title and seven full rows take up to 751 bytes before the terminator.
      dict(text=Text(768),exact=bool,single=bool,hide=bool))


# Human AI actions use ordered game operations. Heroes, artifacts and
# garrisons retain their normal inventory, experience and ownership rules.
event("AIPlan", dict(player=Range(0,7), generated=bool, day=stock, tyrant=bool, limit=Range(0,8)),
      dict(enabled=bool, replace=bool, equipment=bool, troops=bool, open=bool, upgrades=Range(0,2),
           hires=Range(0,8), mana=Range(0,2), growth=amount, recover=Range(0,100), demons=bool,
           necromancy=amount, skills=bool, trade=bool, gold=amount, income=amount, experience=amount))
event("AIHero", dict(hero=integer,level=integer,ability=integer,subject=integer,
                     primary=Array(integer,4)),dict(worth=integer,specialty=Range(0,1000)))
event("AIRecruit",dict(day=stock,limit=Range(0,8),count=Range(0,8),worst=integer,
                       tavern=Array(integer,2)),dict(slot=Range(-1,1),release=bool))
event("AIPromotion",dict(player=integer, hero=integer, rank=integer, faction=integer,
                         level=integer, ability=integer, subject=integer, schools=integer,
                         skills=Array(mastery,28), banned=Array(bool,28)),
      dict(skills=Array(mastery,28), portal=bool, fly=bool))
event("AITreasury",dict(funds=Array(integer,7), phase=Choice("begin endturn")),
      dict(funds=Array(integer,7)))
event("AILink",dict(unit=creatureId,count=stock,level=integer,upgrade=creatureId,base=creatureId,
                    upgrades=Range(0,2),hero=bool,last=bool,targets=Array(creatureId,7),
                    size=Array(stock,7)),dict(slot=Range(-1,6),count=stock,unit=creatureId,pay=bool))
aiStack=record("AITroop",unit=creatureId,count=stock,hp=stock,tier=integer,faction=integer,
               alive=bool,upgrade=creatureId)
event("AIRecovery",dict(recover=Range(0,100), demons=bool, specialty=integer, demonHP=stock,
                        necromancy=Range(0,1000000),percent=stock,raised=creatureId,raisedHP=stock,
                        original=Array(aiStack,7),survivors=Array(aiStack,7),enemies=Array(aiStack,7)),
      dict(units=Array(creatureId,7),counts=Array(stock,7)))
event("AIItem",dict(hero=integer, town=integer, day=integer, phase=Choice("morning night battle"),
                    id=integer, mod=integer, cost=integer, combination=integer, piece=integer, copies=integer,
                    skills=Array(mastery,28), worn=Array(integer,19), mana=integer, maximum=integer,
                    dragons=bool, knows=bool, armageddon=bool, refill=Range(0,2)),
      dict(worth=integer, keep=bool, trade=bool, sale=stock, priority=Range(0,100)))
event("AIPassage",dict(previous=integer,current=integer,visits=amount),dict(visits=amount,stop=bool))


event("Retinue", dict(leader=creatureId, unit=creatureId, neutral=bool, hp=stock, shots=stock),
      dict(hp=stock, shots=stock))
event("StackSpell", dict(unit=creatureId, count=stock, magic=integer, damage=stock),
      dict(spell=Range(-1,69), damage=stock))
event("FiringEffect", dict(unit=creatureId, target=creatureId, hero=integer, blind=stock),
      dict(preserveBlind=bool))
event("RaiseArmy", dict(hero=integer, skill=mastery, unit=creatureId, initial=stock,
                        surviving=stock, current=bool, attacker=bool),
      dict(gain=stock))


advanced = Range(0,5)
careerPath = Range(0,6)
career = record("Career", path=careerPath, level=advanced, skills=Array(advanced,28))
event("HeroTemplate",dict(hero=Range(0,155)),
      dict(skills=Array(Range(-1,27),2), ranks=Array(mastery,2), book=bool, spell=Range(-1,69),
           unit=Array(creatureId,3), low=Array(Range(0,32767),3), high=Array(Range(0,32767),3)))
event("CareerReview",dict(hero=Range(0,155), profession=Range(0,17), level=integer, human=bool,
                          limit=Range(8,28), skills=Array(advanced,28), chosen=careerPath,
                          wait=bool, answer=Range(-1,6), worn=Array(bool,171), medals=Range(0,7),
                          commander=integer, kills=stock, battles=stock, defeated=stock),
      dict(points=Array(Range(-100,10000),3), thresholds=Array(stat,4),
           chosen=careerPath, path=careerPath, level=advanced, candidates=Array(bool,7),
           name=Text(36), title=Text(36), permitted=Array(bool,28), ask=bool,
           sheet=Text(730), details=Text(730)))
event("SkillStudy",dict(skill=Range(0,27), rank=Range(1,5)),dict(text=Text(512)))
event("CareerLevel",dict(hero=Range(0,155), profession=Range(0,17), level=integer, human=bool,
                         career=career, limit=Range(8,28), banned=Array(bool,28),
                         roll=Array(Range(0,32767),6), phase=Choice("primary secondary")),
      dict(stat=Range(0,3), options=Array(Range(-1,27),3), power=Range(0,10)))


event("CareerRates",dict(rank=advanced),dict(
    skill=Array(Range(0,10000),28), specialist=Range(0,25), manaPercent=Range(0,100),
    minLand=Range(0,5000), recruit=bool, deploy=bool, raiseOther=bool,
    undead=Array(Range(0,196),6), raiseRate=Array(Range(0,100),6),
    aim=Range(0,5), unity=Range(0,5), teach=Range(0,5), learn=Range(0,5), luckDamage=stat, moraleDamage=stat))
adventurer = record("Adventurer", hero=Range(0,155), profession=Range(0,17), level=integer,
        human=bool, specialty=Range(-1,27), spellSpecialty=Range(-1,69), career=career, worn=Array(bool,171),
        discoveries=Array(stat,6),
        primary=Array(integer,4), points=Array(integer,3), commander=integer, kills=stock,
        victories=Array(stat,3))
event("CareerVisit",dict(leader=adventurer, object=integer, stat=Range(0,3),
                         roll=Range(0,100), choice=Range(0,3), medals=Range(0,7)),
      dict(extra=Range(0,9), medals=Range(0,7), stat=Range(0,3), offer=bool, text=Text(310)))
event("Nobility",dict(leader=adventurer, week=stock, last=stock,
                      faction=Range(0,8), growth=Array(stat,7), units=Array(creatureId,7),
                      capital=bool, enemy=bool, fort=Range(0,3), rolls=Array(Range(0,65535),3)),
      dict(bonus=Array(stat,7), text=Text(580), gold=amount, plunder=bool))
improvements=Array(mastery,24)
workshopPlan=record("Engineering", levels=improvements, maintained=stat, resisted=stat)
materialCost=record("MaterialCost", resource=Range(0,5), units=stock)
event("SkillLoot",dict(leader=adventurer, plan=workshopPlan, materials=Array(materialCost,7),
                       roll=Array(Range(0,65535),12),
                       troops=Array(troop,7), victory=bool, enemy=bool, attacking=bool, mithril=bool,
                       lost=Array(stock,7), vitality=Array(stock,7)),
      dict(restore=Array(stock,7), recruit=Range(-1,6), count=amount,
           cost=Array(stock,7), compensation=amount, goods=Array(amount,8), text=Text(475)))
event("EstatePile",dict(rank=advanced, level=integer, resource=Range(0,7), amount=stock,
                        specialist=bool),dict(amount=stock))

workEffects=record("EngineeringEffects", efficiency=Range(0,2000), defense=stat, attack=stat, fortified=amount,
        shield=Array(bool,3), protectArmy=bool, immunity=Range(0,100), aura=Range(0,100), auraBonus=bool,
        life=stat, firstSpeed=Range(0,2), shooter=stat, extraHealth=stat, healing=amount,
        recovery=amount, supply=amount, doubleTent=bool, extraTurn=bool, mana=stat, morale=Range(0,100),
        burn=Range(0,100), reserve=amount, gains=bool)
setEffects=record("SetEffects", power=stat, fire=stat, earth=stat, flat=stat, flame=stat,
        spell=Array(stat,70), diminish=stat, ward=stat, speed=stat, slow=stat, vitality=stat,
        dodge=Range(0,100), enemyMorale=stat, enemyLuck=stat, fearless=bool,
        bless=bool, curse=bool, mirror=bool, extras=Range(0,100), doubleCast=Range(0,100),
        poison=bool, champion=bool, uncapped=bool, living=stat, undead=stat, novice=bool,
        shield=stat, turns=stat, element=Range(0,4), reflect=Range(0,3))
event("BattleTraining",dict(leader=adventurer, specialtyKind=integer, specialtySubject=integer,
                            enemy=bool, siege=bool, attack=bool, round=integer, plan=workshopPlan, week=Range(0,46),
                            luck=integer, morale=integer, knownDamage=Array(bool,9), roll=Array(Range(0,65535),8)),
      dict(attack=stat, defense=stat, health=stat, speed=Range(0,20), minDamage=stat, maxDamage=stat,
           ranged=stat, movement=Range(0,20), morale=Range(-20,20), luck=Range(-20,20),
           volleyMin=amount, volleyMax=amount, bolt=amount, shots=Range(0,20), ballista=amount, machineLife=stat,
           heal=amount, critical=stat, criticalDamage=stat, pierce=stat, block=stat, mageProtection=Range(0,100),
           spellCrit=stat, spellCritDamage=stat, strength=integer, lucky=Text(200), machines=workEffects, sets=setEffects,
           battleCry=Range(0,90), initiative=Range(0,60), protection=Range(0,100),
           openSpell=bool, defensePool=stat))


officerClass = Range(0,29)
officerBonus = Array(Range(0,50000),8)
event("OfficerCareer",dict(leader=adventurer, npc=companion, unlock=Range(0,3),
                         answer=Range(-1,29), advance=bool, ancient=officerBonus,
                         roll=Range(0,65535), riddle=Range(0,8), guess=Range(0,9), clue=Range(0,9)),
      dict(path=officerClass, kills=Range(0,9999), maximum=Range(0,9999), master=bool,
           ancient=officerBonus, unlock=Range(0,3), candidates=Array(bool,30),
           title=Text(36), name=Array(Text(32),30), details=Array(Text(455),30),
           prompt=Text(246), traits=officerBonus, speed=Range(0,99), resistance=Range(0,100),
           riddle=Range(0,8), message=Text(250)))
officer = record("Officer", path=officerClass, kills=Range(0,9999), master=bool, level=Range(1,75),
                 magic=Range(0,5), faction=Range(0,8), traits=officerBonus, inherited=officerClass,
                 second=Range(-1,8), spell=Range(-1,69), hero=Range(0,155), experienceLevel=integer)
event("OfficerTraining",dict(leader=adventurer, officer=officer, npc=companion,
                             speed=Range(0,99), resistance=Range(0,100), cap=Range(0,9999), title=Text(36)),
      dict(stats="CommanderStatsResult", tentHP=amount, tentHeal=amount, tentPool=amount,
           ballistaHP=amount, ballistaDamage=amount, pacifist=Range(0,80), radius=Range(0,20),
           auraAttack=stat, auraDefense=stat, auraSpeed=Range(0,50), hostile=bool, critical=stat,
           magic=stat, slayer=bool, bless=bool, prayer=bool, shots=Range(0,99), closeShot=bool,
           fear=Range(0,100), attacks=Range(0,4), machine=stat, regenerate=Range(0,100)))
event("OfficerStrike",dict(officer=officer, shooting=bool, counter=bool, speed=stat, hp=stock,
                            capacity=stock, damage=stock, health=stock, targetHP=stock, before=stock, tier=integer,
                            dragon=bool, living=bool, undead=bool, adjacent=bool, kill=bool, other=bool, distance=stock,
                            rolls=Array(Range(0,99),8)),
      dict(experience=amount, gold=amount, mana=stat, drain=amount, weaken=stat, slow=stat,
           skeletons=amount, charm=bool, extra=stock, blast=stock, surround=stock, attackerBonus=bool, kill=bool,
           raised=creatureId, count=amount, arrows=Range(0,16), goods=Array(amount,7)))
event("OfficerDefense",dict(officer=officer, damage=stock, hp=stock, capacity=stock, speed=stat,
                             tier=integer, surround=bool, ranged=bool, spent=bool, roll=Range(0,99)),
      dict(damage=stock, spent=bool))
event("OfficerSpell",dict(officer=officer, casting=Range(0,69), level=integer, points=integer,
                         hero=integer, sorcery=advanced, critical=integer, criticalDamage=integer,
                         tier=integer, mana=integer, power=amount, roll=Range(0,99)),
      dict(mana=amount, power=amount, quantity=amount, resurrect=amount, haste=stat, block=amount,
           bloodlust=amount, summonedHP=amount, summonedDamage=amount))


event("OfficerStudy",dict(path=officerClass, kills=Range(0,9999), faction=Range(0,8),
                         choice=Range(-1,15), gold=integer, owned=Array(bool,70), levels=Array(Range(0,5),70)),
      dict(spells=Array(Range(-1,69),16), price=Array(amount,16), required=Array(stat,16),
           selected=Range(-1,69), cost=amount, message=Text(148)))


event("Improvement",dict(leader=adventurer, plan=workshopPlan, page=Range(0,7),
                         choice=Range(-1,2), funds=Array(integer,7), present=Array(bool,3),
                         levelUp=bool, roll=Array(Range(0,65535),50)),
      dict(title=Text(135), name=Array(Text(62),3), help=Array(Text(640),3), prompt=Text(715),
           buy=bool, cost=Array(amount,7), levels=improvements, primary=Range(0,4)))
event("EquipmentCare",dict(plan=workshopPlan, leader=adventurer, lost=Range(0,15), day=integer,
                            attack=bool, won=bool, troops=Array(troop,7), roll=Array(Range(0,65535),12)),
      dict(restore=Range(0,15), cost=amount, improved=stat, mana=stat, overflow=bool, experience=amount,
           unit=creatureId, count=amount, artifact=Range(-1,170), goods=Array(amount,7), text=Text(280)))
event("MachineImpact",dict(plan=workshopPlan, type=creatureId, opponent=creatureId,
                            attacker=bool, damage=stock, hp=stock, enemyHP=stock, unitHP=stock,
                            hits=stat, power=integer, level=integer, resistance=advanced, shooting=bool,
                            roll=Array(Range(0,99),6)),
      dict(weaken=stat, slow=stat, health=amount, blast=amount, extra=stock, burn=stock, shock=stock,
           spell=Range(-1,69), resistance=stat))
event("Treatment",dict(plan=workshopPlan, amount=stock, hp=stock, total=stock, limit=stock,
                       tier=integer, rolls=Array(Range(0,99),3)),
      dict(extra=amount, reward=amount, improve=Range(-1,4)))
event("MachineTravel",dict(supply=mastery),dict(movement=stat))


event("Ensemble",dict(worn=Array(bool,171), item=Range(0,170), equip=bool, inspect=bool),
      dict(stats=Array(Range(-50,50),4), pieces=Array(Range(0,170),6), text=Text(360)))
event("RelicReward",dict(leader=adventurer, claimed=Range(0,511), roll=Array(Range(0,99),3)),
      dict(relic=Range(-1,169), victories=Array(stat,3), text=Text(180)))


schoolEffects = record("SchoolEffects", values=Array(amount,70), power=stat, mana=stat,
                       earthBonus=stat)
event("Grimoire",dict(leader=adventurer, area=integer, mana=integer, capacity=integer, strength=integer,
                      week=Range(0,46), gearPower=stat, arrowWins=stat, upgrade=Array(stat,70), progress=Array(stock,70)),
      dict(enabled=bool, strength=stat, chance=Range(0,100), quota=Range(0,30), duration=stat,
           bonus=Array(Range(-5000,100000),70), percent=Array(stat,70), potency=Array(stat,70), limit=Array(stock,70),
           track=Array(Range(0,69),70), studied=Array(bool,70), upgraded=Array(bool,4),
           summoning=Array(stock,4), remember=Array(bool,32), recast=Array(bool,70), durationLimit=stat,
           startSpell=Range(0,69), cloneHealth=amount, cloneReserve=stat, manaBonus=stat, gearBonus=stat, weekMana=bool, effects=schoolEffects,
           schoolFactor=Array(Range(0,1000),70), variance=Array(Range(0,100),70)))
event("SpellLesson",dict(leader=adventurer, spell=Range(0,69), mastery=mastery, progress=stock, upgrade=stat,
                          chance=Range(0,100), quota=Range(0,30), spent=Range(0,30), quick=bool,
                          hit=bool, slain=bool, tier=integer, roll=Array(Range(0,65535),4)),
      dict(progress=stock, upgrade=stat, spent=Range(0,30), message=Text(110)))


event("SpellContinuation",dict(leader=adventurer, spell=Range(0,69), turn=integer, week=integer,
        known=Array(bool,70), mana=integer, capacity=integer, casts=stat, used=stat,
        expert=stat, bonus=stat, roundBonus=stat, weekBonus=stat, tome=bool, roll=Range(0,100), weekRoll=Range(0,99)),
      dict(allowed=Array(bool,70), expert=stat, bonus=stat, roundBonus=stat, weekBonus=stat,
           notice=Text(116), speed=Range(-1,1), refund=Range(0,100)))


event("MagicWeek",dict(roll=Range(0,46), alternate=bool, previous=Range(0,46)),
      dict(week=Range(0,46), text=Text(220)))


event("SpellImpact",dict(spell=Range(0,69), tier=integer,
      health=stock, damage=stock, mastery=stat, power=stat, visits=Range(0,5), mine=bool,
      shock=bool, burn=stock, roll=Array(Range(0,99),3)),
      dict(damage=stock, frost=stat, crush=stat, burn=stock, shock=stat, visits=Range(0,5), mine=bool))
enchantments = Array(amount,70)
event("EnchantedBlow",dict(attack=enchantments, guard=enchantments, attackerTier=integer,
      defenderTier=integer, troops=stock, damage=stock, defenderLife=stock, morale=bool, undead=bool, curses=stat, age=stat,
      ranged=bool, response=bool, preview=bool, kill=bool, hits=stat, power=stat, defensePower=stat,
      roll=Array(Range(0,99),10)),
      dict(damage=stock, steal=Range(0,4), avoid=bool, armor=stat, strength=stat,
           splash=stock, reduce=Range(0,7), leech=stock, blind=bool, slow=bool, fire=stat))


event("TimeMarket",dict(skill=Range(0,27), rank=advanced, gold=stock, attempts=stock, roll=Range(-1,2)),
      dict(cost=amount, rank=advanced, prompt=Text(220)))
event("Plunder",dict(career=career, object=integer, cost=stock, month=Range(1,32767),
                     chance=Range(0,100), bonus=Range(0,32767), treasure=Range(1,3)),
      dict(cost=stock, extra=Range(0,32767), gold=stock))
event("BankMedal",dict(leader=adventurer),dict(gold=amount))


event("DifficultyMenu",dict(options=challenge, page=Range(0,7), choice=Range(-1,7),
                            value=Range(-1,511), locked=bool),
      dict(text=Text(495), labels=Array(Text(80),8), count=Range(0,8), page=Range(0,7),
           ai=integer, guards=integer, low=Range(0,511), high=Range(0,511), prompt=Text(128),
           finish=bool, apply=bool))
event("RivalTurn",dict(options=challenge),dict(gold=amount, common=amount, recruits=Array(amount,3),
            experience=amount, mana=stat, movement=stat, troops=Array(stat,7), equipment=bool, spells=bool,
            replaceDoor=bool, opening=stat, hell=bool, primaryCap=Range(0,127), priority=Array(Range(0,170),171)))
event("RivalLevel",dict(options=challenge, flip=bool, rolls=Array(Range(0,3),3)),
      dict(bonus=Array(Range(0,4),4)))
event("RivalRecovery",dict(options=challenge, before=Array(gift,7), after=Array(gift,7)),
      dict(restore=Array(stock,7)))
event("DifficultyExperience",dict(options=challenge, computer=bool, experience=stock),
      dict(experience=stock))


event("ChallengeWeek",dict(options=challenge),dict(armies=bool, banks=bool, upgrade=bool))
event("StackGrowth",dict(options=challenge, unit=creatureId, tier=Range(0,7),
                         count=Range(1,4095), capDay=stock, upgrade=creatureId,
                         higher=creatureId, custom=bool, mood=Range(-5,15), roll=Range(0,5), canUpgrade=bool),
      dict(unit=creatureId, count=Range(0,4000), capDay=stock, extra=amount))
event("BankGrowth",dict(options=challenge, tiers=Array(Range(-1,7),7)),dict(extra=Array(stat,7)))


guardStats=record("GuardStats",attack=stock,defense=stock,low=stock,high=stock,hp=stock,speed=stock)
event("EncounterPlan",dict(options=challenge,object=integer,level=integer,attack=integer,
        defense=integer,health=stock,neutral=bool,human=bool,free=bool,roll=Array(Range(0,65535),14)),
      dict(commander=creatureId,stats=guardStats,protections=Array(Range(0,69),5),
           buffs=Array(Range(0,69),4)))
abilities=record("GuardTalents",doubleStrike=bool,block=Range(0,100),flight=bool,charge=bool,free=bool,
                 deathBlow=Range(0,100),returns=bool,close=bool,breath=bool,sweep=bool,melee=bool,
                 rebirth=bool,mental=bool,earth=bool,aura=Range(0,69),copy=Range(0,100),absorb=Range(0,100),
                 resist=Range(0,100),opening=Array(Range(0,100),4),follow=Array(Range(0,100),7))
event("GuardTraining",dict(options=challenge,unit=creatureId,ai=bool,neutral=bool,undead=bool,shots=stat,
        casts=stat,ranked=bool,commander=bool,companion=bool,stats=guardStats,mirror=guardStats,
        buffs=Array(Range(0,69),4),roll=Array(Range(0,65535),10)),
      dict(stats=guardStats,buffs=Array(Range(0,69),4),talents=abilities,clear=bool))
event("ChallengePrize",dict(options=challenge,commander=bool,level=integer,experience=stock,
        book=bool,wisdom=mastery,roll=Array(Range(0,65535),6)),
      dict(resource=Range(-1,6),count=amount,primary=Range(-1,3),experience=stock,spell=Range(0,4),
           artifact=Range(0,4),chance=stat,text=Text(104)))


# Game Enhancement Mod. A negative flag value defers to the launcher's profile.
gemFlags=Range(-1,511)
event("TravelShroud",dict(units=Array(creatureId,7),upgrade=creatureId,width=integer),
      dict(radius=Range(-1,255)))
event("PortalLink",dict(source=integer,target=integer,sameColor=bool,sameFloor=bool,
      distanceSquared=integer),dict(duration=Range(0,2000)))
event("GroupOrder",dict(options=gemFlags,command=Choice("wait defend"),begin=bool,opposing=bool,
      human=bool,controlled=bool,phase=bool,waited=bool,siege=bool,unit=creatureId),
      dict(order=Choice("cancel skip issue")))
event("EnhancementMenu",dict(options=gemFlags,page=Range(0,1),choice=Range(-1,7)),
      dict(title=Text(104),items=Array(Text(76),8),details=Array(Text(240),8),
           options=Range(0,511),page=Range(0,1),apply=bool))


event("CombatPortrait",dict(profession=integer,female=bool),dict(sprite=Text(15)))
event("ManaVortex",dict(activate=bool,present=bool,human=bool,owned=bool,available=bool,
      name=Text(40),mana=integer,maximum=integer),dict(action=Choice("normal block confirm"),
      mana=Range(0,32767),text=Text(232)))
stockItem=record("PreviewItem",label=Text(56),cost=stock)
event("ObjectPreview",dict(options=gemFlags,object=integer,subtype=integer,seen=bool,popup=bool,
      hero=bool,available=bool,quantity=integer,title=Text(96),items=Array(stockItem,7)),
      dict(text=Text(612),creature=creatureId,guards=bool))


guildSpell=Range(-1,69)
researchDeck=record("ResearchDeck",count=Range(0,70),cards=Array(guildSpell,70))
event("ResearchRules",dict(options=gemFlags,faction=integer,grail=bool),
      dict(enabled=bool,maximum=Range(0,5),help=Text(520)))
event("GuildPool",dict(faction=integer,library=bool,level=Range(1,5),town=integer,seed=integer,
      current=Array(guildSpell,6),eligible=Array(bool,70),prior=researchDeck),
      dict(deck=researchDeck))
event("GuildResearch",dict(level=Range(1,5),slot=Range(0,29),spell=guildSpell,permanent=bool,
      active=Range(-1,29),spent=bool,owned=bool,wallet=Array(integer,7),deck=researchDeck,
      choose=Range(-1,1),finish=bool),
      dict(open=bool,price=Array(stock,7),offers=Range(0,2),commit=bool,permanent=bool,
           spell=guildSpell,deck=researchDeck,hint=Text(104),notice=Text(332)))


townMenuItem=record("TownMenuItem",key=Text(56),title=Text(72),details=Text(208),parameters=Array(integer,3))
townContext=record("TownContext",town=integer,faction=integer,visiting=integer,garrison=integer,
     options=gemFlags,guild=bool)
event("TownMenu",dict(city=townContext),dict(count=Range(0,32),items=Array(townMenuItem,32)))
event("TownCommand",dict(city=townContext,key=Text(56),parameters=Array(integer,3)),
     dict(action=Choice("none workshop enchant timeMarket upgrade research settings"),notice=Text(384)))
upgradeOffer=record("UpgradeOffer",source=creatureId,target=creatureId,count=stock,price=Array(stock,7))
event("UpgradeSelection",dict(options=gemFlags,widget=integer,all=bool,units=Array(upgradeOffer,14),
      wallet=Array(integer,7)),dict(selected=Array(bool,14),focus=Range(-1,13),allowed=bool,
      missing=Range(-1,6),title=Text(108)))


event("PanelInfo",dict(kind=Choice("date route surrender"),name=Text(48),cost=integer,
       available=integer,hour=Range(0,23),minute=Range(0,59),second=Range(0,60),
       battery=Range(-1,100)),dict(message=Text(280)))
event("RankEffect",dict(creature=creatureId,rank=Range(0,10)),
       dict(melee=bool,cast=Choice("none sorrow curse"),chance=Range(0,100),after=bool))
event("StackWalk",dict(creature=creatureId,wide=bool,start=integer,goal=integer),
       dict(cancel=bool))


event("Festival",dict(month=Range(1,12),day=Range(1,31)),dict(offer=Text(320)))
event("FestivalMix",dict(seed=Range(1,2147483647)),dict(
      sources=Array(Range(0,8),126),undeadDragons=bool,disarm=creatureId,
      slow=creatureId,speed=Range(0,99),reverseDiscount=bool))
event("FestivalAction",dict(kind=Choice("arrow spell sacrifice portrait"),unit=creatureId,
      roll=Range(0,32767),pick=Range(0,32767),targets=Range(0,21)),
      dict(index=Range(-1,20),unit=creatureId,prank=bool,notice=Text(128)))


event("ArtifactWork",dict(slot=Range(0,82),items=Array(Range(-1,170),83),
      parts=Array(bool,171),product=Range(0,170),split=bool),
      dict(selected=Array(bool,83),complete=bool,packFirst=bool))
auraStrength=Array(Range(0,5),197)
event("ClassicRules",dict(generated=bool),dict(equipment=bool,limit=Range(0,74),oneNotice=bool,
      ownerCheck=bool,clearDefense=bool,shipCombat=bool,largeText=bool,
      warMachinePrice=Range(0,100),overflow=bool,speed=Range(0,2),solo=Range(0,4),
      commanderMelee=bool,foreignTown=bool,swapBounds=bool,skipTactics=bool,
      corruptQuantity=Range(0,4095),minimumQuantity=Range(0,4095),
      morale=auraStrength,enemyMorale=auraStrength,luck=auraStrength,enemyLuck=auraStrength))


event("ArtifactDetails",dict(options=gemFlags,bonuses=Array(integer,4),
      component=bool,assembled=bool),dict(skills=Text(176),list=bool))
event("TacticalSpell",dict(spell=Range(0,69),fire=Range(0,5),known=bool,valid=bool,
      mana=integer,cost=integer,roll=Range(0,1)),dict(berserk=bool))
event("DwellingGoal",dict(campaign=Text(260),scenario=integer),
      dict(kind=Range(-1,255),subtype=Range(-1,255),personal=bool))
event("KeymasterHint",dict(visited=bool),dict(text=Text(96)))
event("GuildRestoration",dict(faction=Range(0,8),generated=bool),dict(level=Range(0,5)))


def cpp_type(t):
    if isinstance(t, str):
        return t
    if isinstance(t, Text):
        return "char"
    return "int"


def luau_type(t, readonly, shared):
    if t is bool:
        return "boolean"
    if isinstance(t, Text):
        return "string"
    if isinstance(t, Choice):
        return " | ".join(json.dumps(s) for s in t.names.split())
    if isinstance(t, Range):
        return "number"
    if isinstance(t, Array):
        return "{ " + ("read " if readonly else "") + "[number]: " + luau_type(t.item, readonly, shared) + " }"
    return "Mutable" + t if not readonly and t in shared else t


def generate():
    header = ["// Generated by era/schema.py. VC6 and the VM must use the same schema.",
              "#ifndef ERA_EVENTS_H", "#define ERA_EVENTS_H", "#pragma pack(push, 4)",
              "namespace Era {"]
    # The editor's command list is shared with the host's dispatch switch.
    header.append("enum EditOperation { " + ", ".join(
        "Edit" + item[0].upper() + item[1:] for item in editCommand.names.split()) + " };")
    metadata = ["// Generated by era/schema.py."]
    sdk = ["--!strict", "-- Generated by era/schema.py. Indexed tables use zero-based game IDs."]
    def reachable(name):
        yield name
        for t in records[name].values():
            if isinstance(t, Array):
                t = t.item
            if isinstance(t, str):
                yield from reachable(t)

    # A nested record can be returned by one event and used as a snapshot
    # by another. Its mutability is determined by the direction of the call.
    inputs = {t for name, _ in events.values() for t in reachable(name)}
    outputs = {t for _, name in events.values() for t in reachable(name)}
    shared = inputs & outputs

    for name, fields in records.items():
        header.append("struct " + name + " {")
        metadata.append("static const Field fields" + name + "[] = {")
        for readonly in (True, False) if name in shared else (name in inputs,):
            sdk.append("\nexport type " + luau_type(name, readonly, shared) + " = {")
            for key, t in fields.items():
                sdk.append("    " + ("read " if readonly else "") + key + ": " +
                           luau_type(t, readonly, shared) + ",")
            sdk.append("}")
        for key, t in fields.items():
            count = 0
            if isinstance(t, Array):
                count = t.length
                t = t.item
            shape = f"[{count}]" if count else ""
            if isinstance(t, Text):
                shape += f"[{t.capacity}]"
            header.append(f"    {cpp_type(t)} {key}{shape};")
            low, high, names, nested, kind = 0, 0, "nullptr", "nullptr", "Number"
            if isinstance(t, Range):
                low, high = t.low, t.high
            elif isinstance(t, Text):
                kind, high = "String", t.capacity
            elif t is bool:
                kind = "Boolean"
            elif isinstance(t, Choice):
                kind, names = "Enum", json.dumps(t.names)
            elif t in records:
                kind, nested = "Record", "&type" + t
            else:
                raise ValueError(t)
            stride = t.capacity if isinstance(t, Text) else f"sizeof({cpp_type(t)})"
            metadata.append(f'    {{"{key}", offsetof({name}, {key}), {count}, {stride}, '
                            f'{kind}, {low}, {high}, {names}, {nested}}},')
        header.append("};")
        metadata.extend(["};", f"static const Type type{name} = describe<{name}>(fields{name});"])

    header.append("enum Event {")
    metadata.append("static const EventType events[] = {")
    sdk.append("\nexport type Handlers = {")
    methods = []
    for name, (view, result) in events.items():
        key = "on" + name
        header.append(f"    {key},")
        metadata.append(f'    {{"{key}", type{view}, type{result}}},')
        sdk.append(f"    {key}: ((event: {view}, result: {result}, setting: number) -> ())?,")
        methods.extend([f"inline bool emit(const {view}& e, {result}& r)",
                        f"{{ return dispatch({key}, &e, sizeof(e), &r, sizeof(r)); }}"])
    header.extend(["    eventCount", "};", "bool handles(Event);",
                   "bool dispatch(Event, const void*, unsigned, void*, unsigned);", *methods])
    metadata.append("};")
    sdk.extend(["}", "", "-- Disabled modules are absent. An enabled module may have setting zero.",
                "local profile: {[string]: number?} = {}", "return { profile = table.freeze(profile) }"])
    manifest = "\n".join(header + metadata + sdk).encode()
    version = hashlib.sha256(manifest).hexdigest()[:8]
    # Keep a readable compatibility marker in each binary for offline bundling.
    header.extend([f"const unsigned schemaId = 0x{version}u;",
                   f'const char schemaMarker[] = "H3ERA-SCHEMA:{int(version,16)}";', "}", "#pragma pack(pop)", "#endif"])
    return {f: "\n".join(lines) + "\n" for f, lines in
            (("era_events.h", header), ("era_fields.inc", metadata), ("api.luau", sdk))}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--sdk", action="store_true", help="refresh the SDK in scripts/")
    options = parser.parse_args()
    options.output.mkdir(parents=True, exist_ok=True)
    for file, text in generate().items():
        path = options.output / file
        if file == "api.luau" and options.sdk:
            path = Path(__file__).parent / "scripts" / file
        if not path.exists() or path.read_bytes() != text.encode():
            path.write_bytes(text.encode())
