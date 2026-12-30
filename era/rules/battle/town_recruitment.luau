--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")

local function hint(_: E.Describing, r: E.DescribingResult)
    r.text = T.buy_all.hint()
end

type Order = {dwelling: number, count: number}

-- What can be bought for one purse and one garrison, highest tier first, and
-- the list for the question. A new kind takes a place that the next one
-- cannot have.
local function basket(town: W.Town, owner: W.Player): ({Order}, {C.Amount}, string, string)
    local text = T.buy_all
    local orders: {Order}, spent: {C.Amount} = {}, {0, 0, 0, 0, 0, 0, 0}
    local list, stock, room, newcomers = "", false, false, 0
    local host = town.garrison
    local army = if host then host.army else town.army
    if not army then return orders, spent, "", text.noRoom() end
    for level = C.townDwelling.tier7, C.townDwelling.first, -1 do
        -- A level sells the upgraded kind while it has any.
        local dwelling = if town:recruits(7 + level) > 0 then 7 + level else level
        local unit, waiting = W.game:creature(town:unit(dwelling)), town:recruits(dwelling)
        if not unit or waiting <= 0 then continue end
        stock = true
        local known = army:count(unit.id) > 0
        local space = if known or town:quarters(newcomers + 1) then town:room(unit.id) else 0
        if space > 0 then room = true end
        local count = math.min(space, waiting)
        for id = C.resource.first, C.resource.gold do
            local cost = unit:cost(id)
            if cost > 0 then count = math.min(count, (math.max(0, owner:resource(id)) - spent[id + 1]) // cost) end
        end
        if count <= 0 then
            list ..= "\n" .. (if space > 0 then text.unaffordable({troops = unit.plural}) else text.unavailable({troops = unit.plural}))
            continue
        end
        if not known then newcomers += 1 end
        table.insert(orders, {dwelling = dwelling, count = count})
        list ..= "\n" .. text.recruit({count = count, troops = if count == 1 then unit.name else unit.plural})
        for id = C.resource.first, C.resource.gold do spent[id + 1] += count * unit:cost(id) end
    end
    return orders, spent, list, if not stock then text.noTroops() elseif not room then text.noRoom() else text.noFunds()
end

-- A click on the fort in the town or, with Ctrl, on the town in the list.
local function recruit(e: E.Clicked, r: E.ClickedResult)
    local town, owner = e.town, e.player
    if not town or not owner or town.owner ~= owner or not owner.present then return end
    r.handled = true
    local text, ui = T.buy_all, W.ui
    local title = "{" .. town.name .. "}\n\n"
    local orders, spent, list, excuse = basket(town, owner)
    if #orders == 0 then
        ui:message(title .. excuse)
        return
    end
    local names = {text.wood(), text.mercury(), text.ore(), text.sulfur(), text.crystal(), text.gems(), text.gold()}
    local price, rare = "", C.picture.none
    for id = C.resource.gold, C.resource.first, -1 do
        if spent[id + 1] == 0 then continue end
        if #price > 0 then price ..= ", " end
        price ..= tostring(spent[id + 1]) .. " " .. names[id + 1]
        if id ~= C.resource.gold then rare = id end
    end
    local pictures = {C.resource.gold, spent[C.resource.gold + 1]}
    if rare >= C.picture.first then
        table.insert(pictures, rare)
        table.insert(pictures, spent[rare + 1])
    end
    local question = if price == "" then text.confirmFree() else text.confirm({price = price})
    if not ui:ask(title .. question .. "\n" .. list, pictures) then return end
    for _, order in ipairs(orders) do town:hire(order.dwelling, order.count) end
    ui:refresh()
end

return table.freeze({hint = hint, recruit = recruit})
