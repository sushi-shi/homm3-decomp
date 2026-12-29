--!strict
local G = require("../api/game")

-- The Pendant of Life follows creature tier, starting at one. Top-tier
-- living troops get a larger step than the triangular lower-tier curve.
local function vitality(q: G.Value): G.Term
    local tier = q.rank
    return {op = "add", n = if tier <= 5 then tier * (tier + 1) // 2 else (tier - 5) * 25}
end

-- The Orb recruits according to Wisdom rank, the Sphere according to
-- Defense. Only the rating belonging to the equipped source is supplied.
local function recruits(q: G.Value): G.Term
    return {op = "add", n = q.rank + q.level // 10}
end

-- The Ring limits the number of troops copied per stack. The Emblem
-- uses the same difficulty allowance in hundreds of gold per item.
local function allowance(q: G.Value): G.Term?
    if q.level == 0 then return nil end
    local limit = if q.level == 4 then 100 else 1000 // (2 ^ (q.level - 1))
    return {op = "cap", n = limit}
end

local life: G.Rule = {initial = nil, value = vitality}
local company: G.Rule = {initial = nil, value = recruits}
local limit: G.Rule = {initial = nil, value = allowance}
return table.freeze({life = life, company = company, limit = limit})
