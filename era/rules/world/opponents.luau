--!strict
local G = require("../api/game")
local Id = require("../api/ids")

local supplies: {Id.Resource} = {"wood", "ore", "mercury", "sulfur", "crystal", "gems"}

-- One tariff per resource. Keep any stock whose price would overflow
-- the treasury, even when only part of a lot can be sold.
local function trade(q: G.Day): G.Step<nil, G.Close>?
    local changes: {G.Resource} = {}
    local gold = 0
    local room = 2147483647 - (q.funds.gold or 0)
    for _, id in ipairs(supplies) do
        local bulk = id == "wood" or id == "ore"
        local reserve = if bulk then 120 else 80
        local price = if bulk then 75 else 150
        local sale = math.min((q.funds[id] or 0) - reserve, (room - gold) // price)
        if sale > 0 then
            changes[#changes+1] = {op="resource", id=id, delta=-sale}
            gold += sale * price
        end
    end
    if gold == 0 then return nil end
    changes[#changes+1] = {op="resource", id="gold", delta=gold}
    return {effects=changes}
end

local function income(q: G.Day): G.Step<nil, G.World>
    local changes: {G.Resource} = {}
    local function add(id: Id.Resource, grant: number)
        local amount = math.min(grant, 2147483647 - (q.funds[id] or 0))
        if amount > 0 then
            changes[#changes+1] = {op="resource", id=id, delta=amount}
        end
    end
    for _, id in ipairs(supplies) do
        add(id, if id == "wood" or id == "ore" then 2 else 1)
    end
    add("gold", 500)
    return {effects=changes}
end

-- Level-based practice avoids multiplying yesterday's bonus again.
local function drill(q: G.Day): G.Step<nil, G.World>?
    local h = q.hero
    if not h or h.level >= 70 or h.level < 1 then return nil end
    return {effects={{op="advance", id="experience", amount=h.level * 25}}}
end

local function refill(q: G.Day): G.Step<nil, G.Close>?
    local h = q.hero
    if not h then return nil end
    local missing = math.min(32767, h.maxMana) - h.mana
    if missing <= 0 then return nil end
    return {effects={{op="pool", id="mana", delta=missing}}}
end

local market: G.Rule = {initial=nil, dusk=trade}
local aid: G.Rule = {initial=nil, dawn=income}
local practice: G.Rule = {initial=nil, dawn=drill}
local rest: G.Rule = {initial=nil, dusk=refill}
return table.freeze({market=market, aid=aid, practice=practice, rest=rest})
