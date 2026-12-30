--!strict
local C = require("../api/catalog")
local G = require("../api/game")

-- The first level has the starting stats and costs nothing to revive.
-- Towns round up to the next whole hundred gold.
local function revival(q: G.Value): G.Term
    local promotions = q.level - 1
    local hundreds = (promotions * promotions + 1) // 2
    return {op = "add", n = hundreds * 100}
end

local function growth(points: number): G.Rule
    local function perLevel(q: G.Value): G.Term
        return {op = "add", n = points * (q.level - 1)}
    end
    return {initial = nil, value = perLevel}
end

-- A Henchman's base is the cost of one creature. The final price is
-- one fifth of that cost per level, rounded once for the whole fee.
local function recruitPrice(q: G.Value): G.Term
    local gold = math.min(2147483647, q.base * q.level // 5)
    return {op = "add", n = gold - q.base}
end

-- Enhanced Henchmen train in blocks of ten experience points. The rank tells
-- whether this is one.
local function training(q: G.Value): G.Term
    if q.rank :: C.Flag == C.flag.no then return {op = "scale", n = 800} end
    local points = (q.base * 3 // 10) * 10
    return {op = "add", n = points - q.base}
end

-- The scenario's share percentage applies after taking the whole root.
local function victory(q: G.Value): G.Term
    local points = math.floor(math.sqrt(q.base))
    return {op = "add", n = points - q.base}
end

local commanderRevival: G.Rule = {initial = nil, value = revival}
local henchmanRevival: G.Rule = {initial = nil, value = recruitPrice}
local threshold: G.Rule = {initial = nil, value = training}
local share: G.Rule = {initial = nil, value = victory}
return table.freeze({
    commanderRevival = commanderRevival, endurance = growth(20), damage = growth(4),
    henchmanRevival = henchmanRevival, threshold = threshold, share = share,
})
