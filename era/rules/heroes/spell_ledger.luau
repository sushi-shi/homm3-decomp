--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local spell = require("./hero_spells").id

type SpellRow = {
    level: number, schools: C.School, power: number,
    effect: {number}?, probability: {number}, value: {number},
}

local function row(level: number, schools: C.School, power: number,
    effect: {number}?, probability: {number}, value: {number}): SpellRow
    return {
        level = level, schools = schools, power = power,
        effect = effect, probability = probability, value = value,
    }
end

-- ReMagic, in spellbook order. A nil effect uses the common power curve.
-- School flags are Air 1, Fire 2, Water 4 and Earth 8. Guild probabilities
-- follow the nine towns. Effects and values run from untrained to Expert.
local sheet = table.freeze({
    row(1, C.school.water, 0, {40, 60, 80, 100}, {7, 7, 4, 2, 5, 2, 3, 5, 4}, {10, 10, 10, 10}), -- Summon Boat
    row(1, C.school.water, 0, {40, 60, 80, 100}, {7, 7, 4, 2, 5, 2, 3, 5, 4}, {1, 1, 1, 1}), -- Scuttle Boat
    row(2, C.school.air, 0, {1, 2, 3, 4}, {7, 5, 11, 5, 5, 4, 7, 6, 6}, {1, 1, 1, 1}), -- Visions
    row(1, C.school.earth, 0, {0, 0, 0, 0}, {4, 7, 4, 5, 9, 7, 5, 6, 5}, {1, 1, 1, 1}), -- View Earth
    row(2, C.school.air, 0, {0, 0, 0, 0}, {7, 5, 11, 5, 5, 4, 7, 6, 6}, {1, 1, 1, 1}), -- Disguise
    row(1, C.school.air, 0, {0, 0, 0, 0}, {5, 3, 8, 4, 3, 3, 5, 4, 4}, {1, 1, 1, 1}), -- View Air
    row(4, C.school.air, 0, {20, 40, 60, 80}, {10, 5, 14, 7, 6, 5, 0, 0, 8}, {10, 20, 30, 40}), -- Fly
    row(4, C.school.water, 0, {40, 60, 80, 100}, {12, 13, 7, 4, 8, 3, 0, 0, 8}, {5, 10, 15, 20}), -- Water Walk
    row(5, C.school.water, 0, {1, 2, 3, 4}, {0, 19, 10, 6, 11, 5, 0, 0, 12}, {15, 30, 45, 60}), -- Dimension Door
    row(5, C.school.earth, 0, {100, 80, 60, 40}, {0, 19, 13, 15, 27, 20, 0, 0, 13}, {5, 5, 60, 60}), -- Town Portal
    row(1, C.school.earth, 0, {0, 0, 0, 0}, {4, 7, 4, 5, 9, 7, 5, 6, 5}, {1, 1, 1, 1}), -- Quicksand
    row(1, C.school.fire, 10, {15, 30, 45, 60}, {2, 1, 2, 7, 2, 6, 5, 3, 5}, {10, 15, 20, 25}), -- Land Mine
    row(2, C.school.earth, 2, {4, 3, 3, 2}, {5, 9, 6, 7, 11, 10, 8, 8, 6}, {1, 1, 1, 1}), -- Force Field
    row(2, C.school.fire, 15, nil, {4, 2, 3, 10, 3, 9, 6, 4, 7}, {10, 15, 20, 25}), -- Fire Wall
    row(2, C.school.earth, 1, {1, 2, 3, 4}, {5, 9, 6, 7, 11, 10, 8, 8, 6}, {1, 1, 1, 1}), -- Earthquake
    row(1, C.school.all, 15, nil, {10, 10, 10, 10, 10, 10, 10, 10, 10}, {10, 15, 20, 25}), -- Magic Arrow
    row(2, C.school.water, 30, nil, {9, 9, 5, 3, 8, 2, 4, 7, 7}, {20, 25, 30, 35}), -- Ice Bolt
    row(3, C.school.air, 40, nil, {10, 6, 14, 7, 10, 5, 10, 7, 9}, {30, 35, 40, 45}), -- Lightning Bolt
    row(5, C.school.earth, 60, nil, {0, 19, 13, 15, 30, 20, 0, 0, 13}, {50, 55, 60, 65}), -- Implosion
    row(4, C.school.air, 45, nil, {10, 5, 14, 7, 6, 5, 0, 0, 8}, {40, 45, 50, 55}), -- Chain Lightning
    row(3, C.school.water, 20, nil, {12, 12, 7, 4, 8, 3, 5, 10, 9}, {30, 35, 40, 45}), -- Frost Ring
    row(3, C.school.fire, 20, nil, {4, 2, 5, 13, 4, 12, 9, 6, 9}, {30, 35, 40, 45}), -- Fireball
    row(4, C.school.fire, 30, nil, {4, 2, 4, 13, 4, 12, 0, 0, 10}, {40, 45, 50, 55}), -- Inferno
    row(4, C.school.earth, 30, nil, {11, 20, 12, 14, 23, 20, 0, 0, 12}, {40, 45, 50, 55}), -- Meteor Shower
    row(3, C.school.earth, 20, nil, {0, 0, 0, 0, 15, 0, 0, 0, 0}, {30, 35, 40, 45}), -- Death Ripple
    row(3, C.school.air, 20, nil, {10, 6, 14, 7, 0, 5, 10, 7, 9}, {30, 35, 40, 45}), -- Destroy Undead
    row(5, C.school.fire, 40, nil, {0, 3, 6, 19, 6, 18, 0, 0, 0}, {50, 55, 60, 65}), -- Armageddon
    row(1, C.school.earth, 0, {90, 80, 70, 70}, {4, 7, 4, 5, 9, 7, 5, 6, 5}, {5, 10, 15, 30}), -- Shield
    row(1, C.school.air, 0, {90, 80, 70, 70}, {5, 3, 8, 4, 3, 3, 5, 4, 4}, {5, 10, 15, 30}), -- Air Shield
    row(4, C.school.fire, 0, {15, 30, 45, 60}, {4, 2, 4, 13, 4, 12, 0, 0, 10}, {15, 30, 45, 60}), -- Fire Shield
    row(1, C.school.air, 0, {75, 50, 25, 25}, {5, 3, 8, 4, 3, 3, 5, 4, 4}, {5, 5, 5, 10}), -- Protection from Air
    row(1, C.school.fire, 0, {75, 50, 25, 25}, {2, 1, 2, 7, 2, 6, 5, 3, 5}, {5, 5, 5, 10}), -- Protection from Fire
    row(1, C.school.water, 0, {75, 50, 25, 25}, {7, 7, 4, 2, 5, 2, 3, 5, 4}, {5, 5, 5, 10}), -- Protection from Water
    row(1, C.school.earth, 0, {75, 50, 25, 25}, {4, 7, 4, 5, 9, 7, 5, 6, 5}, {5, 5, 5, 10}), -- Protection from Earth
    row(3, C.school.earth, 0, {3, 4, 5, 6}, {11, 20, 12, 14, 15, 20, 15, 16, 9}, {15, 20, 25, 30}), -- Anti-Magic
    row(2, C.school.water, 0, {0, 0, 0, 0}, {9, 9, 5, 3, 8, 2, 4, 7, 7}, {5, 10, 15, 30}), -- Dispel
    row(2, C.school.air, 0, {20, 40, 60, 80}, {8, 5, 11, 5, 5, 4, 7, 6, 6}, {5, 10, 15, 20}), -- Magic Mirror
    row(1, C.school.water, 15, {30, 60, 90, 90}, {7, 7, 4, 2, 5, 2, 3, 5, 4}, {5, 10, 15, 30}), -- Cure
    row(4, C.school.earth, 60, nil, {11, 20, 13, 14, 0, 20, 0, 0, 10}, {40, 50, 80, 90}), -- Resurrection
    row(4, C.school.earth, 60, nil, {0, 0, 0, 0, 23, 0, 0, 0, 0}, {60, 70, 80, 90}), -- Animate Dead
    row(2, C.school.fire, 1, {0, 3, 6, 9}, {4, 2, 4, 13, 4, 12, 0, 0, 10}, {1, 1, 1, 1}), -- Sacrifice
    row(2, C.school.water, 0, {0, 0, 1, 1}, {10, 9, 5, 3, 0, 2, 4, 7, 6}, {10, 15, 20, 40}), -- Bless
    row(2, C.school.fire, 0, {0, 0, 1, 1}, {0, 2, 3, 10, 3, 9, 6, 4, 6}, {10, 15, 20, 40}), -- Curse
    row(1, C.school.fire, 0, {2, 4, 6, 6}, {2, 1, 2, 7, 2, 6, 5, 3, 5}, {5, 10, 15, 30}), -- Bloodlust
    row(1, C.school.air, 0, {2, 4, 6, 6}, {5, 3, 8, 4, 3, 3, 5, 4, 4}, {5, 10, 15, 30}), -- Precision
    row(2, C.school.water, 0, {3, 6, 9, 9}, {9, 9, 5, 3, 8, 2, 4, 7, 6}, {10, 15, 20, 40}), -- Weakness
    row(2, C.school.earth, 0, {3, 6, 9, 9}, {5, 9, 6, 7, 11, 10, 8, 8, 6}, {10, 15, 20, 40}), -- Stone Skin
    row(4, C.school.air, 0, {8, 12, 16, 20}, {10, 5, 14, 7, 6, 5, 0, 0, 8}, {15, 30, 45, 60}), -- Disrupting Ray
    row(5, C.school.water, 0, {4, 5, 6, 6}, {0, 19, 10, 0, 0, 5, 0, 0, 12}, {25, 30, 35, 70}), -- Prayer
    row(1, C.school.water, 0, {1, 2, 3, 3}, {7, 7, 4, 2, 0, 2, 3, 5, 4}, {5, 10, 15, 30}), -- Mirth
    row(1, C.school.earth, 0, {1, 2, 3, 3}, {4, 7, 4, 5, 9, 7, 5, 6, 5}, {5, 10, 15, 30}), -- Sorrow
    row(1, C.school.air, 0, {1, 2, 3, 3}, {5, 3, 8, 4, 3, 3, 5, 4, 4}, {5, 10, 15, 30}), -- Fortune
    row(1, C.school.fire, 0, {1, 2, 3, 3}, {2, 1, 2, 7, 2, 6, 5, 3, 5}, {5, 10, 15, 30}), -- Misfortune
    row(3, C.school.air, 0, {1, 2, 3, 3}, {10, 6, 14, 7, 10, 5, 10, 7, 9}, {10, 20, 30, 60}), -- Haste
    row(3, C.school.earth, 0, {90, 80, 70, 70}, {11, 20, 12, 14, 14, 20, 15, 15, 9}, {10, 20, 30, 60}), -- Slow
    row(3, C.school.fire, 0, {20, 30, 40, 50}, {5, 2, 3, 10, 3, 9, 6, 4, 6}, {10, 15, 20, 25}), -- Slayer
    row(2, C.school.fire, 0, {50, 100, 150, 200}, {4, 2, 3, 10, 3, 9, 6, 4, 6}, {10, 15, 20, 25}), -- Frenzy
    row(5, C.school.air, 0, {1000, 1000, 1000, 1000}, {0, 0, 0, 0, 0, 0, 0, 0, 0}, {100, 100, 100, 100}), -- Titan's Lightning Bolt
    row(2, C.school.air, 0, {1, 2, 3, 3}, {8, 5, 11, 5, 5, 4, 7, 6, 6}, {10, 15, 20, 40}), -- Counterstrike
    row(5, C.school.fire, 0, {0, 0, 1, 2}, {0, 3, 6, 25, 6, 18, 0, 0, 26}, {40, 40, 55, 70}), -- Berserk
    row(5, C.school.air, 60, nil, {0, 9, 21, 10, 10, 7, 0, 0, 12}, {40, 50, 60, 70}), -- Hypnotize
    row(3, C.school.water, 0, {0, 0, 0, 0}, {12, 12, 7, 4, 8, 3, 5, 10, 9}, {10, 15, 20, 25}), -- Forgetfulness
    row(3, C.school.fire, 0, {75, 50, 25, 0}, {4, 2, 4, 13, 4, 12, 8, 6, 9}, {35, 40, 45, 50}), -- Blind
    row(3, C.school.water, 0, {0, 0, 0, 0}, {12, 12, 7, 4, 8, 3, 5, 10, 9}, {20, 20, 20, 20}), -- Teleport
    row(1, C.school.fire, 0, {0, 0, 0, 0}, {2, 1, 2, 7, 2, 6, 5, 3, 5}, {1, 1, 1, 1}), -- Remove Obstacle
    row(4, C.school.water, 0, {4, 5, 6, 7}, {12, 13, 7, 4, 8, 3, 0, 0, 8}, {22, 33, 44, 55}), -- Clone
    row(4, C.school.fire, 120, {240, 360, 480, 600}, {4, 2, 4, 13, 4, 12, 8, 6, 10}, {12, 24, 36, 48}), -- Summon: Fire Messenger
    row(5, C.school.earth, 150, {300, 450, 600, 750}, {5, 9, 6, 7, 11, 10, 8, 8, 7}, {15, 30, 45, 60}), -- Summon: Earth Messenger
    row(3, C.school.water, 90, {180, 270, 360, 450}, {12, 13, 7, 4, 8, 3, 0, 0, 8}, {9, 18, 27, 36}), -- Summon: Water Messenger
    row(2, C.school.air, 60, {120, 180, 240, 300}, {0, 9, 21, 10, 10, 7, 0, 0, 12}, {6, 12, 18, 24}), -- Summon: Air Messenger
    row(3, C.school.invalid, 0, {0, 0, 0, 0}, {12, 13, 12, 13, 12, 13, 12, 13, 13}, {1, 1, 1, 1}), -- Stone Gaze
    row(0, C.school.invalid, 0, {0, 0, 0, 0}, {12, 13, 12, 13, 12, 13, 12, 13, 13}, {1, 1, 1, 1}), -- Poison
    row(0, C.school.invalid, 0, {0, 0, 0, 0}, {12, 13, 12, 13, 12, 13, 12, 13, 13}, {1, 1, 1, 1}), -- Bind
    row(2, C.school.invalid, 0, {0, 0, 0, 0}, {12, 13, 12, 13, 12, 13, 12, 13, 13}, {1, 1, 1, 1}), -- Disease
    row(4, C.school.invalid, 0, {0, 0, 0, 0}, {12, 13, 12, 13, 12, 13, 12, 13, 13}, {1, 1, 1, 1}), -- Paralyze
    row(5, C.school.invalid, 0, {0, 0, 0, 0}, {12, 13, 12, 13, 12, 13, 12, 13, 13}, {1, 1, 1, 1}), -- Age
    row(0, C.school.invalid, 0, {0, 0, 0, 0}, {12, 13, 12, 13, 12, 13, 12, 13, 13}, {1, 1, 1, 1}), -- Death Cloud
    row(0, C.school.invalid, 0, {0, 0, 0, 0}, {12, 13, 12, 13, 12, 13, 12, 13, 13}, {1, 1, 1, 1}), -- Thunderbolt
    row(0, C.school.invalid, 0, {0, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1, 1, 1}, {1, 1, 1, 1}), -- Dispel Helpful Spells
    row(0, C.school.invalid, 0, {0, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1, 1, 1}, {1, 1, 1, 1}), -- Death Stare
    row(0, C.school.invalid, 0, {0, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1, 1, 1}, {1, 1, 1, 1}), -- Acid Breath
})

