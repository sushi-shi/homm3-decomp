--!strict
-- ERA Scripts 763. Per-town independent draws on Mondays from month two.
local api = require("./api")

local function raid(e: api.Raid, r: api.RaidResult)
    if e.day <= 28 or e.day % 7 ~= 1 then return end
    local chance = if e.human then (e.difficulty + 1) * 5 else 10
    if e.roll >= chance * (if e.fort then 1 else 2) then return end
    r.invade = true
    r.days = 128
    r.resources.wood, r.resources.ore = 30, 30
    r.resources.mercury, r.resources.sulfur = 10, 10
    r.resources.crystal, r.resources.gems = 10, 10
    r.resources.gold = 30000
    r.experience = math.min(1000000, e.day * 250)
    r.spells, r.maxLevel, r.equipment = 4, 3, true
    r.weeks = (e.day + 1) // 7 + 1
    r.tier = math.min(6, r.weeks)
end

local function muster(e: api.RaiderArmy, r: api.RaiderArmyResult)
    for i = 0, e.tier do
        r.creatures[i] = if e.upgraded[i] then e.upgrades[i] else e.base[i]
        r.counts[i] = math.min(1000000, e.rolls[i] * (1 + e.growth[i] * e.weeks) // 32768)
    end
end
return { onRaid = raid, onRaiderArmy = muster }
