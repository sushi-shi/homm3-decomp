--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Spells = require("./hero_spells")
local S = C.spell
local air, fire, water, earth, all = C.school.air, C.school.fire, C.school.water, C.school.earth, C.school.all

-- Four entries run from untrained to Expert. Master and Grandmaster
-- use the Expert entry and grant extra abilities in combat.
export type Entry = {
    level: number, schools: C.School, costs: {C.Amount}, power: number, effect: {C.Amount}, probability: {C.Amount},
    value: {C.Amount},
}
local function spell(level: number, schools: C.School, costs: {C.Amount}, power: number,
    effect: {C.Amount}, probability: {C.Amount}, value: {C.Amount}): Entry
    return {
        level = level, schools = schools, costs = costs, power = power,
        effect = effect, probability = probability, value = value,
    }
end

-- Probabilities are in town order, from Castle to Conflux.
local spells: {[C.Spell]: Entry} = {
    [S.summonBoat :: C.Spell] = spell(1, water, {8, 7, 6, 5}, 0, {40, 60, 80, 100},
        {3, 5, 5, 5, 3, 5, 5, 3, 3}, {10, 10, 20, 20}), -- Summon Boat
    [S.skuttleBoat :: C.Spell] = spell(1, water, {8, 7, 6, 5}, 0, {40, 60, 80, 100},
        {6, 4, 4, 4, 4, 4, 4, 4, 4}, {1, 1, 1, 1}), -- Scuttle Boat
    [S.identify :: C.Spell] = spell(2, air, {16, 14, 12, 10}, 0, {1, 2, 3, 4},
        {2, 2, 2, 4, 2, 2, 2, 2, 2}, {1, 1, 1, 1}), -- Visions
    [S.viewEarth :: C.Spell] = spell(1, earth, {8, 7, 6, 5}, 0, {0, 0, 0, 0},
        {3, 3, 3, 3, 3, 3, 3, 3, 3}, {1, 1, 1, 1}), -- View Earth
    [S.disguise :: C.Spell] = spell(2, water, {16, 14, 12, 10}, 0, {0, 0, 0, 0},
        {2, 2, 2, 4, 2, 2, 2, 0, 2}, {1, 1, 1, 1}), -- Disguise
    [S.viewAir :: C.Spell] = spell(1, air, {8, 7, 6, 5}, 0, {0, 0, 0, 0},
        {3, 3, 3, 3, 3, 3, 3, 3, 3}, {1, 1, 1, 1}), -- View Air
    [S.flight :: C.Spell] = spell(5, air, {32, 28, 24, 20}, 0, {20, 40, 60, 80},
        {0, 16, 16, 16, 16, 12, 0, 0, 13}, {30, 30, 40, 50}), -- Fly
    [S.waterWalk :: C.Spell] = spell(4, water, {32, 28, 24, 20}, 0, {40, 60, 80, 100},
        {10, 10, 10, 10, 10, 10, 0, 0, 10}, {15, 15, 20, 25}), -- Water Walk
    [S.dimensionWalk :: C.Spell] = spell(5, water, {40, 35, 30, 30}, 0, {1, 1, 1, 2},
        {0, 20, 14, 16, 16, 16, 0, 0, 13}, {30, 30, 40, 50}), -- Dimension Door
    [S.portal :: C.Spell] = spell(5, earth, {35, 30, 30, 25}, 0, {0, 0, 0, 0},
        {0, 10, 10, 10, 10, 10, 0, 0, 10}, {5, 5, 70, 70}), -- Town Portal
    [S.quicksand :: C.Spell] = spell(1, earth, {8, 6, 6, 6}, 0, {0, 0, 0, 0},
        {4, 4, 6, 4, 4, 4, 6, 6, 4}, {1, 1, 1, 1}), -- Quicksand
    [S.landMine :: C.Spell] = spell(1, fire, {12, 10, 10, 8}, 20, {25, 25, 50, 100},
        {8, 8, 8, 6, 8, 12, 8, 2, 4}, {1, 1, 1, 1}), -- Land Mine
    [S.stoneWall :: C.Spell] = spell(2, earth, {10, 10, 10, 12}, 0, {0, 0, 0, 0},
        {4, 4, 8, 2, 8, 8, 4, 4, 8}, {1, 1, 1, 1}), -- Force Field
    [S.fireWall :: C.Spell] = spell(2, fire, {8, 6, 6, 8}, 20, {10, 10, 20, 50},
        {4, 4, 4, 12, 4, 4, 4, 4, 8}, {1, 1, 1, 1}), -- Fire Wall
    [S.earthquake :: C.Spell] = spell(2, earth, {12, 10, 8, 8}, 1, {2, 2, 3, 4},
        {4, 8, 4, 6, 4, 4, 4, 50, 4}, {1, 1, 1, 1}), -- Earthquake
    [S.magicBolt :: C.Spell] = spell(1, all, {6, 6, 6, 6}, 10, {10, 20, 30, 40},
        {30, 30, 30, 30, 30, 30, 30, 30, 30}, {10, 10, 10, 10}), -- Magic Arrow
    [S.iceRay :: C.Spell] = spell(2, water, {10, 8, 8, 8}, 20, {0, 40, 60, 80},
        {50, 50, 6, 0, 6, 6, 4, 50, 25}, {20, 20, 20, 20}), -- Ice Bolt
    [S.lightningBolt :: C.Spell] = spell(3, air, {13, 10, 10, 10}, 30, {0, 15, 30, 60},
        {4, 4, 50, 20, 6, 50, 50, 4, 25}, {25, 25, 25, 25}), -- Lightning Bolt
    [S.decay :: C.Spell] = spell(5, earth, {30, 30, 30, 30}, 65, {30, 30, 60, 120},
        {0, 16, 14, 16, 20, 12, 0, 0, 13}, {75, 75, 75, 75}), -- Implosion
    [S.chainLightning :: C.Spell] = spell(4, air, {25, 20, 20, 25}, 35, {0, 20, 30, 50},
        {10, 10, 10, 10, 10, 10, 0, 0, 10}, {75, 75, 75, 75}), -- Chain Lightning
    [S.frostRing :: C.Spell] = spell(3, water, {12, 9, 9, 9}, 20, {0, 25, 50, 100},
        {16, 16, 16, 0, 12, 12, 12, 4, 12}, {12, 12, 12, 12}), -- Frost Ring
    [S.spontaneousCombustion :: C.Spell] = spell(3, fire, {13, 10, 10, 11}, 20, {0, 30, 50, 80},
        {8, 8, 8, 50, 12, 16, 12, 2, 12}, {15, 15, 15, 15}), -- Fireball
    [S.fireblast :: C.Spell] = spell(4, fire, {20, 18, 18, 20}, 30, {0, 20, 40, 80},
        {5, 5, 5, 10, 5, 5, 0, 0, 10}, {20, 20, 20, 20}), -- Inferno
    [S.meteorShower :: C.Spell] = spell(4, earth, {18, 14, 14, 14}, 30, {0, 25, 50, 100},
        {10, 10, 10, 10, 10, 10, 0, 0, 10}, {37, 37, 37, 37}), -- Meteor Shower
    [S.deathRipple :: C.Spell] = spell(3, earth, {20, 18, 18, 20}, 15, {0, 10, 20, 40},
        {0, 0, 0, 0, 50, 0, 0, 0, 0}, {20, 20, 20, 20}), -- Death Ripple
    [S.sacredBreath :: C.Spell] = spell(3, air, {20, 18, 18, 18}, 15, {0, 10, 20, 40},
        {12, 8, 8, 2, 0, 4, 4, 2, 4}, {40, 40, 40, 40}), -- Destroy Undead
    [S.firestorm :: C.Spell] = spell(5, fire, {40, 35, 35, 35}, 30, {30, 30, 60, 120},
        {0, 0, 0, 5, 5, 10, 0, 0, 0}, {100, 100, 100, 100}), -- Armageddon
    [S.shield :: C.Spell] = spell(2, earth, {9, 7, 7, 12}, 0, {85, 80, 70, 85},
        {10, 3, 5, 3, 10, 5, 5, 5, 5}, {10, 10, 20, 20}), -- Shield
    [S.airShield :: C.Spell] = spell(2, air, {9, 7, 7, 12}, 0, {85, 80, 70, 85},
        {4, 8, 8, 2, 4, 4, 8, 4, 4}, {20, 20, 50, 50}), -- Air Shield
    [S.fireShield :: C.Spell] = spell(4, fire, {14, 12, 12, 10}, 0, {15, 15, 20, 20},
        {5, 5, 5, 5, 5, 5, 0, 0, 5}, {10, 10, 12, 15}), -- Fire Shield
    [S.protectionFromAir :: C.Spell] = spell(1, air, {8, 6, 6, 10}, 0, {75, 70, 65, 70},
        {2, 2, 2, 4, 2, 2, 2, 2, 2}, {2, 2, 4, 4}), -- Protection from Air
    [S.protectionFromFire :: C.Spell] = spell(1, fire, {8, 6, 6, 10}, 0, {75, 70, 65, 70},
        {3, 3, 3, 3, 3, 3, 3, 3, 3}, {2, 2, 4, 4}), -- Protection from Fire
    [S.protectionFromWater :: C.Spell] = spell(1, water, {8, 6, 6, 10}, 0, {75, 70, 65, 70},
        {3, 3, 3, 3, 3, 3, 3, 3, 3}, {2, 2, 4, 4}), -- Prot. from Water
    [S.protectionFromEarth :: C.Spell] = spell(1, earth, {8, 6, 6, 10}, 0, {75, 70, 65, 70},
        {4, 4, 4, 2, 4, 4, 4, 0, 4}, {2, 2, 4, 4}), -- Prot. from Earth
    [S.antiMagic :: C.Spell] = spell(3, earth, {15, 12, 12, 12}, 0, {3, 4, 5, 6},
        {12, 8, 8, 4, 8, 8, 12, 10, 12}, {10, 10, 15, 20}), -- Anti-Magic
    [S.dispel :: C.Spell] = spell(2, air, {8, 6, 6, 12}, 0, {0, 0, 0, 0},
        {10, 10, 10, 10, 10, 10, 10, 10, 10}, {3, 3, 3, 3}), -- Dispel
    [S.backlash :: C.Spell] = spell(2, air, {10, 10, 10, 10}, 0, {10, 20, 30, 40},
        {0, 16, 14, 0, 0, 12, 0, 0, 13}, {12, 12, 18, 24}), -- Magic Mirror
    [S.cure :: C.Spell] = spell(1, water, {8, 6, 6, 10}, 5, {10, 10, 20, 30},
        {10, 10, 5, 5, 0, 5, 5, 10, 5}, {4, 4, 4, 4}), -- Cure
    [S.resurrection :: C.Spell] = spell(4, earth, {25, 20, 20, 20}, 50, {0, 40, 80, 160},
        {10, 10, 10, 10, 10, 10, 0, 0, 5}, {50, 50, 60, 120}), -- Resurrection
    [S.animateDead :: C.Spell] = spell(4, earth, {20, 16, 16, 16}, 45, {0, 20, 40, 80},
        {0, 0, 0, 0, 16, 0, 0, 0, 0}, {60, 60, 60, 120}), -- Animate Dead
    [S.sacrifice :: C.Spell] = spell(4, fire, {30, 25, 25, 25}, 1, {3, 3, 6, 10},
        {0, 0, 0, 20, 16, 12, 0, 0, 0}, {1, 1, 1, 1}), -- Sacrifice
    [S.bless :: C.Spell] = spell(2, water, {8, 6, 6, 10}, 0, {0, 0, 1, 0},
        {10, 5, 5, 0, 0, 3, 3, 5, 5}, {10, 10, 11, 11}), -- Bless
    [S.curse :: C.Spell] = spell(2, fire, {8, 6, 6, 10}, 0, {0, 0, 1, 0},
        {0, 0, 3, 5, 10, 5, 0, 0, 0}, {10, 10, 11, 11}), -- Curse
    [S.bloodLust :: C.Spell] = spell(1, fire, {8, 6, 6, 10}, 0, {2, 2, 4, 3},
        {0, 0, 0, 10, 5, 5, 10, 5, 5}, {7, 7, 15, 15}), -- Bloodlust
    [S.precision :: C.Spell] = spell(1, air, {8, 6, 6, 10}, 0, {2, 2, 4, 3},
        {6, 6, 4, 8, 2, 6, 4, 4, 2}, {7, 7, 15, 15}), -- Precision
    [S.weakness :: C.Spell] = spell(2, water, {8, 6, 6, 10}, 0, {2, 2, 4, 3},
        {2, 2, 2, 8, 4, 4, 4, 4, 4}, {7, 7, 15, 15}), -- Weakness
    [S.toughSkin :: C.Spell] = spell(1, earth, {8, 6, 6, 10}, 0, {2, 2, 4, 3},
        {5, 5, 10, 5, 10, 5, 10, 5, 5}, {7, 7, 15, 15}), -- Stone Skin
    [S.disruptiveRay :: C.Spell] = spell(4, air, {12, 10, 10, 10}, 0, {3, 3, 4, 4},
        {6, 4, 6, 12, 4, 6, 6, 6, 8}, {7, 7, 15, 15}), -- Disrupting Ray
    [S.prayer :: C.Spell] = spell(5, water, {15, 12, 12, 24}, 0, {2, 3, 4, 3},
        {10, 5, 5, 0, 0, 0, 0, 0, 5}, {8, 8, 16, 16}), -- Prayer
    [S.mirth :: C.Spell] = spell(1, water, {10, 8, 8, 10}, 0, {1, 1, 2, 2},
        {4, 4, 4, 2, 4, 4, 12, 2, 4}, {1, 1, 2, 2}), -- Mirth
    [S.sorrow :: C.Spell] = spell(1, earth, {11, 8, 8, 11}, 0, {1, 1, 2, 2},
        {5, 5, 5, 5, 5, 5, 0, 0, 5}, {1, 1, 2, 2}), -- Sorrow
    [S.fortune :: C.Spell] = spell(1, air, {9, 6, 6, 9}, 0, {1, 1, 2, 2},
        {4, 6, 4, 4, 2, 2, 4, 4, 2}, {1, 1, 2, 2}), -- Fortune
    [S.misfortune :: C.Spell] = spell(1, fire, {8, 6, 6, 8}, 0, {1, 1, 2, 2},
        {4, 4, 4, 6, 8, 4, 4, 2, 4}, {1, 1, 2, 2}), -- Misfortune
    [S.tailWind :: C.Spell] = spell(3, air, {9, 8, 7, 12}, 0, {2, 2, 3, 2},
        {5, 10, 5, 5, 5, 10, 5, 10, 10}, {5, 5, 10, 10}), -- Haste
    [S.muckAndMire :: C.Spell] = spell(3, earth, {9, 8, 7, 14}, 0, {80, 75, 70, 85},
        {5, 10, 10, 10, 5, 5, 5, 5, 10}, {5, 5, 15, 15}), -- Slow
    [S.slayer :: C.Spell] = spell(3, fire, {12, 10, 10, 10}, 0, {5, 6, 7, 8},
        {5, 5, 5, 5, 5, 5, 0, 0, 5}, {1, 1, 1, 1}), -- Slayer
    [S.frenzy :: C.Spell] = spell(2, fire, {12, 12, 12, 12}, 0, {50, 100, 150, 200},
        {5, 5, 5, 5, 5, 5, 0, 0, 5}, {10, 10, 20, 30}), -- Frenzy
    [S.titansLightningBolt :: C.Spell] = spell(5, air, {0, 0, 0, 0}, 0, {500, 600, 800, 1000},
        {0, 0, 0, 0, 0, 0, 0, 0, 0}, {75, 75, 75, 75}), -- Titan's Lightning Bolt
    [S.counterstroke :: C.Spell] = spell(2, air, {11, 10, 10, 16}, 0, {1, 1, 2, 1},
        {5, 10, 5, 5, 5, 5, 0, 0, 5}, {20, 20, 30, 30}), -- Counterstrike
    [S.berserk :: C.Spell] = spell(5, fire, {30, 30, 35, 40}, 0, {0, 0, 1, 2},
        {5, 5, 5, 5, 10, 5, 0, 0, 5}, {60, 60, 60, 60}), -- Berserk
    [S.hypnotize :: C.Spell] = spell(5, air, {25, 30, 35, 40}, 150, {250, 500, 1000, 1500},
        {4, 4, 8, 6, 0, 8, 4, 4, 12}, {25, 25, 50, 100}), -- Hypnotize
    [S.forgetfulness :: C.Spell] = spell(3, water, {12, 10, 10, 20}, 0, {0, 0, 0, 0},
        {8, 8, 4, 4, 4, 4, 4, 4, 8}, {1, 1, 1, 1}), -- Forgetfulness
    [S.blind :: C.Spell] = spell(3, fire, {20, 16, 16, 16}, 0, {75, 50, 25, 0},
        {4, 6, 2, 12, 4, 4, 4, 6, 8}, {50, 50, 50, 50}), -- Blind
    [S.teleport :: C.Spell] = spell(3, water, {14, 13, 12, 12}, 0, {0, 0, 0, 0},
        {8, 8, 8, 8, 8, 8, 8, 10, 8}, {20, 20, 20, 20}), -- Teleport
    [S.removeObstacle :: C.Spell] = spell(1, fire, {8, 7, 6, 3}, 0, {0, 0, 0, 0},
        {4, 4, 6, 4, 4, 4, 4, 4, 4}, {1, 1, 1, 1}), -- Remove Obstacle
    [S.clone :: C.Spell] = spell(4, water, {15, 15, 15, 15}, 0, {4, 5, 6, 7},
        {5, 5, 10, 5, 5, 5, 0, 0, 10}, {20, 20, 40, 50}), -- Clone
    [S.summonFireElemental :: C.Spell] = spell(4, fire, {15, 16, 18, 20}, 0, {1, 1, 2, 3},
        {0, 0, 0, 16, 0, 12, 0, 0, 12}, {50, 50, 100, 150}), -- Fire Elemental
    [S.summonEarthElemental :: C.Spell] = spell(5, earth, {20, 22, 24, 25}, 0, {1, 1, 2, 3},
        {0, 16, 14, 16, 16, 12, 0, 0, 12}, {50, 50, 100, 150}), -- Earth Elemental
    [S.summonWaterElemental :: C.Spell] = spell(3, water, {14, 15, 16, 18}, 0, {1, 1, 2, 3},
        {0, 16, 14, 0, 0, 12, 0, 0, 12}, {50, 50, 100, 150}), -- Water Elemental
    [S.summonAirElemental :: C.Spell] = spell(2, air, {12, 13, 15, 17}, 0, {1, 1, 2, 3},
        {0, 0, 14, 0, 16, 0, 0, 0, 12}, {50, 50, 100, 150}), -- Air Elemental
}

