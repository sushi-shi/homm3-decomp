--!strict
local C = require("../api/catalog")
local G = require("../api/game")

-- A charged Arrow starts with one damage per unspent mana. The cast's
-- power level and the best learned school add to that same reserve.
local function arrow(q: G.Value): G.Term
    local school = math.max(0, q.rank - 1)
    return {op = "add", n = q.base * q.level // 2 + q.base * school}
end

-- ReMagic quotes each tier at all four mastery ranks when the book is built.
local function spellCost(q: G.Value): G.Term
    local cost = (8 - q.rank) * q.level
    return {op = "add", n = cost - q.base}
end

-- A spell's fixed mastery bonus is measured in multiples of its power factor.
local function spellPower(q: G.Value): G.Term
    return {op = "scale", n = 20000 * (1 + q.rank)}
end

-- The faces of the cards of prophecy. The higher ones give more, and an
-- inverted ace takes a point away.
export type Face = number
local face = table.freeze({invertedAce = 0, ace = 1, page = 2, knight = 3, queen = 4, king = 5})
local function suit(q: G.Value): G.Term
    return {op = "add", n = if q.rank :: Face == face.invertedAce then -1 else q.rank}
end

-- An inverted face divides the sacrificed points among three other stats.
local function share(q: G.Value): G.Term
    local each = (q.base + 2) // 3
    return {op = "add", n = each - q.base}
end

local function counter(q: G.Value): G.Term
    return {op = "add", n = 1000 * q.rank}
end

local function specialist(q: G.Value): G.Term
    return {op = "scale", n = 50 * q.level}
end

-- Compute the remaining mana first so fractional sealed points round up.
local function available(q: G.Value): G.Term
    return {op = "scale", n = 9000 - 1000 * math.min(C.mastery.expert, q.rank)}
end

local function disarm(q: G.Value): G.Term
    return {op = "add", n = q.rank}
end

local function formula(fn: (G.Value, nil) -> G.Term): G.Rule
    return {initial = nil, value = fn}
end

return table.freeze({
    arrow = formula(arrow),
    spellCost = formula(spellCost),
    spellPower = formula(spellPower),
    suit = formula(suit),
    share = formula(share),
    counter = formula(counter),
    specialist = formula(specialist),
    available = formula(available),
    disarm = formula(disarm),
})
