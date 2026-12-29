--!strict
local G = require("../api/game")

local function numeric(f: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = f}
end

-- Tenths of a full victim per Mighty Gorgon, by target tier. Combine the
-- entire stack before rounding so that even a fraction can finish a wound.
local tenths = table.freeze({36, 22, 11, 8, 6, 4, 2})
local function stare(q: G.Value): G.Term
    local damage = q.base * q.quantity * tenths[q.level] // 10
    return {op = "add", n = math.min(damage, 2147483647) - q.base}
end

-- A full Devil's health is the allowance for one lost body. Healing the
-- wounded survivor and paying the donor's remaining HP are native limits.
local function sacrifice(q: G.Value): G.Term
    return {op = "add", n = math.min(2147483647, (q.quantity - 1) * q.base)}
end

-- Each mirrored War Zealot contributes one percentage point.
local function intercept(q: G.Value): G.Term
    return {op = "add", n = 100 * math.min(100, q.quantity)}
end

-- Diplomacy and Luck lower the risk before the army's morale applies.
local function quarrel(q: G.Value): G.Term
    return {op = "add", n = -200 * q.rank - 100 * q.level}
end

local function ghosts(q: G.Value): G.Term
    local hundreds = q.base // 100
    return {op = "add", n = -hundreds * math.min(10, hundreds)}
end

local function regeneration(q: G.Value): G.Term
    return {op = "add", n = if q.creature == "chaosHydra" then 20 else 10}
end

local function influence(q: G.Value): G.Term
    return {op = "add", n = 2 * q.rank}
end

local function metamorph(q: G.Value): G.Term
    return {op = "add", n = 5 * q.rank}
end

return table.freeze({
    stare = numeric(stare),
    sacrifice = numeric(sacrifice),
    intercept = numeric(intercept),
    quarrel = numeric(quarrel),
    ghosts = numeric(ghosts),
    regeneration = numeric(regeneration),
    influence = numeric(influence),
    metamorph = numeric(metamorph),
})
