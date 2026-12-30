--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local Names = require("./landmark_sites")
local words = require("../api/text").arcane_tower

-- The week of the last trade in each tower, from 1.
local used = State.object("arcane_tower.week")

type Trade = {gain: C.Primary, loss: C.Primary, limit: number, text: string, gap: number}

local function spent(_: W.Hero, tower: W.Object): string?
    return if used:get(tower) == Site.week() then words.visited() else nil
end

local function worth(hero: W.Hero, _: W.Object): number
    for gain = C.primary.attack, C.primary.knowledge do
        for loss = C.primary.attack, C.primary.knowledge do
            if hero:base(gain) < 99 and hero:base(loss) - hero:base(gain) >= 2 then return 500 end
        end
    end
    return 0
end

local function trades(hero: W.Hero, traded: {[number]: number}, allowance: number): {Trade}
    local rows: {Trade} = {}
    for gain = C.primary.attack, C.primary.knowledge do
        for loss = C.primary.attack, C.primary.knowledge do
            if gain == loss then continue end
            local limit = math.min(allowance - (traded[gain * 4 + loss] or 0),
                hero:base(loss) - Names.minimum(loss), 99 - hero:base(gain), 99 - hero:primary(gain))
            if limit <= 0 then continue end
            table.insert(rows, {
                gain = gain, loss = loss, limit = limit, gap = hero:base(loss) - hero:base(gain),
                text = words.trade({from = Names.primary[loss + 1], limit = limit, to = Names.primary[gain + 1]}),
            })
        end
    end
    return rows
end

-- The computer closes the widest gap between two skills halfway.
local function widest(rows: {Trade}): Trade?
    local best: Trade? = nil
    for _, one in ipairs(rows) do
        if one.gap > (if best then best.gap else 1) then best = one end
    end
    return best
end

local function ask(title: string, rows: {Trade}): Trade?
    local list: {string} = {}
    for _, one in ipairs(rows) do table.insert(list, one.text) end
    local index = W.ui:pick(title, list)
    return if index then rows[index] else nil
end

local function visit(hero: W.Hero, tower: W.Object, owner: W.Player): boolean
    if used:get(tower) == Site.week() then return Site.refuse(words.closed()) end
    local human = owner.human
    local allowance = G.measure("limit", 0, {low = 1, high = 31})
    -- The first trade reserves the week. The visitor may go on trading.
    local traded: {[number]: number} = {}
    local title = words.chooseTrade()
    while true do
        local rows = trades(hero, traded, allowance)
        if #rows == 0 then return Site.refuse(words.unavailable()) end
        local trade = if human then ask(title, rows) else widest(rows)
        if not trade then return human end
        local amount = if human
            then W.ui:amount(words.name(), words.points({trade = trade.text}), 1, trade.limit)
            else math.min(trade.limit, trade.gap // 2)
        if not amount then return true end
        if not hero:improve(trade.gain, amount) then return false end
        hero:improve(trade.loss, -amount)
        used:set(tower, Site.week())
        W.ui:refresh()
        if not human then return true end
        local pair = trade.gain * 4 + trade.loss
        traded[pair] = (traded[pair] or 0) + amount
        title = words.another()
    end
end

return Site.define("arcane_tower", {{
    subtype = C.landmark.tower, name = words.name, hint = words.hint,
    spent = spent, worth = worth, visit = visit,
}})
