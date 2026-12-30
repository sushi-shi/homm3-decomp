--!strict
local C = require("../api/catalog")
local G = require("../api/game")

-- Wider skill lists require more points for the same career grade.
local function progression(q: G.Value): G.Term
    return {op = "add", n = if q.rank == C.mastery.grandmaster then 14 else 10}
end

-- Extra points for heroes who chose easier careers.
local function allowance(q: G.Value): G.Term
    local points: C.Amount = 0
    for _, level in ipairs({20, 22, 25, 27, 30}) do
        if q.level >= level then points += 1 end
    end
    return {op = "add", n = points}
end

-- Gold above the cost of a first-level commander spell.
local prices: {C.Amount} = {0, 3000, 5000, 10000, 15000}
local function lessons(q: G.Value): G.Term
    return {op = "add", n = prices[q.level] or 0}
end

-- An Adventurer's complete set gains one grade every twenty victories.
local function recruits(q: G.Value): G.Term
    return {op = "scale", n = 300 + 100 * math.min(5, q.rank)}
end

-- Shared by actual casts, the hero's book and the boost quote.
local schoolPower: {C.Amount} = {2, 3, 4, 6, 8}
local function strength(q: G.Value): G.Term
    return {op = "add", n = schoolPower[q.rank] or 0}
end

local summonHealth: {C.Amount} = {100, 200, 300, 500, 750, 1000}
local function summoning(q: G.Value): G.Term
    return {op = "add", n = summonHealth[1 + q.rank] or 0}
end

-- Scholar improves the chance that practice counts toward an upgrade.
local function training(q: G.Value): G.Term?
    if q.rank :: C.Mastery == C.mastery.none then return nil end
    return {op = "add", n = 2500}
end

local rates: {[string]: G.Rule} = {
    progression = {initial = nil, value = progression},
    allowance = {initial = nil, value = allowance},
    lessons = {initial = nil, value = lessons},
    recruits = {initial = nil, value = recruits},
    strength = {initial = nil, value = strength},
    summoning = {initial = nil, value = summoning},
    training = {initial = nil, value = training},
}
return table.freeze(rates)
