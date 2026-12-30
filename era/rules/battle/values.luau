--!strict
local G = require("../api/game")
local chance = require("./chance")

-- Each formula is attached to one declared quantity. The engine can name each source.
local function discount(q: G.Value): G.Term
    return {op = "baseRate", n = -500 * q.rank}
end

local function critical(q: G.Value): G.Decision<G.Term>?
    local bonus: G.Term = {op = "baseRate", n = 5000}
    if q.base <= 0 then return nil end
    return chance(math.min(100, q.rank * 10), bonus, nil)
end

local function ward(_: G.Value): G.Term
    return {op = "scale", n = 5000}
end

local function spectral(_: G.Value): G.Decision<G.Term>?
    local block: G.Term = {op="cap",n=0}
    return chance(30,block,nil)
end

local function formula(fn: (G.Value, nil) -> G.Decision<G.Term>?): G.Rule
    return {initial = nil, value = fn}
end
return table.freeze({
    resist = formula(discount), critical = formula(critical),
    ward = formula(ward), ghost = formula(spectral),
})
