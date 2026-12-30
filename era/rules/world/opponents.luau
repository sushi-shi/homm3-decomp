--!strict
-- What a computer player gets, sells and restores without anybody's order.
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")
local Sales = require("../economy/surplus_sales")

local R = C.resource
local supplies = {R.wood, R.ore, R.mercury, R.sulfur, R.crystal, R.gems}

local tariffs: {Sales.Tariff} = {}
for i, id in ipairs(supplies) do
    local bulk = id == R.wood or id == R.ore
    tariffs[i] = {id = id, reserve = if bulk then 120 else 80, price = if bulk then 75 else 150}
end

local function market(e: E.TurnEnded, _: E.TurnEndedResult)
    local owner = e.player
    if owner and not owner.human then Sales.sell(owner, tariffs) end
end

local function aid(e: E.TurnStarted, _: E.TurnStartedResult)
    local owner = e.player
    if not owner or owner.human then return end
    local function add(id: number, grant: number)
        local amount = math.min(grant, 2147483647 - owner:resource(id))
        if amount > 0 then owner:give(id, amount) end
    end
    for _, id in ipairs(supplies) do add(id, if id == R.wood or id == R.ore then 2 else 1) end
    add(R.gold, 500)
end

-- Level-based practice avoids multiplying yesterday's bonus again.
local function practice(e: E.TurnStarted, _: E.TurnStartedResult)
    local owner = e.player
    if not owner or owner.human then return end
    for _, hero in ipairs(owner.allHeroes) do
        if hero.level >= 1 and hero.level < 70 then hero:addExperience(hero.level * 25) end
    end
end

local function rest(e: E.TurnEnded, _: E.TurnEndedResult)
    local owner = e.player
    if not owner or owner.human then return end
    for _, hero in ipairs(owner.allHeroes) do
        local full = math.min(32767, hero.maxMana)
        if hero.mana < full then hero.mana = full end
    end
end

return table.freeze({market = market, aid = aid, practice = practice, rest = rest})
