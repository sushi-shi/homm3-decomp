--!strict
-- One account follows the player across all marketplaces. A transfer of
-- stock never moves the debt or postpones the next collection.
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")
local Loans = require("./loan_terms")
local Tally = require("./tally")
local words = require("../api/text").market_loans

local R, most = C.resource, Loans.most

-- The borrowed resource, what is still owed and the day of the next collection.
local asset = State.player("market_loans.asset") :: State.Saved<W.Player, C.Resource>
local debt = State.player("market_loans.debt")
local payday = State.player("market_loans.payday") :: State.Saved<W.Player, C.Saved>

local function describe(id: C.Resource, owed: number, day: number): string
    return if owed == 0 then "" else words.line({asset = Loans.names[id], owed = owed, day = day})
end

local function account(owner: W.Player): string
    return describe(asset:get(owner), debt:get(owner), payday:get(owner))
end

local function keep(owner: W.Player, id: C.Resource, owed: number, day: number)
    asset:set(owner, if owed == 0 then C.saved.none else id)
    debt:set(owner, owed)
    payday:set(owner, if owed == 0 then C.saved.none else day)
end

local function borrow(owner: W.Player, id: C.Resource, label: string): Loans.Order
    local today = W.game.day
    local limit = if id == R.gold then (today + 49) * 100 else today // 14 + 5
    local function quote(amount: number): Loans.Terms?
        if debt:get(owner) > 0 then return nil end
        -- Round up so splitting off a small loan cannot avoid the interest.
        local owed = amount + (amount * 30 + 99) // 100
        return {goods = {[id] = amount}, account = describe(id, owed, today + 1), sign = function()
            if owner:give(id, amount) then keep(owner, id, owed, today + 1) end
        end}
    end
    return {label = label, most = math.min(limit, most - owner:resource(id)), quote = quote}
end

local function settle(owner: W.Player): Loans.Order
    local function quote(_: number): Loans.Terms?
        local id, owed = asset:get(owner), debt:get(owner)
        if owed == 0 or owner:resource(id) < owed then return nil end
        return {goods = {[id] = -owed}, account = "", sign = function()
            if owner:take(id, owed) then keep(owner, id, 0, C.saved.none) end
        end}
    end
    return {label = words.payoff(), most = 1, quote = quote}
end

local function orders(_: W.Town, owner: W.Player): {Loans.Order}
    local offers = {
        borrow(owner, R.crystal, words.crystal()), borrow(owner, R.gems, words.gems()),
        borrow(owner, R.gold, words.gold()), borrow(owner, R.mercury, words.mercury()),
    }
    if W.game.rules.mithril then table.insert(offers, borrow(owner, R.mithril, words.mithril())) end
    for _, order in ipairs({
        borrow(owner, R.ore, words.ore()), settle(owner), borrow(owner, R.sulfur, words.sulfur()),
        borrow(owner, R.wood, words.wood()),
    }) do table.insert(offers, order) end
    local list: {Loans.Order} = {}
    for _, order in ipairs(offers) do
        if order.most > 0 and order.quote(1) then table.insert(list, order) end
    end
    return list
end

-- Up to one half of the stock.
local function installment(owner: W.Player, day: number): number
    local owed = debt:get(owner)
    if owed == 0 or day < payday:get(owner) then return 0 end
    return math.min(owed, owner:resource(asset:get(owner)) // 2)
end

local function due(owner: W.Player, day: number): Tally.Bundle
    return {[asset:get(owner)] = installment(owner, day)}
end

local function collect(e: E.TurnStarted, _: E.TurnStartedResult)
    local owner, today = e.player, W.game.day
    if not owner or debt:get(owner) == 0 or today < payday:get(owner) then return end
    local id, paid = asset:get(owner), installment(owner, today)
    if paid > 0 and not owner:take(id, paid) then return end
    keep(owner, id, debt:get(owner) - paid, today + 1)
end

return table.freeze({account = account, orders = orders, due = due, collect = collect})
