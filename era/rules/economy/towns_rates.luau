--!strict
local G = require("../api/game")

-- One depth rank per map size, plus one for an underground level.
-- The seam lasts between this many working days and twice as many.
local function seam(q: G.Value): G.Term
    return {op = "add", n = 10 * q.rank}
end

-- Apply difficulty to a human conqueror's share before splitting the
-- former owner's resources. The poorest town weighs one hall unit.
local function spoils(q: G.Value): G.Term
    return {op = "scale", n = 10000 - 2000 * math.clamp(q.rank, 0, 4)}
end

local function leaders(q: G.Value): G.Term
    return {op = "add", n = 2 + q.rank}
end

-- Each neutral town and each difficulty step pays one starting grant.
local function treasury(q: G.Value): G.Term
    return {op = "scale", n = 10000 * q.rank}
end

-- The reserve costs one more bar (or one of each building material)
-- for each completed investment. Each bar also costs 1000 gold.
local function reserve(q: G.Value): G.Term
    return {op = "add", n = 5 + q.rank}
end

-- Begin with ordinary weekly output and subtract the smaller half.
-- A boost for the current week never enters the price or the grant.
local function production(q: G.Value): G.Term
    return {op = "add", n = -(q.base // 2)}
end

-- Wood, ore and gold piles convert at half size plus one bar.
local function foundBars(q: G.Value): G.Term
    local bars = q.base // 2 + 1
    return {op = "add", n = bars - q.base}
end

-- The first upgrade uses the creature's level. Advancing an already
-- upgraded dwelling costs twice the normal amount.
local function dwelling(q: G.Value): G.Term
    local bars = if q.level <= 3 then 1 elseif q.level <= 5 then 2 else 3
    return {op = "add", n = if q.rank > 0 then 2 * bars else bars}
end

local life: G.Rule = {initial = nil, value = seam}
local capture: G.Rule = {initial = nil, value = spoils}
local roster: G.Rule = {initial = nil, value = leaders}
local assets: G.Rule = {initial = nil, value = treasury}
local hall: G.Rule = {initial = nil, value = reserve}
local growth: G.Rule = {initial = nil, value = production}
local pile: G.Rule = {initial = nil, value = foundBars}
local upgrade: G.Rule = {initial = nil, value = dwelling}

return table.freeze({
    life = life, capture = capture, roster = roster, assets = assets,
    hall = hall, growth = growth, pile = pile, upgrade = upgrade,
})
