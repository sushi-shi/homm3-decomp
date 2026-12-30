--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")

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
    [0] = spell(1, 4, {8, 7, 6, 5}, 0, {40, 60, 80, 100}, {3, 5, 5, 5, 3, 5, 5, 3, 3}, {10, 10, 20, 20}), -- Summon Boat
    [1] = spell(1, 4, {8, 7, 6, 5}, 0, {40, 60, 80, 100}, {6, 4, 4, 4, 4, 4, 4, 4, 4}, {1, 1, 1, 1}), -- Scuttle Boat
    [2] = spell(2, 1, {16, 14, 12, 10}, 0, {1, 2, 3, 4}, {2, 2, 2, 4, 2, 2, 2, 2, 2}, {1, 1, 1, 1}), -- Visions
    [3] = spell(1, 8, {8, 7, 6, 5}, 0, {0, 0, 0, 0}, {3, 3, 3, 3, 3, 3, 3, 3, 3}, {1, 1, 1, 1}), -- View Earth
    [4] = spell(2, 4, {16, 14, 12, 10}, 0, {0, 0, 0, 0}, {2, 2, 2, 4, 2, 2, 2, 0, 2}, {1, 1, 1, 1}), -- Disguise
    [5] = spell(1, 1, {8, 7, 6, 5}, 0, {0, 0, 0, 0}, {3, 3, 3, 3, 3, 3, 3, 3, 3}, {1, 1, 1, 1}), -- View Air
    [6] = spell(5, 1, {32, 28, 24, 20}, 0, {20, 40, 60, 80}, {0, 16, 16, 16, 16, 12, 0, 0, 13}, {30, 30, 40, 50}), -- Fly
    [7] = spell(4, 4, {32, 28, 24, 20}, 0, {40, 60, 80, 100}, {10, 10, 10, 10, 10, 10, 0, 0, 10}, {15, 15, 20, 25}), -- Water Walk
    [8] = spell(5, 4, {40, 35, 30, 30}, 0, {1, 1, 1, 2}, {0, 20, 14, 16, 16, 16, 0, 0, 13}, {30, 30, 40, 50}), -- Dimension Door
    [9] = spell(5, 8, {35, 30, 30, 25}, 0, {0, 0, 0, 0}, {0, 10, 10, 10, 10, 10, 0, 0, 10}, {5, 5, 70, 70}), -- Town Portal
    [10] = spell(1, 8, {8, 6, 6, 6}, 0, {0, 0, 0, 0}, {4, 4, 6, 4, 4, 4, 6, 6, 4}, {1, 1, 1, 1}), -- Quicksand
    [11] = spell(1, 2, {12, 10, 10, 8}, 20, {25, 25, 50, 100}, {8, 8, 8, 6, 8, 12, 8, 2, 4}, {1, 1, 1, 1}), -- Land Mine
    [12] = spell(2, 8, {10, 10, 10, 12}, 0, {0, 0, 0, 0}, {4, 4, 8, 2, 8, 8, 4, 4, 8}, {1, 1, 1, 1}), -- Force Field
    [13] = spell(2, 2, {8, 6, 6, 8}, 20, {10, 10, 20, 50}, {4, 4, 4, 12, 4, 4, 4, 4, 8}, {1, 1, 1, 1}), -- Fire Wall
    [14] = spell(2, 8, {12, 10, 8, 8}, 1, {2, 2, 3, 4}, {4, 8, 4, 6, 4, 4, 4, 50, 4}, {1, 1, 1, 1}), -- Earthquake
    [15] = spell(1, 15, {6, 6, 6, 6}, 10, {10, 20, 30, 40}, {30, 30, 30, 30, 30, 30, 30, 30, 30}, {10, 10, 10, 10}), -- Magic Arrow
    [16] = spell(2, 4, {10, 8, 8, 8}, 20, {0, 40, 60, 80}, {50, 50, 6, 0, 6, 6, 4, 50, 25}, {20, 20, 20, 20}), -- Ice Bolt
    [17] = spell(3, 1, {13, 10, 10, 10}, 30, {0, 15, 30, 60}, {4, 4, 50, 20, 6, 50, 50, 4, 25}, {25, 25, 25, 25}), -- Lightning Bolt
    [18] = spell(5, 8, {30, 30, 30, 30}, 65, {30, 30, 60, 120}, {0, 16, 14, 16, 20, 12, 0, 0, 13}, {75, 75, 75, 75}), -- Implosion
    [19] = spell(4, 1, {25, 20, 20, 25}, 35, {0, 20, 30, 50}, {10, 10, 10, 10, 10, 10, 0, 0, 10}, {75, 75, 75, 75}), -- Chain Lightning
    [20] = spell(3, 4, {12, 9, 9, 9}, 20, {0, 25, 50, 100}, {16, 16, 16, 0, 12, 12, 12, 4, 12}, {12, 12, 12, 12}), -- Frost Ring
    [21] = spell(3, 2, {13, 10, 10, 11}, 20, {0, 30, 50, 80}, {8, 8, 8, 50, 12, 16, 12, 2, 12}, {15, 15, 15, 15}), -- Fireball
    [22] = spell(4, 2, {20, 18, 18, 20}, 30, {0, 20, 40, 80}, {5, 5, 5, 10, 5, 5, 0, 0, 10}, {20, 20, 20, 20}), -- Inferno
    [23] = spell(4, 8, {18, 14, 14, 14}, 30, {0, 25, 50, 100}, {10, 10, 10, 10, 10, 10, 0, 0, 10}, {37, 37, 37, 37}), -- Meteor Shower
    [24] = spell(3, 8, {20, 18, 18, 20}, 15, {0, 10, 20, 40}, {0, 0, 0, 0, 50, 0, 0, 0, 0}, {20, 20, 20, 20}), -- Death Ripple
    [25] = spell(3, 1, {20, 18, 18, 18}, 15, {0, 10, 20, 40}, {12, 8, 8, 2, 0, 4, 4, 2, 4}, {40, 40, 40, 40}), -- Destroy Undead
    [26] = spell(5, 2, {40, 35, 35, 35}, 30, {30, 30, 60, 120}, {0, 0, 0, 5, 5, 10, 0, 0, 0}, {100, 100, 100, 100}), -- Armageddon
    [27] = spell(2, 8, {9, 7, 7, 12}, 0, {85, 80, 70, 85}, {10, 3, 5, 3, 10, 5, 5, 5, 5}, {10, 10, 20, 20}), -- Shield
    [28] = spell(2, 1, {9, 7, 7, 12}, 0, {85, 80, 70, 85}, {4, 8, 8, 2, 4, 4, 8, 4, 4}, {20, 20, 50, 50}), -- Air Shield
    [29] = spell(4, 2, {14, 12, 12, 10}, 0, {15, 15, 20, 20}, {5, 5, 5, 5, 5, 5, 0, 0, 5}, {10, 10, 12, 15}), -- Fire Shield
    [30] = spell(1, 1, {8, 6, 6, 10}, 0, {75, 70, 65, 70}, {2, 2, 2, 4, 2, 2, 2, 2, 2}, {2, 2, 4, 4}), -- Protection from Air
    [31] = spell(1, 2, {8, 6, 6, 10}, 0, {75, 70, 65, 70}, {3, 3, 3, 3, 3, 3, 3, 3, 3}, {2, 2, 4, 4}), -- Protection from Fire
    [32] = spell(1, 4, {8, 6, 6, 10}, 0, {75, 70, 65, 70}, {3, 3, 3, 3, 3, 3, 3, 3, 3}, {2, 2, 4, 4}), -- Prot. from Water
    [33] = spell(1, 8, {8, 6, 6, 10}, 0, {75, 70, 65, 70}, {4, 4, 4, 2, 4, 4, 4, 0, 4}, {2, 2, 4, 4}), -- Prot. from Earth
    [34] = spell(3, 8, {15, 12, 12, 12}, 0, {3, 4, 5, 6}, {12, 8, 8, 4, 8, 8, 12, 10, 12}, {10, 10, 15, 20}), -- Anti-Magic
    [35] = spell(2, 1, {8, 6, 6, 12}, 0, {0, 0, 0, 0}, {10, 10, 10, 10, 10, 10, 10, 10, 10}, {3, 3, 3, 3}), -- Dispel
    [36] = spell(2, 1, {10, 10, 10, 10}, 0, {10, 20, 30, 40}, {0, 16, 14, 0, 0, 12, 0, 0, 13}, {12, 12, 18, 24}), -- Magic Mirror
    [37] = spell(1, 4, {8, 6, 6, 10}, 5, {10, 10, 20, 30}, {10, 10, 5, 5, 0, 5, 5, 10, 5}, {4, 4, 4, 4}), -- Cure
    [38] = spell(4, 8, {25, 20, 20, 20}, 50, {0, 40, 80, 160}, {10, 10, 10, 10, 10, 10, 0, 0, 5}, {50, 50, 60, 120}), -- Resurrection
    [39] = spell(4, 8, {20, 16, 16, 16}, 45, {0, 20, 40, 80}, {0, 0, 0, 0, 16, 0, 0, 0, 0}, {60, 60, 60, 120}), -- Animate Dead
    [40] = spell(4, 2, {30, 25, 25, 25}, 1, {3, 3, 6, 10}, {0, 0, 0, 20, 16, 12, 0, 0, 0}, {1, 1, 1, 1}), -- Sacrifice
    [41] = spell(2, 4, {8, 6, 6, 10}, 0, {0, 0, 1, 0}, {10, 5, 5, 0, 0, 3, 3, 5, 5}, {10, 10, 11, 11}), -- Bless
    [42] = spell(2, 2, {8, 6, 6, 10}, 0, {0, 0, 1, 0}, {0, 0, 3, 5, 10, 5, 0, 0, 0}, {10, 10, 11, 11}), -- Curse
    [43] = spell(1, 2, {8, 6, 6, 10}, 0, {2, 2, 4, 3}, {0, 0, 0, 10, 5, 5, 10, 5, 5}, {7, 7, 15, 15}), -- Bloodlust
    [44] = spell(1, 1, {8, 6, 6, 10}, 0, {2, 2, 4, 3}, {6, 6, 4, 8, 2, 6, 4, 4, 2}, {7, 7, 15, 15}), -- Precision
    [45] = spell(2, 4, {8, 6, 6, 10}, 0, {2, 2, 4, 3}, {2, 2, 2, 8, 4, 4, 4, 4, 4}, {7, 7, 15, 15}), -- Weakness
    [46] = spell(1, 8, {8, 6, 6, 10}, 0, {2, 2, 4, 3}, {5, 5, 10, 5, 10, 5, 10, 5, 5}, {7, 7, 15, 15}), -- Stone Skin
    [47] = spell(4, 1, {12, 10, 10, 10}, 0, {3, 3, 4, 4}, {6, 4, 6, 12, 4, 6, 6, 6, 8}, {7, 7, 15, 15}), -- Disrupting Ray
    [48] = spell(5, 4, {15, 12, 12, 24}, 0, {2, 3, 4, 3}, {10, 5, 5, 0, 0, 0, 0, 0, 5}, {8, 8, 16, 16}), -- Prayer
    [49] = spell(1, 4, {10, 8, 8, 10}, 0, {1, 1, 2, 2}, {4, 4, 4, 2, 4, 4, 12, 2, 4}, {1, 1, 2, 2}), -- Mirth
    [50] = spell(1, 8, {11, 8, 8, 11}, 0, {1, 1, 2, 2}, {5, 5, 5, 5, 5, 5, 0, 0, 5}, {1, 1, 2, 2}), -- Sorrow
    [51] = spell(1, 1, {9, 6, 6, 9}, 0, {1, 1, 2, 2}, {4, 6, 4, 4, 2, 2, 4, 4, 2}, {1, 1, 2, 2}), -- Fortune
    [52] = spell(1, 2, {8, 6, 6, 8}, 0, {1, 1, 2, 2}, {4, 4, 4, 6, 8, 4, 4, 2, 4}, {1, 1, 2, 2}), -- Misfortune
    [53] = spell(3, 1, {9, 8, 7, 12}, 0, {2, 2, 3, 2}, {5, 10, 5, 5, 5, 10, 5, 10, 10}, {5, 5, 10, 10}), -- Haste
    [54] = spell(3, 8, {9, 8, 7, 14}, 0, {80, 75, 70, 85}, {5, 10, 10, 10, 5, 5, 5, 5, 10}, {5, 5, 15, 15}), -- Slow
    [55] = spell(3, 2, {12, 10, 10, 10}, 0, {5, 6, 7, 8}, {5, 5, 5, 5, 5, 5, 0, 0, 5}, {1, 1, 1, 1}), -- Slayer
    [56] = spell(2, 2, {12, 12, 12, 12}, 0, {50, 100, 150, 200}, {5, 5, 5, 5, 5, 5, 0, 0, 5}, {10, 10, 20, 30}), -- Frenzy
    [57] = spell(5, 1, {0, 0, 0, 0}, 0, {500, 600, 800, 1000}, {0, 0, 0, 0, 0, 0, 0, 0, 0}, {75, 75, 75, 75}), -- Titan's Lightning Bolt
    [58] = spell(2, 1, {11, 10, 10, 16}, 0, {1, 1, 2, 1}, {5, 10, 5, 5, 5, 5, 0, 0, 5}, {20, 20, 30, 30}), -- Counterstrike
    [59] = spell(5, 2, {30, 30, 35, 40}, 0, {0, 0, 1, 2}, {5, 5, 5, 5, 10, 5, 0, 0, 5}, {60, 60, 60, 60}), -- Berserk
    [60] = spell(5, 1, {25, 30, 35, 40}, 150, {250, 500, 1000, 1500}, {4, 4, 8, 6, 0, 8, 4, 4, 12}, {25, 25, 50, 100}), -- Hypnotize
    [61] = spell(3, 4, {12, 10, 10, 20}, 0, {0, 0, 0, 0}, {8, 8, 4, 4, 4, 4, 4, 4, 8}, {1, 1, 1, 1}), -- Forgetfulness
    [62] = spell(3, 2, {20, 16, 16, 16}, 0, {75, 50, 25, 0}, {4, 6, 2, 12, 4, 4, 4, 6, 8}, {50, 50, 50, 50}), -- Blind
    [63] = spell(3, 4, {14, 13, 12, 12}, 0, {0, 0, 0, 0}, {8, 8, 8, 8, 8, 8, 8, 10, 8}, {20, 20, 20, 20}), -- Teleport
    [64] = spell(1, 2, {8, 7, 6, 3}, 0, {0, 0, 0, 0}, {4, 4, 6, 4, 4, 4, 4, 4, 4}, {1, 1, 1, 1}), -- Remove Obstacle
    [65] = spell(4, 4, {15, 15, 15, 15}, 0, {4, 5, 6, 7}, {5, 5, 10, 5, 5, 5, 0, 0, 10}, {20, 20, 40, 50}), -- Clone
    [66] = spell(4, 2, {15, 16, 18, 20}, 0, {1, 1, 2, 3}, {0, 0, 0, 16, 0, 12, 0, 0, 12}, {50, 50, 100, 150}), -- Fire Elemental
    [67] = spell(5, 8, {20, 22, 24, 25}, 0, {1, 1, 2, 3}, {0, 16, 14, 16, 16, 12, 0, 0, 12}, {50, 50, 100, 150}), -- Earth Elemental
    [68] = spell(3, 4, {14, 15, 16, 18}, 0, {1, 1, 2, 3}, {0, 16, 14, 0, 0, 12, 0, 0, 12}, {50, 50, 100, 150}), -- Water Elemental
    [69] = spell(2, 1, {12, 13, 15, 17}, 0, {1, 1, 2, 3}, {0, 0, 14, 0, 16, 0, 0, 0, 12}, {50, 50, 100, 150}), -- Air Elemental
}

