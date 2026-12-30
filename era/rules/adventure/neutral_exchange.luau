--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local words = require("../api/text").neutral_exchange

-- One local recruit costs 4200 shares, divisible by all five stack sizes.
-- Remainders from different troop kinds count toward the same recruit.
local shares = 4200
local function rate(output: number, input: number): number
    return output * (shares // input)
end

local unit = C.creature
type Exchange = {read product: C.Creature, read prices: {[C.Creature]: number?}}
local exchanges: {[C.Dwelling]: Exchange?} = {
    [C.dwelling.halfling] = {product = unit.halfling, prices = {[unit.peasant] = rate(15, 25)}},
    [C.dwelling.rogue] = {product = unit.rogue, prices = {[unit.peasant] = rate(5, 25), [unit.halfling] = rate(5, 15)}},
    [C.dwelling.nomad] = {product = unit.nomad, prices = {[unit.rogue] = rate(4, 8), [unit.boar] = rate(6, 8)}},
    [C.dwelling.troll] = {product = unit.troll, prices = {[unit.boar] = rate(3, 8), [unit.nomad] = rate(3, 7)}},
    [C.dwelling.mummy] = {product = unit.mummy, prices = {
        [unit.peasant] = rate(3, 25), [unit.halfling] = rate(3, 15), [unit.rogue] = rate(4, 8),
    }},
    [C.dwelling.werewolf] = {product = unit.werewolf, prices = {
        [unit.peasant] = rate(3, 25), [unit.halfling] = rate(3, 15), [unit.rogue] = rate(4, 8),
    }},
}

local function troops(unit: C.Creature, count: number): string
    return tostring(count) .. " " .. G.name(if count == 1 then "unit" else "units", unit)
end

-- The exchange comes before the dwelling offers its recruits.
local function barter(e: E.Visiting, _: E.VisitingResult)
    local hero, dwelling = e.hero, e.object
    if not hero or not dwelling or dwelling.kind ~= C.object.creatureGenerator1 then return end
    local exchange = exchanges[dwelling.subtype]
    if not exchange then return end
    local total = 0
    local given: {W.Troop} = {}
    local offered: {string} = {}
    for _, troop in ipairs(hero.army.troops) do
        local price = exchange.prices[troop.creature]
        if not price or not troop.free then continue end
        total += troop.count * price
        table.insert(given, troop)
        table.insert(offered, troops(troop.creature, troop.count))
    end
    local count = total // shares
    if #given == 0 or count == 0 or count > 2147483647 then return end
    if e.human and not W.ui:ask(words.exchange({
        offered = table.concat(offered, "\n"), reward = troops(exchange.product, count),
    }), {C.picture.monster, exchange.product}) then return end
    -- The recruits take the first place that was given up, even in a full army.
    hero.army:set(given[1].slot, exchange.product, count)
    for i = 2, #given do given[i].count = 0 end
    W.ui:refresh()
end

return table.freeze({barter = barter})
