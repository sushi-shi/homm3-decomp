--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")

local function configure(_: E.Configuring, _r: E.ConfiguringResult)
    if G.enabled("marsh_scouts") then
        local rules = W.game.rules
        assert(rules:stockDwelling(C.dwelling.basilisk, "Wetland Camp", C.creature.marshScout))
    end
end

local function ready(e: E.Ready, _: E.ReadyResult)
    local scout = C.creature.marshScout
    local unit = W.game:creature(scout)
    if not G.enabled("marsh_scouts") then
        assert(unit == nil)
        W.game:note("scouts disabled")
        return
    end
    assert(unit and unit.wanders and unit.ordinary and unit.goal)
    assert(unit.name == "Marsh Scout" and unit:cost(C.resource.gold) == 130)
    assert(C.creatures.soldier(scout) and C.creature.count == C.creature.last + 1)
    if G.enabled("watch_expansion") then
        local n = 0
        for id = C.creature.supremeArchangel, C.creature.dracolich do
            local other = W.game:creature(id)
            if other and other.health > 0 then n += 1 end
        end
        assert(W.game:creature(C.creature.dracolich) and scout > C.creature.dracolich)
        W.game:note("scout beside " .. n .. " expansion creatures")
    end
    local homes = W.game:objects(C.object.creatureGenerator1)
    assert(#homes == 1)
    local home = homes[1]
    assert(home.name == "Wetland Camp")
    if not e.loading then
        assert(home:unit(0) == scout and home:recruits(0) == unit.growth)
        assert(home:populate(0, scout, 7))
        assert(home:populate(3, scout, 4))
    end
    assert(home:unit(0) == scout and home:unit(3) == scout)
    assert(home:recruits(0) == 7 and home:recruits(3) == 4)
    W.game:note("scout " .. scout .. " ready loading=" .. tostring(e.loading))
end

local function turn(_: E.TurnStarted, _r: E.TurnStartedResult)
    W.game:note("scout turn " .. W.game.day)
end

return table.freeze({configure=configure, ready=ready, turn=turn})
