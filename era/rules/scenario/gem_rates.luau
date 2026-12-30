--!strict
local C = require("../api/catalog")
local G = require("../api/game")

-- A draw pays a flat guild fee in gold. Each rare ingredient is
-- quoted separately at the selected scroll's level.
local function research(q: G.Value): G.Term
    return {op = "add", n = if q.resource == "gold" then 1000 else 2 * q.level}
end

-- The base is the number of cards still in this level's reserve.
local function draw(q: G.Value): G.Term
    return {op = "cap", n = if q.level == 5 then 1 else 2}
end

-- A promoted faction creature projects a stronger aura than a Dracolich.
local function aura(q: G.Value): G.Term
    return {op = "add", n = 1 + q.rank}
end

-- The caster's Fire Magic rank already accounts for magic terrain.
local function berserk(q: G.Value): G.Term
    return {op = "add", n = if q.rank >= C.mastery.advanced then 5000 else 0}
end

-- Curse and Sorrow gain five percentage points per experience rank.
local function curse(q: G.Value): G.Term
    return {op = "add", n = 500 * q.rank}
end

-- Chances in basis points for a stray shot, a spell sound and a weak Sacrifice.
local pranks = table.freeze({2500, 667, 1000})
local function prank(q: G.Value): G.Term
    return {op = "add", n = pranks[1 + q.rank]}
end

local function formula(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end

return table.freeze({
    research = formula(research), draw = formula(draw),
    aura = formula(aura), berserk = formula(berserk),
    curse = formula(curse), prank = formula(prank),
})
