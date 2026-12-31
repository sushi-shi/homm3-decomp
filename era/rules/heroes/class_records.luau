--!strict
-- What the formulas of the advanced classes take about a hero, see
-- class_facts.luau. The lists count from 0.
local C = require("../api/catalog")
local Basics = require("./career_basics")

-- The class of an officer. The units tell its kind and the tens its grade: a
-- Fighter becomes a Dragonslayer or a Paladin, ten or twenty places later. An
-- Undead can become a Vampire as well, and every first class an Ancient.
-- Without a class an officer is a Recruit.
export type Role = number
local role = table.freeze({
    none = 0, fighter = 1, ranger = 2, defender = 3, caster = 4, supporter = 5, leader = 6, scout = 7, undead = 8,
    fireMage = 9, notUsed1 = 10,
    dragonslayer = 11, sniper = 12, retaliator = 13, archMage = 14, constructor = 15, king = 16, prospector = 17,
    lich = 18, vampire = 19, notUsed2 = 20,
    paladin = 21, marksman = 22, avenger = 23, warden = 24, arcanist = 25, general = 26, lancer = 27, necromant = 28,
    ancient = 29,
})

-- What a class makes of an officer. The first eight are percentages, the
-- last three are added as they are.
export type Trait = number
local trait = table.freeze({
    attack = 0, defense = 1, damage = 2, health = 3, speed = 4, spell = 5, passive = 6, aura = 7,
    flatSpeed = 8, resistance = 9, protection = 10,
})

-- The passive ability of a Commander, by its faction.
export type Passive = number
local passive = table.freeze({
    experience = 0, tentHealing = 1, mana = 2, charm = 3, skeletons = 4, gold = 5, ballista = 6, attackAndDefense = 7,
    weakenEnemies = 8,
})

-- The improvements of the war machines. The smith has the first twelve and
-- the enchanter the others, three for the Ballista, the Ammo Cart and the
-- First Aid Tent each and three for all of them.
export type Upgrade = number
local upgrade = table.freeze({
    artificialGlory = 0, additionalShot = 1, cripplingBlow = 2,
    supplyCart = 3, goblinSupport = 4, enhancedArrows = 5,
    improvedTent = 6, healCapacity = 7, treatment = 8,
    fortification = 9, maintainability = 10, versatility = 11,
    explodingArrow = 12, magicArrow = 13, spellTrigger = 14,
    boobyTrap = 15, replenishMana = 16, fireArrow = 17,
    herbalism = 18, overheal = 19, lifeAura = 20,
    shieldEnchantment = 21, magicResistance = 22, resistanceAura = 23,
    first = 0, last = 23,
})

-- How far an improvement has come. A hero can have one ultimate of each
-- workshop.
export type Grade = number
local grade = table.freeze({none = 0, first = 1, second = 2, ultimate = 3})

-- What a scout can learn, in percent.
export type Discovery = number
local discovery = table.freeze({
    spellStrength = 0, spellDamage = 1, spellCriticalChance = 2, spellCriticalDamage = 3,
    physicalCriticalChance = 4, physicalCriticalDamage = 5,
})

export type Career = {
    path: Basics.Path,
    level: C.Mastery, -- Master or Grandmaster, none without a path
    skills: {[C.Skill]: C.Mastery},
}

export type Adventurer = {
    hero: C.Hero, profession: C.Profession, level: number, human: boolean,
    specialty: C.Skill,      -- none for another kind
    spellSpecialty: C.Spell, -- none for another kind
    career: Career,
    worn: {[C.Item]: boolean},
    discoveries: {[Discovery]: number}, primary: {[C.Primary]: number}, points: {[Basics.Track]: number},
    commander: Role, kills: number,
    victories: {[Basics.Track]: number},
}

export type Levels = {[Upgrade]: Grade}
export type Engineering = {levels: Levels, maintained: number, resisted: number}

-- The class of a Commander with its eight traits in percent, attack, defense,
-- damage, health, speed, spell, passive and aura.
export type Officer = {
    path: Role, kills: number, maximum: number, master: boolean, level: number,
    magic: C.Mastery, faction: C.Faction, traits: {[Trait]: number}, constant: number, dwarf: number, golem: number,
    inherited: Role, -- the class an Ancient had before
    second: number,  -- further passive abilities as bits by town
    total: number, spell: C.Spell, hero: C.Hero, experienceLevel: number, reserve: boolean,
}

export type Foresight = {spell: C.Spell, power: number}
export type SpellPower = {mana: number, maximum: number, arrows: number, rings: number, foresight: Foresight}

return table.freeze({
    role = role, trait = trait, passive = passive, upgrade = upgrade, grade = grade, discovery = discovery,
})