local renew: {C.Spell} = table.freeze({28, 30, 44, 53, 58, 29, 31, 43, 55, 42, 52, 32, 41, 48, 49, 45, 27, 33, 46, 50, 54})
local greater: {C.Creature} = table.freeze({C.creature.energyElemental, C.creature.magmaElemental,
    C.creature.iceElemental, C.creature.stormElemental})

local function define(_: E.Configuring, _r: E.ConfiguringResult)
    local game, first = W.game, C.spell.summonFireElemental
    local replaced = G.enabled("remagic")
    game.rules:readRumours("randtvrn.txt")
    if not replaced then game.rules:readSpells("sptraits.txt", true, C.spell.summonAirElemental) end
    for id = 0, 80 do
        local one = if id <= C.spell.summonAirElemental then game:spell(id) else game:creatureSpell(id)
        if not one then continue end
        one.amountShown = false
        if table.find(renew, id) then one.renews = true end
        -- These combat rules also apply when another mod supplies the sheet.
        if id >= C.spell.quicksand then one.resistible = true end
        if one.ward == C.item.badgeOfCourage then one.ward = -1 end
        if id == C.spell.landMine then one.trap = 2 end
        if id >= first and id <= C.spell.summonAirElemental then one:mixSummons(false) end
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
        if id == C.spell.landMine or id == C.spell.fireWall then one.damaging = true end
    end
