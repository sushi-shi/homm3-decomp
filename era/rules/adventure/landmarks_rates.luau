--!strict
local G = require("../api/game")

-- Daily merchandise has a catalog price. Primary training starts free
-- and charges for each permanent point above the skill's minimum.
local function tuition(q: G.Value, markup: number): G.Term
    if q.base > 0 then return {op = "scale", n = markup} end
    return {op = "add", n = 500 * q.rank}
end

local function academy(q: G.Value): G.Term
    return tuition(q, 30000)
end

local function wizardry(q: G.Value): G.Term
    return tuition(q, 50000)
end

-- The first tier is available at level one. The map can unlock more
-- tiers for a young hero, and the offer never exceeds the town roster.
local function tier(q: G.Value): G.Term
    return {op = "add", n = q.level // 3}
end

-- Rank is the town tier, from one to seven, before the upgrade adjustment.
local function group(q: G.Value): G.Term
    return {op = "add", n = 19 - 2 * q.rank}
end

-- For a gold match the progression rank is the current adventure day.
-- The base is the random part of the purse, rolled once by the Palace.
local function jackpot(q: G.Value): G.Term
    return {op = "add", n = math.min(2147483647, 4000 + 100 * q.rank)}
end

local function formula(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end

return table.freeze({
    academy = formula(academy),
    wizardry = formula(wizardry),
    tier = formula(tier),
    group = formula(group),
    jackpot = formula(jackpot),
})
