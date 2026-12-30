--!strict
-- The window of the lender at a marketplace. A click on the income of a town
-- opens it. The lender lists the orders that are possible now, and the window
-- asks for one of them, for an amount and for consent.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local Bank = require("./bank")
local Credit = require("./credit")
local Loans = require("./loan_terms")
local Tally = require("./tally")
local words = require("../api/text").lending

local function lender(): Loans.Lender?
    local name = G.provider("lender")
    if name == "project_credit" then return Credit end
    return if name == "market_loans" then Bank else nil
end

-- What the morning of a day will take from a player.
local function due(owner: W.Player, day: number): Tally.Bundle
    local house = lender()
    return if house then house.due(owner, day) else {}
end

local function consent(order: Loans.Order, terms: Loans.Terms): boolean
    local text = words.order({order = order.label})
    if terms.price and terms.credit then
        text ..= words.building({price = Tally.amounts(terms.price), credit = Tally.amounts(terms.credit)})
    end
    local goods = Tally.changes(terms.goods)
    if goods ~= "" then text ..= words.treasury({goods = goods}) end
    if terms.account ~= "" then text ..= words.account({account = terms.account}) end
    return W.ui:ask(text .. words.accept())
end

local function open(e: E.Clicked, r: E.ClickedResult)
    local town, owner, house, ui = e.town, W.game.current, lender(), W.ui
    if not town or not owner or town.owner ~= owner or not house then return end
    r.handled = true
    if not town:has(C.building.marketplace) then
        ui:message(words.build())
        return
    end
    if town.hall == C.hall.none then return end
    local title, account = words.title(), house.account(owner)
    if account ~= "" then title ..= "\n" .. account end
    local orders = house.orders(town, owner)
    if #orders == 0 then
        ui:message(title .. "\n\n" .. words.nothing())
        return
    end
    local rows: {string} = {}
    for i, order in ipairs(orders) do rows[i] = order.label end
    local choice = ui:pick(title, rows)
    if not choice then return end
    local order = orders[choice]
    local amount: number? = 1
    if order.most > 1 then
        amount = ui:amount(order.label, words.quantity({most = order.most}), 1, order.most)
    end
    if not amount then return end
    local terms = order.quote(amount)
    if not terms then
        ui:message(words.refused())
        return
    end
    if not consent(order, terms) then return end
    terms.sign()
    ui:refresh()
end

return table.freeze({open = open, due = due})
