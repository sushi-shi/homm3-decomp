--!strict
-- Recruits and guards of the dwellings on the map outlast the week. The game
-- counts them anew every Monday, so their numbers are kept in between.
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")

local game = W.game
local kinds = {C.object.creatureGenerator1, C.object.creatureGenerator4}
-- The strongest dwellings of the extension offer one creature at a time
-- unless the plugin of the Game Enhancement Mod is there.
local firstElite, lastElite = C.creature.supremeArchangel, C.creature.sacredPhoenix

local recruits, posts, units = {}, {}, {}
for slot = 1, 4 do recruits[slot] = State.object("dwelling_stocks.recruits" .. slot) end
for slot = 1, 7 do
    posts[slot] = State.object("dwelling_stocks.guards" .. slot)
    units[slot] = State.object("dwelling_stocks.guard" .. slot)
end

local function each(run: (W.Object) -> ())
    for _, kind in ipairs(kinds) do
        for _, home in ipairs(game:objects(kind)) do run(home) end
    end
end

local function count(_: E.WeekDrawn, _: E.WeekDrawnResult)
    local stocks, guards = G.enabled("accumulating_dwellings"), G.enabled("accumulating_guards")
    each(function(home: W.Object)
        if stocks then
            for slot, field in ipairs(recruits) do field:set(home, math.max(0, home:recruits(slot - 1) or 0)) end
        end
        if not guards then return end
        for slot = 1, 7 do posts[slot]:set(home, 0) end
        local army = home.guards
        for _, troop in ipairs(if army then army.troops else {}) do
            units[troop.slot]:set(home, troop.creature)
            posts[troop.slot]:set(home, troop.count)
        end
    end)
end

local function grow(_: E.WeekStarted, _: E.WeekStartedResult)
    each(function(home: W.Object)
        local first: C.Creature = home:unit(0) or -1
        local elite = first >= firstElite and first <= lastElite and not game.rules.engineRepairs
        for slot, field in ipairs(recruits) do
            local before = field:get(home)
            if before > 0 and not elite and (home:unit(slot - 1) or -1) >= 0 then
                home:setRecruits(slot - 1, math.min(32767, (home:recruits(slot - 1) or 0) + before))
            end
            field:set(home, 0)
        end
        local army = home.guards
        for _, troop in ipairs(if army then army.troops else {}) do
            local before = posts[troop.slot]:get(home)
            if before > 0 and units[troop.slot]:get(home) == troop.creature then
                troop.count = math.min(2147483647, troop.count + before)
            end
        end
        for slot = 1, 7 do posts[slot]:set(home, 0) end
    end)
end

return table.freeze({count = count, grow = grow})
