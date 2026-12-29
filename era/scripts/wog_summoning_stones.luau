--!strict
--@script 46
--@option 32
-- WoG 32. Once a day the stones bring a town's recruits or one stack of its
-- garrison to the hero.
local api = require("./api")
local actions = require("./visit_actions")
local wog = require("./wog")
local say = require("./text_wog_46").say
local site = 21
local buyPicture, garrisonPicture = 116, 122

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == site then r.name, r.weekly = wog.siteHint(32, false, false), true end
end

local function hint(e: api.LandmarkView): string?
    if e.site == site then return wog.siteHint(32, e.seen, e.state[0] == e.day) end
    return nil
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.phase == 0 then
        r.seen, r.closed = true, not e.human
        if e.state[0] == e.day then r.prompt = say(132003)
        elseif e.towns == 0 then r.prompt = say(132004)
        elseif e.human then r.prompt, r.action, r.phase = say(132005), "ask", 1
        else r.action, r.phase = "town", 2 end
    elseif e.phase == 1 then
        if e.choice == 1 then r.action, r.phase = "town", 2 else r.reply = "cancel" end
    elseif e.phase == 2 then
        if e.choice < 0 then r.reply = "cancel"; return end
        r.memo[0] = e.choice
        if not e.human then r.action, r.phase = "order", 4; return end
        r.prompt = say(132010)
        r.pictures[0].kind, r.pictures[0].id = 8, buyPicture
        r.pictures[1].kind, r.pictures[1].id = 8, garrisonPicture
        r.choices[0], r.choices[1] = say(132006), say(132008)
        r.choices[3], r.choices[4] = say(132007), say(132009)
        r.action, r.phase = "choose", 3
    elseif e.phase == 3 then
        if e.choice < 0 then r.reply = "cancel"; return end
        r.memo[1] = e.choice
        r.action, r.phase = "order", 4
    elseif e.choice == 1 then
        r.state[0], r.closed = e.day, true
    end
end

local function list(e: api.TownList, r: api.TownListResult, _setting: number)
    if e.count == 0 then return end
    if not e.human then r.selected = api.draw(0, e.count-1); return end
    r.title = say(132020)
    local shown = math.min(11, e.count)
    for i = 0, shown-1 do
        r.labels[i] = e.names[i] .. " (" .. say(132011 + e.towns[i]) .. ")"
    end
    r.labels[shown] = say(132021)
end

-- One stack is one order. The menu, warning and payment all use this quote.
local function cost(t: api.TownOrder, kind: number): number
    return t.unitCost[kind] * t.count
end

local function buy(e: api.TownOrders, r: api.TownOrdersResult, slot: number): boolean
    local t = e.offers[slot]
    if t.unit < 0 or t.count < 1 then return false end
    if not e.garrison then
        for kind = 0, 6 do
            local amount = cost(t, kind)
            if amount > 0 and amount > e.wallet.resources[kind] then return false end
        end
        for kind = 0, 6 do r.payment.change[kind] = -cost(t, kind) end
    end
    r.selected = slot
    return true
end

local function label(t: api.TownOrder): string
    local text = string.format("%s %d %s %s %d %s", say(132026), t.count, t.name, say(132027),
        cost(t, 6), say(132028))
    for kind = 0, 5 do
        local amount = cost(t, kind)
        if amount <= 0 then continue end
        local name = if kind < 4 then say(132029 + kind) elseif kind == 4 then
            say(if amount == 1 then 132034 else 132033) else say(if amount == 1 then 132036 else 132035)
        text ..= say(132025) .. tostring(amount) .. " " .. name
    end
    return text .. "."
end

local function order(e: api.TownOrders, r: api.TownOrdersResult, _setting: number)
    if not e.human then
        for i = 6, 0, -1 do
            if buy(e, r, i) then return end
        end
        return
    end
    if e.choice >= 0 then
        local t = e.offers[e.choice]
        if buy(e, r, e.choice) then return end
        r.message = say(132037, {Z2 = t.name})
        r.pictures[0].kind, r.pictures[0].id = 6, cost(t, 6)
        for kind = 0, 5 do
            if cost(t, kind) > 0 and cost(t, kind) > e.wallet.resources[kind] then
                r.pictures[1].kind, r.pictures[1].id = kind, cost(t, kind)
                break
            end
        end
        return
    end
    local found = false
    for i = 0, 6 do
        local t = e.offers[i]
        if t.unit < 0 then continue end
        found = true
        r.labels[i] = if e.garrison then string.format("%s %d %s %s", say(132041), t.count, t.name, say(132042))
            else label(t)
    end
    if found then
        r.title = say(if e.garrison then 132039 else 132023, {Z1 = e.town})
        r.labels[7] = say(if e.garrison then 132040 else 132024)
    else
        r.message = say(if e.garrison then 132038 else 132022, {Z1 = e.town})
    end
end

return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.site(site, visit), onTownList=list, onTownOrders=order}
