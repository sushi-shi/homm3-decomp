--!strict
local G = require("../api/game")
local chance = require("./chance")

-- Each formula is attached to one declared quantity. The engine can name each source.
local function lesson(q: G.Value): G.Term?
    if not q.hero or q.hero.level < 2 then return nil end
    return {op = "add", n = 100 * (q.hero.level - 1)}
end

local function discount(q: G.Value): G.Term
    return {op = "baseRate", n = -500 * q.rank}
end

local function meditate(q: G.Value): G.Term?
    local h = q.hero
    if not h then return nil end
    return {op = "floor", n = h.maxMana * q.rank // 20}
end

local function replenish(q: G.Value): G.Term?
    local h = q.hero
    if not h then return nil end
    local points = (h.worn.charmOfMana or 0) + 2 * (h.worn.talismanOfMana or 0)
        + 3 * (h.worn.mysticOrbOfMana or 0)
    if points == 0 then return nil end
    -- The ordinary flat bonus is already in the base.
    return {op = "add", n = math.max(0, h.maxMana * 3 * points // 100 - points)}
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
    meditate = formula(meditate), replenish = formula(replenish),
    lesson = formula(lesson),
    bargain = formula(discount), resist = formula(discount), critical = formula(critical),
    ward = formula(ward), ghost = formula(spectral),
})
