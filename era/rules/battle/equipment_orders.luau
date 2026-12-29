--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local M = require("./machine_profiles")
local N = require("./battle_numbers")
local gold = C.resource.gold

-- A catapult has an equipment slot but never a sales counter.
local function slotOf(offer: E.StockOffer): number
    if offer.machine == "ballista" then return M.slots.ballista end
    if offer.machine == "cart" then return M.slots.cart end
    if offer.machine == "tent" then return M.slots.tent end
    return -1
end

local function supply(_e: E.Scenario, r: E.ScenarioResult)
    r.upgradedTent = true
end

local function reserve(e: E.StockOrder, r: E.StockOrderResult, slot: number)
    if slot < 0 then return end
    local offer = e.offers[slot]
    if not offer.built then return end
    local count = math.min(offer.room, offer.stock)
    for i = 0, #offer.price - 1 do
        if offer.price[i] == 0 then continue end
        local funds = math.max(0, e.wallet.resources[i]) + r.payment.change[i]
        count = math.min(count, funds // offer.price[i])
    end
    if e.human then
        if offer.selected > count then return end
        count = offer.selected
    end
    if count <= 0 then return end
    r.quantities[slot] = count
    for i = 0, #offer.price - 1 do
        r.payment.change[i] -= count * offer.price[i]
    end
end

local function refill(e: E.StockOrder, r: E.StockOrderResult)
    r.action = "refill"
    for i = 0, #e.offers - 1 do
        local offer = e.offers[i]
        local slot = slotOf(offer)
        if slot < 0 or offer.counter == "none" then continue end
        if e.phase == "founded" or not offer.built then
            r.quantities[slot] = 1
        else
            -- Town stock carries forward. Factories receive a fresh batch.
            local stock = if offer.counter == "factory" or e.day == 1 then 0 else offer.stock
            local limit = G.measure("limit", 32767, {low = 1, high = 32767})
            r.quantities[slot] = G.measure("growth", stock, {high = limit})
        end
    end
end

local function order(e: E.StockOrder, r: E.StockOrderResult)
    if e.phase == "weekly" or e.phase == "founded" then
        refill(e, r)
        return
    end
    if e.phase == "morning" or e.hero < 0 or (e.town >= 0 and e.owner ~= e.wallet.player) then return end
    if e.phase == "evening" and (e.day % 3 ~= 0 or (e.garrison and e.visitor)) then return end
    if e.human and e.step == "open" then
        r.action = "browse"
        return
    end
    -- Even an empty purchase consumes the visit. The ordinary recruitment
    -- path must never sell an extra machine from an empty counter.
    r.action = "deliver"
    if e.town < 0 then
        reserve(e, r, M.slots.tent)
        reserve(e, r, M.slots.ballista)
        reserve(e, r, M.slots.cart)
    elseif e.slot >= 0 then
        reserve(e, r, e.slot)
    else
        local first = if e.phase == "visit" then "smithy" else "yard"
        for pass = 1, 2 do
            for i = 0, #e.offers - 1 do
                local offer = e.offers[i]
                if (offer.counter == first) == (pass == 1) then reserve(e, r, slotOf(offer)) end
            end
        end
    end
end

local function upgradePrice(offer: E.StockOffer, level: number): number
    local divisor = if offer.machine == "ballista" then 5 elseif offer.machine == "cart" then 4 else 3
    return math.min(N.maximum, offer.price[gold] * level // divisor)
end

local function improveAI(e: E.StockOrder, r: E.StockOrderResult, left: number, funds: number)
    if e.phase ~= "visit" and e.phase ~= "morning" and e.phase ~= "click" then return end
    for i = 0, #e.offers - 1 do
        local offer = e.offers[i]
        local slot = slotOf(offer)
        if slot < 0 or not offer.built or offer.owned == 0 or (e.slot >= 0 and e.slot ~= slot) then continue end
        while left > 0 and offer.level + r.quantities[slot] < r.ceiling do
            local price = upgradePrice(offer, offer.level + r.quantities[slot] + 1)
            if price > funds - r.cost then break end
            r.cost += price
            r.quantities[slot] += 1
            left -= 1
        end
    end
    if left < e.dailyLimit - e.used then
        r.action = "improve"
        r.payment.change[gold] = -r.cost
    end
end

local function improve(e: E.StockOrder, r: E.StockOrderResult)
    if e.town < 0 or e.owner ~= e.wallet.player or e.hero < 0 then return end
    r.ceiling = math.clamp(e.heroLevel, 0, 1000001)
    local left = math.max(0, e.dailyLimit - e.used)
    local funds = e.wallet.resources[gold]
    if not e.human then
        improveAI(e, r, left, funds)
        return
    end
    if e.phase ~= "click" or e.slot < 0 then return end
    local offer = e.offers[e.slot]
    if not offer.built or offer.owned == 0 then return end
    r.action = "improve"
    local level = offer.level + 1
    r.cost = upgradePrice(offer, level)
    local text = T.machine_upgrades
    local reason = ""
    if left == 0 then
        reason = text.dailyLimit()
    elseif level > r.ceiling then
        reason = text.heroLimit()
    elseif funds < r.cost then
        reason = text.noGold()
    end
    if reason == "" then
        r.payment.change[gold] = -r.cost
        r.quantities[e.slot] = 1
    elseif e.step == "repeatOffer" then
        return
    end
    local title = text.nextLevel({level = level, machine = offer.title})
    r.item = title
    r.details = title .. "\n\n" .. M.strength(offer.machine, level, e.heroLevel, offer.skill)
    local question = text.upgrade({building = offer.building, gold = r.cost, hero = e.name, level = level, machine = offer.title})
    r.text = question .. "\n\n" .. (if reason == "" then r.details .. "\n" .. text.remaining({upgrades = left}) else reason)
end

return table.freeze({supply = supply, order = order, improve = improve})
