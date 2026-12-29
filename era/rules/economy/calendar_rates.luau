--!strict
local G = require("../api/game")

-- The Blood Dragon sets the exclusive limit for Sunday deliveries.
-- Unexpanded creature tables omit it.
local function duty(q: G.Value): G.Term
    return {op = "add", n = if q.base < 0 then 12000 - q.base else 0}
end

-- Attack, defense, both damage bounds, health and speed.
local function bonus(q: G.Value): G.Term
    return {op = "add", n = math.max(1, q.base // 3) - q.base}
end

-- Mines double their output. Creatures gain half their normal growth.
local function growth(q: G.Value): G.Term
    local n = if q.resource then q.base * 2 else math.max(1, q.base // 2)
    return {op = "add", n = n - q.base}
end

-- Map width controls the target number of bands or resource piles.
local function placements(q: G.Value): G.Term
    local scale = math.clamp((q.base - 1) // 36 * 2, 1, 12)
    return {op = "add", n = scale * (if q.resource then 4 else 2) - q.base}
end

-- Bands use boosted growth and completed weeks. Piles start at
-- three to six units, with gold measured in hundreds.
local function population(q: G.Value): G.Term
    local n = q.base
    if not q.resource then
        n = math.clamp(math.max(1, q.base // 2) * q.level, 1, 4095)
    elseif q.resource == "gold" then
        n = math.min(10, q.base * 5 // 3)
    elseif q.resource == "wood" or q.resource == "ore" then
        n = math.min(10, 2 * q.base)
    end
    return {op = "add", n = n - q.base}
end

-- Town wages use the whole stack's fighting value before rounding.
-- An offer too large to store cannot be accepted, even in an empty town.
local strengthPerGold = 50
local function wage(q: G.Value): G.Term
    local rate = if q.creature == "peasant" then 5 else 1
    local daily = (q.base * q.quantity * rate) // strengthPerGold
    return {op = "add", n = (if daily > 2147483647 then 0 else daily) - q.base}
end

-- A computer town automatically employs recruits above its population
-- cap. Difficulty sets its share, up to full pay at Impossible.
local function surplus(q: G.Value): G.Term
    local daily = (q.base * q.quantity) // strengthPerGold // math.max(1, 5 - q.rank)
    return {op = "add", n = math.min(2147483647, daily) - q.base}
end

local function formula(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end
return table.freeze({
    duty = formula(duty), bonus = formula(bonus), growth = formula(growth),
    placements = formula(placements), population = formula(population),
    wage = formula(wage), surplus = formula(surplus),
})
