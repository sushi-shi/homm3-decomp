--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Site = require("./site_codes")
local A = require("./site_offers")

local function release(e: E.Divest, r: E.DivestResult)
    -- The host reserves room in the guard army before asking.
    for i = 0, #r.stock - 1 do
        if r.stock[i] < 0 or (r.stock[i] > 0 and e.creatures[i] < 0) then return end
    end
    r.prompt = T.divest_dwellings.release()
end

local function train(e: E.AdventureQuery, r: E.AdventureQueryResult)
    if e.purpose ~= "upgrade" then return end
    local visit = e.offer.visit
    r.handled = true
    -- The local price is quoted per hundred gold before bargaining.
    r.value = if visit.human then math.clamp(G.measure("cost", 100, {level = e.difficulty}) - e.discount, 0, 300) else 0
    for i = 0, #visit.army - 1 do
        local old, upgrade = visit.army[i], e.upgrades[i]
        if old.count <= 0 or upgrade < 0 or upgrade == old.unit then continue end
        for j = 0, #e.stock.recruits - 1 do
            if upgrade == e.stock.recruits[j].unit then
                r.upgrades[i] = true
                break
            end
        end
    end
end

local function stock(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local site = e.offer.visit.object
    if e.purpose ~= "popup" or (site ~= Site.dwelling and site ~= Site.multipleDwelling) then return end
    if e.stock.owner < 0 or not e.stock.ally or e.stock.heroOnSite then return end
    r.handled = true
    r.hint = T.dwelling_hint.owner({owner = e.stock.ownerName, site = e.stock.site})
end

-- One local recruit costs 4200 shares, divisible by all five stack sizes.
-- Remainders from different troop kinds count toward the same recruit.
local shares = 4200
local function rate(output: number, input: number): number
    return output * (shares // input)
end

local unit = C.creature
type Exchange = {product: number, prices: {[number]: number?}}
local exchanges: {[number]: Exchange?} = {
    [73] = {product = unit.halfling, prices = {[unit.peasant] = rate(15, 25)}},
    [78] = {product = unit.rogue, prices = {[unit.peasant] = rate(5, 25), [unit.halfling] = rate(5, 15)}},
    [77] = {product = unit.nomad, prices = {[unit.rogue] = rate(4, 8), [unit.boar] = rate(6, 8)}},
    [79] = {product = unit.troll, prices = {[unit.boar] = rate(3, 8), [unit.nomad] = rate(3, 7)}},
    [76] = {product = unit.mummy, prices = {
        [unit.peasant] = rate(3, 25), [unit.halfling] = rate(3, 15), [unit.rogue] = rate(4, 8),
    }},
    [98] = {product = unit.werewolf, prices = {
        [unit.peasant] = rate(3, 25), [unit.halfling] = rate(3, 15), [unit.rogue] = rate(4, 8),
    }},
}

local function barter(e: E.AdventureUse, r: E.AdventureUseResult)
    local visit = e.offer.visit
    if visit.object ~= Site.dwelling then return end
    local exchange = exchanges[visit.subtype]
    if not exchange then return end

    local total, slot = 0, -1
    local offered: {string} = {}
    local army = r.options[0].change.army
    for i = 0, #visit.army - 1 do
        local stack = visit.army[i]
        local price = exchange.prices[stack.unit]
        if not price or stack.banners > 0 or stack.count <= 0 then continue end
        total += stack.count * price
        army[i].kind = "dismiss"
        table.insert(offered, A.troops(stack.unit, stack.count))
        if slot < 0 then slot = i end
    end
    local count = total // shares
    if slot < 0 or count == 0 or count > 2147483647 then return end

    -- Reuse the first surrendered slot, even in a full army.
    local reward = army[slot]
    reward.kind = "convert"
    reward.unit = exchange.product
    reward.count = count
    r.text = T.neutral_exchange.exchange({
        offered = table.concat(offered, "\n"), reward = A.troops(exchange.product, count),
    })
    A.picture(r.pictures[0], A.unit, exchange.product)
    A.offer(r, "confirm")
    r.options[1].id = 2
    r.options[0].proceed = true
    r.options[1].proceed = true
end

return table.freeze({ release = release, train = train, stock = stock, barter = barter })
