--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local Sailing = require("../heroes/hero_sailing")
local words = require("../api/text").monster_artifacts
local Left = require("../world/left_behind")

-- Only a band that the visitor's own side left behind and one that the map's
-- author made compliant join for nothing.
local function joins(e: E.ObjectNumber, r: E.ObjectNumberResult)
    local hero, band = e.hero, e.object
    if hero and band and band.mood > C.mood.joins and not Left.belongs(band, hero.owner) then r.value = C.flag.no end
end

local item = C.item
-- They would make travel too easy, or are of no use without water.
local fast = {item.bootsOfSpeed, item.equestriansGloves, item.bootsOfLevitation, item.angelWings}
local nautical = {item.necklaceOfOceanGuidance, item.seaCaptainsHat, item.admiralsHat}

-- Bands that are worth enough carry an artifact.
local function equip(_: E.MapPrepared, _: E.MapPreparedResult)
    local game, dry = W.game, Sailing.dry()
    for _, band in ipairs(game:objects(C.object.monster)) do
        local creature = game:creature(band.subtype)
        if band.artifact >= item.first or band.custom or band.mood == C.mood.joins or not creature then continue end
        local price = creature:cost(C.resource.gold) * band.amount
        if price < 1000 or G.roll(1, 10000) > G.measure("chance", 0) then continue end
        local quality = if price >= 40000 then C.quality.relic elseif price >= 12000 then C.quality.major elseif price >= 3000 then C.quality.minor else C.quality.treasure
        for _ = 1, 20 do
            local id = game:drawArtifact(quality)
            local artifact = if id then game:artifact(id) else nil
            -- A class that the map bans gives another one, which does not count.
            if not artifact or artifact.quality ~= quality then break end
            if not table.find(fast, artifact.id) and not (dry and table.find(nautical, artifact.id)) then
                band.artifact = artifact.id
                break
            end
        end
    end
end

-- A person hears of the treasure that a band carries.
local function advertise(e: E.Visiting, _: E.VisitingResult)
    local band = e.object
    if not e.human or not band or band.site ~= C.object.monster or band.artifact < item.first then return end
    local item = G.name("artifact", band.artifact)
    W.ui:message(if band.amount == 1
            then words.carrier({creature = G.name("unit", band.subtype), item = item})
            else words.band({creatures = G.name("units", band.subtype), item = item}),
        {C.picture.monster, band.subtype, C.picture.artifact, band.artifact})
end

-- The artifacts that wait for a hero with room, first the oldest, each
-- counted from 1.
local waiting = State.player("monster_artifacts.waiting")
local function held(place: number): State.Saved<W.Player, C.Saved>
    return State.player("monster_artifacts.held" .. tostring(place))
end
-- What the band of the running visit carries, counted from 1, and where.
local prize = State.hero("monster_artifacts.prize") :: State.Saved<W.Hero, C.Saved>
local place = State.hero("monster_artifacts.place")

-- Before a visit the player's reserve gives one artifact to a hero with room.
local function deliver(e: E.Visiting, _: E.VisitingResult)
    local hero, object = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not object or not owner then return end
    local band = object.site == C.object.monster and object.artifact >= item.first
    prize:set(hero, if band then object.artifact + 1 else C.saved.none)
    place:set(hero, object.id)
    local count = waiting:get(owner)
    for i = 1, count do
        local id = held(i):get(owner) - 1
        if not hero:equip(id, true) then continue end
        for k = i, count - 1 do held(k):set(owner, held(k + 1):get(owner)) end
        held(count):set(owner, C.saved.none)
        waiting:set(owner, count - 1)
        if e.human then W.ui:message(words.delivered(), {C.picture.artifact, id}) end
        return
    end
end

-- The band is gone: it was beaten, fled or has joined.
local function spoils(e: E.Visited, _: E.VisitedResult)
    local hero, object = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not owner then return end
    local id = prize:get(hero) - 1
    prize:set(hero, C.saved.none)
    if id < item.first or not object or object.id ~= place:get(hero) or object.site == C.object.monster then return end
    local picture = {C.picture.artifact, id}
    if hero:equip(id, true) then
        if e.human then W.ui:message(words.recover({hero = hero.name}), picture) end
    else
        local count = waiting:get(owner) + 1
        waiting:set(owner, count)
        held(count):set(owner, id + 1)
        if e.human then W.ui:message(words.held(), picture) end
    end
end

return table.freeze({
    joins = joins, equip = equip, advertise = advertise, deliver = deliver, spoils = spoils,
})
