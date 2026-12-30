--!strict
-- A band is gone from the map when a visit is over. This keeps what it was. A
-- rule on `Visited` binds `meet` to `Visiting` before all others.
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")

local place = State.hero("departed_bands.place")
-- The creature, counted from 1, and how many the map shows.
local kind = State.hero("departed_bands.kind") :: State.Saved<W.Hero, C.Saved>
local size = State.hero("departed_bands.size")
local shown = 4000

-- A band to which the map's author gave a treasure or a message does not count.
local function meet(e: E.Visiting, _: E.VisitingResult)
    local hero, band = e.hero, e.object
    if not hero or not band or band.kind ~= C.object.monster then return end
    place:set(hero, band.id)
    kind:set(hero, if band.custom then C.saved.none else band.subtype + 1)
    size:set(hero, math.min(shown, band.amount))
end

export type Band = {read creature: W.Creature, read count: number, read fled: boolean}

-- The band of ordinary troops that was beaten or has fled in this visit.
local function departed(e: E.Visited): Band?
    local hero, object = e.hero, e.object
    if not hero or not object or place:get(hero) ~= object.id or (e.band ~= "beaten" and e.band ~= "fled") then
        return nil
    end
    local creature = W.game:creature(kind:get(hero) - 1)
    local count = size:get(hero)
    if not creature or not creature.ordinary or count <= 0 then return nil end
    return {creature = creature, count = count, fled = e.band == "fled"}
end

return table.freeze({meet = meet, departed = departed})