-- What an elemental spell calls in place of its elementals, and the orb that
-- strengthens it.
local messengers = table.freeze({
    [spell.summonFireElemental] = {creature = C.creature.fireMessenger, orb = C.item.orbOfTempestuousFire},
    [spell.summonEarthElemental] = {creature = C.creature.earthMessenger, orb = C.item.orbOfSilt},
    [spell.summonWaterElemental] = {creature = C.creature.waterMessenger, orb = C.item.orbOfDrivingRain},
    [spell.summonAirElemental] = {creature = C.creature.airMessenger, orb = C.item.orbOfTheFirmament},
})

local function define(_: E.Configuring, _r: E.ConfiguringResult)
    local game = W.game
    game.rules:readSpells("opt726.txt", false, #sheet - 1)
    for i, rule in ipairs(sheet) do
        local id = i - 1
        local one = if id <= spell.summonAirElemental then game:spell(id) else game:creatureSpell(id)
        if not one then continue end
        if id == spell.deathRipple then one.victims = C.recipient.living end
        if id >= spell.summonFireElemental and id <= spell.summonAirElemental then
            one:mixSummons(true)
            one.amountShown = false
        end
        one.level = rule.level
        one.schools = rule.schools
        one.force = rule.power
        local fixed = rule.effect
        for rank: C.Mastery = C.mastery.none, C.mastery.expert do
            local free = id > spell.summonAirElemental or id == spell.titansLightningBolt
            one:setMana(rank, if free then 0
                else G.measure("cost", one:mana(rank), {rank = rank, level = rule.level, low = 1, high = 1000}))
            one:setEffect(rank, if fixed then fixed[rank + 1] else G.measure("power", rule.power, {rank = rank}))
            one:setWorth(rank, rule.value[rank + 1])
        end
        for faction = C.faction.first, C.faction.last do one:setOdds(faction, rule.probability[faction + 1]) end
        if id == spell.landMine or id == spell.fireWall then one.damaging = true end
    end
end

-- Attack, Defense, Power and Knowledge by hero.
local presets: {[C.Hero]: {number}} = table.freeze({
    [C.hero.galdwyn] = {0, 0, 2, 3},
    [C.hero.loynis] = {0, 0, 1, 4},
    [C.hero.coronius] = {0, 0, 2, 3},
    [C.hero.rugard] = {0, 1, 2, 3},
    [C.hero.fafner] = {0, 1, 2, 3},
    [C.hero.astral] = {0, 0, 1, 4},
    [C.hero.solmyr] = {0, 0, 1, 4},
    [C.hero.rashka] = {0, 0, 1, 4},
    [C.hero.olema] = {1, 0, 2, 2},
    [C.hero.calid] = {0, 0, 2, 3},
    [C.hero.zydar] = {0, 1, 2, 2},
    [C.hero.xarfax] = {0, 0, 2, 3},
    [C.hero.straker] = {1, 0, 2, 3},
    [C.hero.vokial] = {1, 1, 2, 2},
    [C.hero.moandor] = {1, 0, 2, 3},
    [C.hero.septienna] = {0, 0, 2, 3},
    [C.hero.aislinn] = {0, 0, 1, 4},
    [C.hero.sandro] = {0, 0, 2, 3},
    [C.hero.thant] = {0, 0, 1, 4},
    [C.hero.alamar] = {0, 0, 1, 4},
    [C.hero.jeddite] = {0, 0, 1, 4},
    [C.hero.geon] = {0, 0, 2, 3},
    [C.hero.deemer] = {0, 0, 1, 4},
    [C.hero.dessa] = {0, 0, 2, 3},
    [C.hero.terek] = {1, 0, 1, 3},
    [C.hero.gundula] = {1, 0, 1, 3},
    [C.hero.voy] = {0, 0, 2, 3},
    [C.hero.xeron] = {0, 0, 2, 3},
})

-- Heroes who are not on the map yet get their skills as well.
local function startingMagic(_: E.MapRead, _r: E.MapReadResult)
    for id = C.hero.first, C.hero.last do
        local primary, hero = presets[id], W.game:hero(id)
        if not primary or not hero then continue end
        for stat = C.primary.attack, C.primary.knowledge do hero:setPrimary(stat, primary[stat + 1]) end
        hero.mana = primary[4] * 10
    end
end

return table.freeze({messengers = messengers, define = define, startingMagic = startingMagic})
