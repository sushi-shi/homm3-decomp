--!strict
local C = require("../api/catalog")
local G = require("../api/game")

local function value(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end

-- The first combat milestone is measured in defeated army strength.
-- Double it for each new rank. The other tracks count completed visits.
local function combatMilestone(q: G.Value): G.Term
    return {op = "add", n = q.base * (2 ^ (q.rank - 1) - 1)}
end

-- The sheet and live effects use the same award per earned rank.
local function perRank(q: G.Value): G.Term
    return {op = "scale", n = 10000 * q.rank}
end

-- Outlaw leaders and other successors share the same spell specialty.
local function specialty(q: G.Value): G.Term
    return {op = "baseRate", n = 500 * q.level}
end

local function bounty(q: G.Value): G.Term
    return {op = "add", n = math.min(2147483647, 750 * q.rank)}
end

-- A band receives a random number of recruits up to this limit per stack.
local function outlawRecruits(q: G.Value): G.Term
    return {op = "add", n = math.max(0, 5 - q.level)}
end

-- Difficulty raises the risk of a raid. A town without a fort is twice as exposed.
-- The level says whether it has one.
local function raidChance(q: G.Value): G.Term
    local walls = if q.level == C.flag.no then 2 else 1
    return {op = "scale", n = 10000 * (1 + q.rank) * walls}
end

-- Invaders gain experience by day and can muster up to one more week's
-- growth per dwelling for each week elapsed.
local function raiderExperience(q: G.Value): G.Term
    return {op = "add", n = 250 * math.min(4000, q.rank)}
end

local function muster(q: G.Value): G.Term
    return {op = "add", n = math.min(1000000, q.base * (q.rank - 1))}
end

-- Each instrument adds one effective rank of Scouting.
local function patrol(q: G.Value): G.Term
    return {op = "add", n = 4 * q.rank}
end

local function lesson(q: G.Value): G.Term
    return {op = "add", n = 300 * q.level}
end

-- A spy's rank is the number of successful operations. Better trained
-- troops withstand more raids. Recruits are easier to reach than defenders.
local function garrison(q: G.Value): G.Term
    return {op = "add", n = math.max(0, q.rank - 4) // q.level}
end

local function dwelling(q: G.Value): G.Term
    return {op = "add", n = math.max(0, q.rank - 3) // q.level}
end

-- A company's size depends on the campaign day and its creature tier.
local function company(q: G.Value): G.Term
    local strength = math.clamp(8 - q.level, 1, 7)
    return {op = "add", n = math.clamp(strength * strength * q.rank // 2, 1, 4095)}
end

-- Computers receive experience in lieu of the corresponding wave.
local function karma(points: number): G.Rule
    local function victory(q: G.Value): G.Term
        return {op = "add", n = math.min(2147483647, points * q.rank * q.rank)}
    end
    return value(victory)
end

return table.freeze({
    combatMilestone = value(combatMilestone), perRank = value(perRank),
    specialty = value(specialty), bounty = value(bounty), outlawRecruits = value(outlawRecruits),
    raidChance = value(raidChance), raiderExperience = value(raiderExperience), muster = value(muster),
    patrol = value(patrol), lesson = value(lesson), garrison = value(garrison), dwelling = value(dwelling),
    company = value(company), karma = karma(100), tougherKarma = karma(200),
})
