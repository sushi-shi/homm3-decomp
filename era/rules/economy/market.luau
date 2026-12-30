--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local words = require("../api/text").market_gifts

local function hint(_: E.Describing, r: E.DescribingResult)
    r.text = words.hint()
end

-- "5 Wood, 200 Gold"
local function list(bundle: {[C.Resource]: number}): string
    local parts: {string} = {}
    for id = C.resource.first, C.resource.mithril do
        if (bundle[id] or 0) > 0 then table.insert(parts, bundle[id] .. " " .. W.game:resourceName(id)) end
    end
    return table.concat(parts, ", ")
end

-- The recipient gets the whole bundle or nothing.
local function send(owner: W.Player, bundle: {[C.Resource]: number})
    local ui = W.ui
    local others: {C.Color} = {}
    for _, player in ipairs(W.game.players) do
        if player ~= owner then table.insert(others, player.color) end
    end
    local color = ui:flag(words.recipient(), "", others)
    local heir = if color then W.game:player(color) else nil
    if not heir then return end
    for id = C.resource.first, C.resource.mithril do
        if heir:resource(id) > 2147483647 - (bundle[id] or 0) then
            ui:message(words.full())
            return
        end
    end
    if not ui:ask(words.confirm({goods = list(bundle), player = heir.name})) then return end
    for id = C.resource.first, C.resource.mithril do
        local amount = bundle[id] or 0
        if amount > 0 and owner:take(id, amount) then heir:give(id, amount) end
    end
    ui:refresh()
end

local function open(e: E.Clicked, r: E.ClickedResult)
    local town, owner, ui = e.town, W.game.current, W.ui
    if not town or not owner or town.owner ~= owner then return end
    r.handled = true
    if not town:has(C.building.marketplace) then
        ui:message(words.build())
        return
    end
    local rows: {string} = {}
    local goods: {C.Resource} = {}
    local all: {[C.Resource]: number} = {}
    local last = if G.enabled("mithril") then C.resource.mithril else C.resource.gold
    if #W.game.players > 1 then
        for id = C.resource.first, last do
            local stock = owner:resource(id)
            if stock <= 0 then continue end
            all[id] = stock
            table.insert(goods, id)
            table.insert(rows, words.send({resource = W.game:resourceName(id)}))
        end
        if #goods > 0 then table.insert(rows, words.all()) end
    end
    -- The lender keeps a list of terms.
    local lender = G.provider("lender") ~= nil
    if lender then table.insert(rows, words.credit()) end
    if #rows == 0 then
        ui:message(words.nothing())
        return
    end
    local choice = ui:pick(words.title(), rows)
    if not choice then return end
    if lender and choice == #rows then
        r.handled = false
    elseif choice <= #goods then
        local id = goods[choice]
        local stock = owner:resource(id)
        local amount = ui:amount(W.game:resourceName(id), words.quantity({available = stock}), 1, stock)
        if amount then send(owner, {[id] = amount}) end
    else
        send(owner, all)
    end
end

return table.freeze({hint = hint, open = open})
