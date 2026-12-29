--!strict
local C = require("../api/catalog")
local E = require("../api/events")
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

return table.freeze({recruit = recruit, stones = stones, towns = towns, order = order})
