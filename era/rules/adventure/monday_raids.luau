--!strict
local E = require("../api/events")
local G = require("../api/game")
local Goods = require("./mission_goods")

local function invade(e: E.Raid, r: E.RaidResult)
    if e.day <= 28 or e.day % 7 ~= 1 then return end
    local scaled = e.human or e.neutral
    local chance = G.measure("chance", if scaled then 500 else 1000, {
        rank = if scaled then e.difficulty else 0,
        level = if e.fort then 1 else 0,
    })
    r.chance = math.min(99, chance // 100)
    if e.roll >= chance // 100 then return end

    r.invade = true
    r.days = 127
    Goods.supply(r.resources, 30, 10, 30000)
    r.experience = G.measure("reward", 0, {rank = e.day, high = 1000000})
    r.spells = 4
    r.maxLevel = 3
    r.equipment = true
    r.weeks = math.min(1000000, (e.day - 1) // 7 + 1)
    r.tier = math.min(6, r.weeks)
end

local function muster(e: E.RaiderArmy, r: E.RaiderArmyResult)
    for i = 0, e.tier do
        local elite = G.roll(0, 1) == 1
        r.creatures[i] = if elite then e.upgrades[i] else e.base[i]
        local growth = if elite then e.upgradeGrowth[i] else e.growth[i]
        local count = G.measure("growth", math.max(0, growth), {rank = e.weeks, high = 1000000})
        r.counts[i] = G.roll(0, count)
    end
    for i = 0, #r.counts - 1 do
        if r.counts[i] > 0 then return end
    end
    r.counts[0] = 1
end

return table.freeze({invade = invade, muster = muster})