local renew: {C.Spell} = table.freeze({
    S.airShield, S.protectionFromAir, S.precision, S.tailWind, S.counterstroke, S.fireShield, S.protectionFromFire,
    S.bloodLust, S.slayer, S.curse, S.misfortune, S.protectionFromWater, S.bless, S.prayer, S.mirth, S.weakness,
    S.shield, S.protectionFromEarth, S.toughSkin, S.sorrow, S.muckAndMire
})
-- The upgraded elementals that a spell can call.
local greater: {[C.Spell]: C.Creature} = table.freeze({
    [S.summonFireElemental] = C.creature.energyElemental, [S.summonEarthElemental] = C.creature.magmaElemental,
    [S.summonWaterElemental] = C.creature.iceElemental, [S.summonAirElemental] = C.creature.stormElemental,
})

local function define(_: E.Configuring, _r: E.ConfiguringResult)
    local game = W.game
    local replaced = G.enabled("remagic")
    game.rules:readRumours("randtvrn.txt")
    if not replaced then game.rules:readSpells("sptraits.txt", true, S.lastCombatSpell) end
    for id = 0, S.last do
        local one = game:spell(id) or game:creatureSpell(id)
        if not one then continue end
        one.amountShown = false
        if table.find(renew, id) then one.renews = true end
        -- These combat rules also apply when another mod supplies the sheet.
        if not Spells.adventure(id) then one.resistible = true end
        if one.ward == C.item.badgeOfCourage then one.ward = C.item.none end
        if id == S.landMine then one.trap = C.trap.hostile end
        if Spells.elemental(id) then one:mixSummons(false) end
        local entry = spells[id]
        if replaced or not entry then continue end
        one.level = entry.level
        one.schools = entry.schools
        one.force = entry.power
        for rank = 0, 3 do
            one:setMana(rank, entry.costs[rank + 1])
            one:setEffect(rank, entry.effect[rank + 1])
            one:setWorth(rank, entry.value[rank + 1])
        end
        for faction = 0, 8 do one:setOdds(faction, entry.probability[faction + 1]) end
        if id == S.landMine or id == S.fireWall then one.damaging = true end
    end
