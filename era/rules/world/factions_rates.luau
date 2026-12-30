--!strict
local G = require("../api/game")
local C = require("../api/catalog")

local function add(amount: number): G.Term
    return {op = "add", n = amount}
end

-- A town's preferred rare resource, whose rank is yes, costs more than the
-- other three.
local function construction(q: G.Value): G.Term
    if q.resource == "gold" then return add(30000) end
    if q.resource == "wood" or q.resource == "ore" then return add(30) end
    return add(if q.rank > 0 :: C.Flag then 20 else 15)
end

-- The two grades of a neutral dwelling share growth. The third tier
-- takes its whole production curve from the matching Griffin dwelling.
local growth = table.freeze({[1] = 14, [2] = 7, [4] = 4, [5] = 3, [6] = 2, [7] = 1})
local function production(q: G.Value): G.Term
    return add(growth[q.rank] - q.base)
end

-- The rank that asks for the price of a creature: its grade.
export type Grade = number
local grade = table.freeze({basic = 1, upgraded = 2})

-- Level identifies the dwelling. Shared morning training uses the price of
-- the basic creature.
local function recruitment(q: G.Value): G.Term
    local upgraded = q.rank == 2 :: Grade
    local gold = if q.level == 1 then (if upgraded then 90 else 40)
        elseif q.level == 3 then (if upgraded then 300 else 250)
        else (if upgraded then 5000 else 3200)
    return add(gold - q.base)
end

-- With the two Rampart grades, upgrading costs gold and returning to
-- the first grade costs a crystal. Neither direction refunds resources.
local function dragon(q: G.Value): G.Term
    if q.resource == "crystal" then return add(6 - q.rank) end
    return add(12000 + 500 * (q.rank - 1))
end

-- Total gains at the start of the week, also used to restore a save.
-- Week three starts on day 15 and week four on day 22.
local function maturity(step: number): G.Rule
    local function total(q: G.Value): G.Term
        return add(step * math.clamp(q.rank - 2, 0, 2))
    end
    return {initial = nil, value = total}
end

-- Kalt receives less extra experience when Daily Learning also pays. Then
-- the rank is yes.
local function experience(q: G.Value): G.Term
    return add(if q.rank == 0 :: C.Flag then 225 else 150)
end

local function formula(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end

return table.freeze({
    grade = grade,
    construction = formula(construction), production = formula(production),
    recruitment = formula(recruitment),
    dragon = formula(dragon), experience = formula(experience),
    monarchHealth = maturity(20), monarchPrice = maturity(25),
})
