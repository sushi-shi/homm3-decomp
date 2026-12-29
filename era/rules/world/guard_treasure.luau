--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Guard = require("./guard_helpers")

-- One difficulty measure prices both experience and the chance of extra
-- treasure. Alternative ranks and leader rates never stack.
local challenges = {
    {key = "neutral_growth", points = 6}, {key = "double_neutrals", points = 10},
    {key = "higher_tiers", points = 4}, {key = "guard_growth", points = 8},
    {key = "mixed_neutrals", points = 5}, {key = "relentless_bands", points = 3},
    {key = "hardened_guards", points = 12}, {key = "guard_enchantments", points = 7},
    {key = "guard_talents", points = 10}, {key = "guard_champions", points = 5},
}
local function challenge(): number
    local points = 10
    for _, setting in ipairs(challenges) do
        if G.enabled(setting.key) then points += setting.points end
    end
    points += if G.enabled("led_neutrals") then 10 elseif G.enabled("wandering_leaders") then 3 else 0
    points += if G.enabled("veteran_guards") then 20 elseif G.enabled("neutral_training") then 7 else 0
    return math.min(100, points)
end

local function experience(e: E.BattleResult, r: E.BattleResultResult)
    if e.stage ~= "experience" or e.simulated or e.side ~= 0 or e.winner < 0 or e.loser >= 0 or e.experience <= 0 then return end
    r.setExperience = true
    r.experience = G.measure("reward", e.experience, {level = challenge(), high = e.ceiling})
end

local function prize(e: E.ChallengePrize, r: E.ChallengePrizeResult)
    if G.feature() == "guard_champions" and G.enabled("guard_rewards") then return end
    if e.lost or (not e.commander and not G.enabled("guard_rewards")) then return end
    local chance = if e.commander then 0 else G.measure("chance", 0, {level = challenge()})
    if not e.commander and not Guard.drawChance(chance, 100) then return end

    local kind = G.roll(0, if e.commander then 4 elseif chance >= 7500 then 8 elseif chance >= 6000 then 7 else 6)
    local skill = if e.commander then 2 else 3
    r.resource = -1
    r.primary = -1
    if kind < skill then
        local base = 1 + e.level // (if e.commander then 5 else 8)
        r.resource = G.roll(0, 6)
        local amount = if r.resource == C.resource.gold then base * (if e.commander then 750 else 500) + G.roll(100, 1500)
            else base + G.roll(0, if e.commander then 4 else 2)
        r.count = math.clamp(amount, 0, 1000000)
    elseif kind == skill then
        r.primary = G.roll(0, 3)
    elseif kind == 7 and e.book then
        r.spell = true
    elseif kind == 8 then
        r.artifact = if G.roll(1, 3) == 1 then 4 else 2
    else
        local scale = if e.level >= 50 then 16 elseif e.level >= 40 then 4 elseif e.level >= 30 then 2 else 1
        local amount = if e.commander then 3000 + math.min(15000000, e.experience) * 3 // 100
            else math.min(15000000, e.level * 300 * scale)
        r.experience = math.clamp(amount, 0, 2147483647 - e.experience)
    end
    r.text = if e.commander then T.guard_champions.trophy({hero = e.name}) else T.guard_rewards.reward({hero = e.name})
end

return table.freeze({experience = experience, prize = prize})