end

-- Each threshold is the total practice needed to reach the next rank.
-- Protections and summoning share their progress across all four schools.
local function trainingTrack(id: C.Spell): C.Spell
    if Spells.protection(id) then return S.protectionFromAir end
    if Spells.elemental(id) then return S.summonFireElemental end
    return id
end

local milestones: {[C.Spell]: {C.Amount}} = {}
local function track(ids: {C.Spell}, goals: {C.Amount})
    for _, id in ipairs(ids) do
        milestones[id] = goals
    end
end

track({S.landMine, S.fireWall, S.shield, S.airShield, S.disruptiveRay},
    {2, 6, 11, 17, 24, 32, 41, 50, 61, 73, 86, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300})
track({S.fireShield}, {2, 7, 12, 17, 24, 32, 41, 50, 60, 70, 80, 90, 100})
track({S.protectionFromAir},
    {2, 5, 9, 13, 17, 21, 25, 29, 34, 40, 50, 65, 80, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300})
track({S.cure, S.resurrection, S.animateDead},
    {2, 6, 11, 17, 23, 30, 35, 40, 45, 50, 55, 60, 65, 70, 80, 85, 90, 95, 100, 120, 140, 160, 180, 200})
track({S.bless}, {20, 40, 90, 130, 170, 220, 300, 400, 500, 600, 700, 800, 1000})
track({S.curse}, {20, 35, 60, 90, 120, 150, 200, 250, 300, 350, 400, 450, 500, 550})
track({S.bloodLust, S.precision, S.weakness, S.toughSkin},
    {3, 7, 12, 17, 24, 32, 41, 50, 61, 73, 86, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300})
track({S.prayer}, {10, 35, 50, 70, 130, 180, 220, 290, 350, 450, 550, 650, 800, 1000})
track({S.mirth, S.sorrow, S.fortune, S.misfortune}, {10, 30, 60, 100})
track({S.tailWind}, {4, 13, 28, 40, 65, 85, 110, 150, 200, 250, 300, 350})
track({S.muckAndMire}, {3, 8, 17, 26, 35, 45, 50, 60, 70, 80, 100, 120, 150, 160, 180, 200, 240, 260, 280, 300})
track({S.slayer, S.frenzy}, {2, 6, 11, 17, 24, 32, 41, 50, 60, 70, 80, 90, 100})
track({S.summonFireElemental},
    {2, 6, 10, 15, 20, 26, 32, 38, 45, 52, 60, 70, 80, 90, 100, 110, 120, 130, 140, 160, 180, 200, 250})

local function target(id: C.Spell, level: number): C.Amount
    local goals = milestones[trainingTrack(id)]
    if not goals then return 0 end
    return goals[level + 1] or 0
end

return table.freeze({
    spells = spells,
    renew = renew,
    define = define,
    greater = greater,
    trainingTrack = trainingTrack,
    target = target,
})
