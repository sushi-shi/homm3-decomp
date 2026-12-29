--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Menu = require("./landmark_menu")
local Site = require("./landmark_sites")

-- Twelve directed exchanges, six five-bit counters in each of two memo cells.
local function counter(gain: number, loss: number): (number, number)
    local pair = 3 * gain + loss - (if loss > gain then 1 else 0)
    return pair // 6, 5 * (pair % 6)
end

local function exchange(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    local text = T.arcane_tower
    local pair, quantity, another = 1, 2, 3
    if e.state[0] == e.week and e.memo[2] == 0 then return Menu.refuse(r, text.closed()) end
    local allowance = G.measure("limit", 0, {low = 1, high = 31})
    local rows: {Menu.Row} = {}
    for gain = 0, 3 do
        for loss = 0, 3 do
            if gain == loss then continue end
            local cell, offset = counter(gain, loss)
            local spent = bit32.extract(e.memo[cell], offset, 5)
            local limit = math.min(allowance - spent, e.base[loss] - Site.minimum(loss),
                99 - e.base[gain], 99 - e.power[gain])
            if limit <= 0 then continue end
            local quote = text.trade({from = Site.primary[loss + 1], limit = limit, to = Site.primary[gain + 1]})
            table.insert(rows, Menu.row(1 + gain * 4 + loss, limit, quote, e.base[loss] - e.base[gain] - 1))
        end
    end
    if #rows == 0 then return Menu.refuse(r, text.unavailable()) end

    local index = if e.phase == quantity then Menu.selected(e, rows)
        else Menu.pick(e, r, pair, if e.memo[2] ~= 0 then text.another() else text.chooseTrade(), rows)
    if e.phase == quantity and (not index or e.value <= 0 or e.value > rows[index].detail) then
        return Menu.refuse(r, text.tradeChanged())
    end
    if not index then return end
    local trade = rows[index]
    if e.human and e.phase ~= quantity then
        r.maximum = trade.detail
        r.prompt = text.points({trade = trade.text})
        r.action = "amount"
        r.phase = quantity
        return
    end
    local gain = (trade.id - 1) // 4
    local loss = (trade.id - 1) % 4
    local amount = if e.human then e.value else math.min(trade.detail, (e.base[loss] - e.base[gain]) // 2)
    r.power[gain] = amount
    r.power[loss] = -amount
    r.state[0] = e.week
    r.closed = true
    r.refresh = "dialog"
    if e.human then
        local cell, offset = counter(gain, loss)
        r.memo[cell] += bit32.lshift(amount, offset)
        r.memo[2] = 1
        Menu.again(r, another)
    end
end

local function mushroom(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    local text = T.magic_mushrooms
    local school = assert(Site.schools[e.site])
    if e.personal[0] > e.day then return Menu.refuse(r, text.stillActive()) end
    if e.mastery[school] >= 3 then return Menu.refuse(r, text.alreadyExpert()) end
    r.skill = school
    r.rank = 3
    r.personal[0] = e.week * 7 + 1
    r.masteryUntil = r.personal[0]
    r.prompt = text.learned({day = r.personal[0], school = G.name("skill", school)})
    r.pictures[0].kind = 20
    r.pictures[0].id = 3 * school + 5
end

local function forget(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    if not e.human then
        r.reply = "refuse"
        return
    end
    local text = T.market_of_time
    local price = G.measure("cost", 0)
    local movement = G.measure("duration", 0)
    if e.movement < movement or e.wallet.resources[C.resource.gold] < price then
        return Menu.refuse(r, text.fee({gold = price, movement = movement}))
    end
    local rows: {Menu.Row} = {}
    for id = 0, #e.mastery - 1 do
        if e.mastery[id] == 0 then continue end
        local warfare = e.warfare ~= 0 and Site.machine(id)
        if warfare and e.warfare ~= id then continue end
        local name = if warfare then text.warfare() else G.name("skill", id)
        table.insert(rows, Menu.row(id + 1, e.mastery[id], name))
    end
    if #rows == 0 then return Menu.refuse(r, text.noSkills()) end
    if e.phase == 2 then
        if e.choice ~= 1 then
            r.reply = "cancel"
            return
        end
        local index = Menu.selected(e, rows)
        if not index then return Menu.refuse(r, text.skillChanged()) end
        Menu.charge(r, price)
        r.movement = e.movement - movement
        r.skill = rows[index].id - 1
        r.rank = 0
        return
    end
    local index = Menu.pick(e, r, 1, text.pickSkill({gold = price, movement = movement}), rows)
    if not index then return end
    local chosen = rows[index]
    Menu.ask(r, 2, text.confirm({gold = price, movement = movement, skill = chosen.text}))
    r.pictures[0].kind = 20
    r.pictures[0].id = 3 * (chosen.id - 1) + chosen.detail + 2
end

local creatureBank, marlettoTower, rallyFlag = 16, 23, 64
local candidates = {marlettoTower, rallyFlag, creatureBank}

local function marketSites(e: E.MapScan, r: E.MapScanResult)
    if e.stage ~= "replace" then return end
    if not (G.enabled("wogify") or G.enabled("wogify_light") or G.enabled("wogify_dense")) then return end
    for _, kind in ipairs(candidates) do
        if r.count == #r.kinds then break end
        r.kinds[r.count] = kind
        r.count += 1
    end
end

local function marketPlacement(e: E.MapSite, r: E.MapSiteResult)
    if e.stage ~= "replace" then return end
    local eligible = e.object == marlettoTower or e.object == rallyFlag
        or (e.object == creatureBank and (e.subtype == 2 or e.subtype == 3))
    if eligible and G.roll(1, 10) == 1 then r.action = "market" end
end

local function portal(e: E.Visit, r: E.VisitResult)
    if Site.claim(e, r) then r.action = "portal" end
end

return table.freeze({
    exchange = exchange,
    mushroom = mushroom,
    forget = forget,
    marketSites = marketSites,
    marketPlacement = marketPlacement,
    portal = portal,
})
