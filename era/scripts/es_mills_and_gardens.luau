--!strict
--@option 879
-- A traveller claims the site before taking its stock. A visit by an ally
-- leaves the flag in place, even when the traveller takes the last reward.
local api = require("./api")
local objects = require("./changes").objects
local object = require("./ids").object
local warehouse = 142

local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.captureSites = true
end

local function decide(site: api.HarvestView, visitor: number, order: api.HarvestChange)
    if visitor < 0 then
        if site.defeated then
            order.owner = "release"
        elseif site.owner >= 0 then
            order.collect = true
        end
        return
    end
    if site.owner ~= visitor and (site.owner < 0 or site.defeated or not site.allied) then
        order.owner = "claim"
    end
    -- The ordinary visit takes the stock unless Mithril replaced it.
    order.collect = site.cached
end

local function visit(e: api.AdventureUse, r: api.AdventureUseResult)
    if not e.harvest.active then return end
    local option = r.options[0]
    local order = option.change.harvest
    decide(e.harvest, e.offer.visit.wallet.player, order)
    if order.owner == "keep" and not order.collect then return end
    option.id, option.proceed = 1, not order.collect
    r.mode, r.pick = "give", 1
end

local function deliver(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "weekly" and e.phase ~= "defeat" then return end
    if e.subject == "summary" then
        objects(r, object.mysticalGarden)
        objects(r, object.waterWheel, nil, false, true)
        objects(r, object.windmill, nil, false, true)
        objects(r, warehouse, nil, false, true)
    elseif e.subject == "object" and e.harvest.active then
        decide(e.harvest, -1, r.harvest)
    end
end

return {onScenario=setup, onAdventureUse=visit, onTurn=deliver}
