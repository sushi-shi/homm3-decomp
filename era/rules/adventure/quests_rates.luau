--!strict
local G = require("../api/game")

-- Cost per regular at the small and large stakes.
local function wager(q: G.Value): G.Term
    return {op = "add", n = if q.rank >= 2 then 1000 else 100}
end

-- The chamber's rank grows each week. The second wave also scales
-- with the level of the hero who challenged the king.
local function treasury(q: G.Value): G.Term
    return {op = "add", n = 3000 * q.rank}
end

local function vitality(q: G.Value): G.Term
    return {op = "add", n = 200 * q.rank}
end

local function might(q: G.Value): G.Term
    local multiplier = if q.rank >= 4 then 3 elseif q.rank >= 3 then 2 else 1
    return {op = "add", n = 2 * q.rank * multiplier}
end

local function spirits(q: G.Value): G.Term
    return {op = "add", n = 6 * q.rank * math.max(1, q.level)}
end

-- One week's growth plus half that many again, even for rare creatures.
local function sacrifice(q: G.Value): G.Term
    return {op = "add", n = math.max(1, q.base // 2)}
end

local function comrades(q: G.Value): G.Term
    return {op = "add", n = 1 + q.base // 5}
end

-- A rogue contract costs less as the party gains favor.
local function contract(q: G.Value): G.Term?
    if q.rank >= 3 then return nil end
    return {op = "scale", n = if q.rank == 2 then 15000 else 20000}
end

local function formula(fn: (G.Value, nil) -> G.Term?): G.Rule
    return {initial = nil, value = fn}
end

return table.freeze({
    wager = formula(wager),
    treasury = formula(treasury), vitality = formula(vitality),
    might = formula(might), spirits = formula(spirits),
    sacrifice = formula(sacrifice), comrades = formula(comrades),
    contract = formula(contract),
})
