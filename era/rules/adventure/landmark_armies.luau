--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Menu = require("./landmark_menu")
local Site = require("./landmark_sites")

-- Merge into an existing stack or an earlier group of this order before
-- occupying a new slot. A merchant can check a gift with no pending order.
local function recruit(e: E.Visit, r: E.VisitResult?, unit: number, count: number): boolean
    if unit < 0 or unit >= #e.costs or e.costs[unit] < 0 or count <= 0 then return false end
    local empty: number? = nil
    for i = 0, #e.troops - 1 do
        local troop = e.troops[i]
        local order = if r then r.stacks[i] else nil
        local current = if order and order.kind == "recruit" then order.unit else troop.unit
        local pending = if order then order.count else 0
        if current == unit and troop.count + pending + count <= Site.maxInt then
            if order then
                if troop.count ~= 0 then order.kind = "adjust" end
                order.count += count
            end
            return true
        end
        if not empty and troop.count == 0 and (not order or order.kind == "unchanged") then
            empty = i
        end
    end
    if not empty then return false end
    if r then
        local order = r.stacks[empty]
        order.kind = "recruit"
        order.unit = unit
        order.count = count
    end
    return true
end

local function dwelling(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    r.requireArmy = true
    local text = T.mysterious_dwelling
    if e.personal[0] < 0 then return Menu.refuse(r, text.alreadyBought()) end
    if e.personal[0] == 0 then
        -- Commit the seven roster positions before showing the quote. The
        -- same hero sees this stock again after declining or reloading.
        local level = G.measure("limit", 0, {level = e.level})
        local age = e.day // 14
        local best = math.clamp(math.max(level, age), 0, 6)
        local elite = if level < age then (e.day // 7) % 2 ~= 0 else level % 3 ~= 0
        for group = 1, 7 do
            local tier = G.roll(0, best)
            local upgraded = (tier < best or elite) and G.roll(0, 1) == 1
            local slot = tier + (if upgraded then 7 else 0)
            local unit = e.roster[slot]
            if unit < 0 or unit >= #e.costs or e.costs[unit] < 0 then
                return Menu.refuse(r, text.cannotSupply())
            end
            r.personal[group] = 1 + slot
        end
        r.personal[0] = 1
        return Menu.again(r, 1)
    end

    local price = 0
    local groups: {string} = {}
    local fits = true
    for group = 1, 7 do
        local slot = e.personal[group] - 1
        if slot < 0 or slot >= #e.roster then return Menu.refuse(r, text.unavailable()) end
        local unit = e.roster[slot]
        if unit < 0 or unit >= #e.costs or e.costs[unit] < 0 then
            return Menu.refuse(r, text.unavailable())
        end
        -- Each upgraded group has one less recruit.
        local count = G.measure("growth", 0, {rank = 1 + slot % 7, low = 2, high = Site.maxInt // 7}) - slot // 7
        price += e.costs[unit] * count
        if not recruit(e, r, unit, count) then fits = false end
        table.insert(groups, text.group({count = count, troops = G.name("units", unit)}))
    end
    if price > Site.maxInt then return Menu.refuse(r, text.tooCostly()) end
    local quote = text.quote({army = table.concat(groups, "\n"), gold = price})
    if not fits then return Menu.refuse(r, text.noRoom({quote = quote})) end
    if e.wallet.resources[C.resource.gold] < price then return Menu.refuse(r, text.shortOfGold({quote = quote})) end
    if e.human then
        if e.phase ~= 2 then
            r.memo[0] = price
            return Menu.ask(r, 2, text.buy({quote = quote}))
        end
        if e.choice ~= 1 then
            r.reply = "cancel"
            return
        end
        if price ~= e.memo[0] then return Menu.refuse(r, text.priceChanged()) end
    end
    Menu.charge(r, price)
    r.personal[0] = -1
    for i = 1, 7 do r.personal[i] = 0 end
end

local function stones(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    local text = T.summoning_stones
    if e.state[0] == e.day then return Menu.refuse(r, text.alreadyUsed()) end
    if e.towns == 0 then return Menu.refuse(r, text.noTown()) end
    if e.phase ~= 2 then
        local options = {Menu.row(1, 0, text.buy(), 1), Menu.row(2, 1, text.transfer())}
        local index = Menu.pick(e, r, 1, text.summon(), options)
        if not index then return end
        r.memo[1] = options[index].detail
        r.action = "town"
        r.phase = 2
        return
    end
    if e.choice < 0 then
        r.reply = "cancel"
        return
    end
    r.memo[0] = e.choice
    r.state[0] = e.day
    r.action = "order"
end

local function towns(e: E.TownList, r: E.TownListResult)
    if not e.human then
        r.selected = 0
        return
    end
    local text = T.summoning_stones
    r.title = text.chooseTown()
    local shown = math.min(e.count, #e.towns)
    for i = 0, shown - 1 do
        r.labels[i] = text.town({faction = Site.towns[e.towns[i] + 1], name = e.names[i]})
    end
    r.labels[shown] = text.leave()
end

local function order(e: E.TownOrders, r: E.TownOrdersResult)
    local text = T.summoning_stones
    local available = false
    -- The computer takes the first affordable stack, highest tier first.
    for i = #e.offers - 1, 0, -1 do
        if e.choice >= 0 and e.choice ~= i then continue end
        local group = e.offers[i]
        if group.unit < 0 or group.count <= 0 then continue end
        available = true
        local quote = text.troops({count = group.count, troops = group.name})
        local affordable = true
        for k = C.resource.gold, 0, -1 do
            if group.unitCost[k] == 0 then continue end
            local amount = group.unitCost[k] * group.count
            if amount > e.wallet.resources[k] then affordable = false end
            quote ..= "  " .. text.price({amount = amount, resource = Site.goods[k + 1]})
        end
        if e.human and e.choice < 0 then
            r.labels[i] = if affordable then quote else text.unaffordable({quote = quote})
        elseif affordable then
            for k = 0, C.resource.gold do
                r.payment.change[k] = -group.unitCost[k] * group.count
            end
            r.payment.change[C.resource.mithril] = 0
            r.selected = i
            return
        end
    end
    if not available then
        r.message = text.unavailable()
    elseif e.choice >= 0 then
        r.message = text.cannotAfford()
    elseif e.human then
        r.title = if e.garrison then text.transferFrom({town = e.town}) else text.recruitFrom({town = e.town})
        r.labels[7] = text.leave()
    end
end

return table.freeze({recruit = recruit, dwelling = dwelling, stones = stones, towns = towns, order = order})
