--!strict
local C = require("../api/catalog")
local spells = C.spell

-- The spells of the heroes stand in order: those of the map, then those of a
-- battle. The effects that only creatures cause come behind them.
local function adventure(id: C.Spell): boolean
    return id >= spells.firstAdventureSpell and id <= spells.lastAdventureSpell
end
-- What a hero can cast in a battle, Titan's Lightning Bolt included.
local function combat(id: C.Spell): boolean
    return id >= spells.firstCombatSpell and id <= spells.lastCombatSpell
end
local function ofHeroes(id: C.Spell): boolean
    return adventure(id) or combat(id)
end
-- From the gaze of a Medusa to the acid of a Rust Dragon.
local function ofCreatures(id: C.Spell): boolean
    return id >= spells.stoneGaze
end

-- From Magic Arrow to Clone. They work on troops, all but Remove Obstacle. Those
-- before them change the field or its walls, and those behind them call elementals.
local function atTroops(id: C.Spell): boolean
    return id >= spells.magicBolt and id <= spells.clone
end
-- They strike with damage as they are cast, from Magic Arrow to Armageddon.
-- Titan's Lightning Bolt belongs to an artifact and is none of them.
local function strike(id: C.Spell): boolean
    return id >= spells.magicBolt and id <= spells.firestorm
end
-- Three of these strike all over the field: Death Ripple, Destroy Undead and
-- Armageddon.
local function fieldWide(id: C.Spell): boolean
    return id >= spells.deathRipple and id <= spells.firestorm
end
local function lightning(id: C.Spell): boolean
    return id == spells.lightningBolt or id == spells.chainLightning or id == spells.titansLightningBolt
end
-- Protection from each of the four schools.
local function protection(id: C.Spell): boolean
    return id >= spells.protectionFromAir and id <= spells.protectionFromEarth
end
-- They call elementals.
local function elemental(id: C.Spell): boolean
    return id >= spells.summonFireElemental and id <= spells.summonAirElemental
end

return table.freeze({
    id = spells, adventure = adventure, combat = combat, ofHeroes = ofHeroes, ofCreatures = ofCreatures,
    atTroops = atTroops, strike = strike, fieldWide = fieldWide, lightning = lightning, protection = protection,
    elemental = elemental,
})
