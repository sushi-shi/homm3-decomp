--!strict
local Combat = require("../api/combat")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local O, U = C.object, C.creature

local guardedSites = {
    O.artifact, O.blackBox, O.creatureGenerator1, O.creatureGenerator4, O.event,
    O.garrison, O.magicWell, O.monster, O.town,
}
local function encounter(object: C.Object, subtype: number): "guard" | "bank" | "chamber" | "other"
    if object == O.pyramid then
        if subtype == C.landmark.chamber then return "chamber" end
        if subtype == C.landmark.pyramid or subtype == C.landmark.cave then return "guard" end
    elseif object == O.mine then
        if subtype == C.mine.abandoned then return "bank" end
    elseif object == O.derelictShip or object == O.shipwreck then
        if subtype == 0 then return "bank" end
    elseif object == O.creatureBank or object == O.dragonCity or object == O.sepulcher then
        return "bank"
    elseif object == O.shipwreckSurvivor then
        if subtype == 0 then return "guard" end
    elseif table.find(guardedSites, object) then
        return "guard"
    end
    return "other"
end

-- What the wild side of a battle guards. A leader whom it found on the way
-- does not change that.
local function around(battle: W.Battle): "guard" | "bank" | "chamber" | "other"
    if battle:player(C.side.defender) or (battle.town and battle.town.owner) then return "other" end
    if battle.town then return encounter(O.town, 0) end
    local place = battle.place
    return if place then encounter(place.kind, place.subtype) else "other"
end

local function commander(id: C.Creature): boolean
    return id >= U.paladinA and id <= U.astralSpiritD
end

local ordinary = {20, 18, 15, 12, 8, 6, 5, 3}
local veteran = {40, 35, 30, 25, 20, 15, 10, 8}
local function headStart(tier: number): number
    local bonus = if G.enabled("veteran_guards") then veteran else ordinary
    return bonus[1 + math.clamp(tier, 0, 7)]
end

-- Keep the encounter's original die whenever the odds fit it. Finer
-- chances still resolve in one committed draw.
local function drawChance(points: number, faces: number): boolean
    local scaled = points * faces
    if scaled % 10000 == 0 then return G.roll(1, faces) <= scaled // 10000 end
    return G.roll(1, 10000) <= points
end

return table.freeze({
    encounter = encounter, around = around, commander = commander, soldier = Combat.soldier,
    headStart = headStart, drawChance = drawChance,
})