end

-- Each threshold is the total practice needed to reach the next rank.
-- Protections and summoning share their progress across all four schools.
local function trainingTrack(id: C.Spell): C.Spell
    if id >= 30 and id <= 33 then return 30 end
    if id >= 66 and id <= 69 then return 66 end
    return id
end

local milestones: {[C.Spell]: {C.Amount}} = {}
local function track(ids: {C.Spell}, goals: {C.Amount})
    for _, id in ipairs(ids) do
        milestones[id] = goals
    end
end

track({11, 13, 27, 28, 47}, {2, 6, 11, 17, 24, 32, 41, 50, 61, 73, 86, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300})
track({29}, {2, 7, 12, 17, 24, 32, 41, 50, 60, 70, 80, 90, 100})
track({30}, {2, 5, 9, 13, 17, 21, 25, 29, 34, 40, 50, 65, 80, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300})
track({37, 38, 39}, {2, 6, 11, 17, 23, 30, 35, 40, 45, 50, 55, 60, 65, 70, 80, 85, 90, 95, 100, 120, 140, 160, 180, 200})
track({41}, {20, 40, 90, 130, 170, 220, 300, 400, 500, 600, 700, 800, 1000})
track({42}, {20, 35, 60, 90, 120, 150, 200, 250, 300, 350, 400, 450, 500, 550})
track({43, 44, 45, 46}, {3, 7, 12, 17, 24, 32, 41, 50, 61, 73, 86, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300})
track({48}, {10, 35, 50, 70, 130, 180, 220, 290, 350, 450, 550, 650, 800, 1000})
track({49, 50, 51, 52}, {10, 30, 60, 100})
track({53}, {4, 13, 28, 40, 65, 85, 110, 150, 200, 250, 300, 350})
track({54}, {3, 8, 17, 26, 35, 45, 50, 60, 70, 80, 100, 120, 150, 160, 180, 200, 240, 260, 280, 300})
track({55, 56}, {2, 6, 11, 17, 24, 32, 41, 50, 60, 70, 80, 90, 100})
track({66}, {2, 6, 10, 15, 20, 26, 32, 38, 45, 52, 60, 70, 80, 90, 100, 110, 120, 130, 140, 160, 180, 200, 250})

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
