--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")

local leg = State.band("border_watch.leg")
local stop = State.game("border_watch.stop")

local function prepare(e: E.Ready, _: E.ReadyResult)
    local gate = W.game.towns[1]
    local owner = gate.owner
    local band = W.game:object(10, 10, C.layer.surface)
    local marker = W.game:square(9, 10, C.layer.surface)
    local water = W.game:square(9, 18, C.layer.surface)
    assert(owner and owner.human and band and marker and water)
    if not e.loading then
        assert(not band:marchTo(marker, owner))
        assert(band:roam())
        assert(band:roam() and band.roamer > 0)
        assert(band:marchTo(gate.square, owner))
        assert(band:marchTo(marker, owner))
        assert(not band:marchTo(water, owner))
        leg:set(band, 1)
    end
    assert(leg:get(band) == 1)
    W.game:note("orders ready loading=" .. tostring(e.loading))
end

local function arrival(e: E.BandArrived, _: E.BandArrivedResult)
    local band, target = e.object, e.destination
    local part = leg:get(band)
    assert(band.roamer > 0 and band.kind == C.object.monster and e.player.human)
    local gate = W.game.towns[1]
    if part == 1 then
        assert(target.x == 9 and target.y == 10 and band.id == target.id)
        assert(band:marchTo(gate.square, e.player))
    else
        assert(part == 2 and target.id == gate.square.id and band.id ~= target.id)
        assert(math.abs(band.x - target.x) <= 1 and math.abs(band.y - target.y) <= 1)
        stop:set(band.id)
    end
    leg:set(band, part + 1)
    W.game:note("arrival " .. part .. " day " .. W.game.day)
end

local function check(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.player or not e.player.human then return end
    local band = W.game:objects(C.object.monster)[1]
    assert(band and band.roamer > 0)
    if leg:get(band) == 3 then
        assert(stop:get() == band.id)
        W.game:note("holding day " .. W.game.day)
    end
end

return table.freeze({prepare = prepare, arrival = arrival, check = check})
