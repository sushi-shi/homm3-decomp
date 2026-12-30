--!strict
local C = require("../api/catalog")
local G = require("../api/game")

local function rank(q: G.Value): G.Term
    return {op = "add", n = q.rank}
end

-- Rough terrain starts at its full travel cost. Normal ground costs 100.
local function pathfinding(q: G.Value): G.Term
    return {op = "add", n = -q.rank * ((q.base - 100) // 3)}
end

local function march(q: G.Value): G.Term
    return {op = "floor", n = 5 + q.rank}
end

local function siege(q: G.Value): G.Term
    return {op = "baseRate", n = 1000 * q.rank}
end

-- One vitality rank per ring, two for the vial, five for the Elixir.
local function vitality(q: G.Value): G.Term
    return {op = "add", n = 5 * q.rank}
end

-- Specialists already count one rank higher for each healing tent.
local function healing(q: G.Value): G.Term
    return {op = "add", n = 25 * q.rank}
end

-- An upgraded machine uses the flat deployment allowance.
local function hospital(q: G.Value): G.Term
    return {op = "add", n = q.base * (q.level // 4)}
end

-- The roll contributes to the budget before First Aid and supply bonuses.
local function rescue(q: G.Value): G.Term
    return {op = "add", n = (q.base + q.level) * (1 + q.rank) - q.base}
end

local function raising(q: G.Value): G.Term
    return {op = "add", n = if q.rank >= 3 :: C.Mastery then 50 else 15 * q.rank}
end

-- Limit new skeletons only. Reduce marginal growth as the army expands.
local function allowance(q: G.Value): G.Term
    local count = q.base
    local headroom = math.max(0, 800 - count)
    local regular = math.clamp(count, 800, 15000) // 10
    local surplus = math.max(0, count - 15000) // 20
    return {op = "add", n = headroom + regular + surplus - count}
end

local function ward(q: G.Value): G.Term
    local percent = if q.rank == 0 :: C.Mastery then 80 elseif q.rank == 1 :: C.Mastery then 67 else 50
    return {op = "add", n = (q.base + 1) * percent // 100 - q.base}
end

-- Primary credit is stored in hundredths and spent in whole points.
local function study(q: G.Value): G.Term
    return {op = "add", n = if q.rank >= 3 :: C.Mastery then 100 else 25 * q.rank}
end

-- Scouting chances per committed step, in basis points.
local function finds(q: G.Value): G.Term
    return {op = "add", n = 50 * (1 + q.rank)}
end

local function reach(q: G.Value): G.Term
    return {op = "add", n = q.level // 5 + 2 + 2 * q.rank}
end

-- A common resource has a larger base yield than a rare one.
local function cargo(q: G.Value): G.Term
    local bulk = q.resource == "wood" or q.resource == "ore" or q.resource == "gold"
    local bonus = math.max(1, q.level // (if bulk then 4 else 6))
    return {op = "add", n = bonus + (if q.rank >= 3 :: C.Mastery then 1 else 0)}
end

local function formula(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end
return table.freeze({
    rank = formula(rank), pathfinding = formula(pathfinding), march = formula(march),
    siege = formula(siege), vitality = formula(vitality), healing = formula(healing),
    hospital = formula(hospital), rescue = formula(rescue), raising = formula(raising),
    allowance = formula(allowance), ward = formula(ward), study = formula(study),
    finds = formula(finds), reach = formula(reach), cargo = formula(cargo),
})
