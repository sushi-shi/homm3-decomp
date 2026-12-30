--!strict
local Combat = require("../api/combat")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local U = C.creature

local sites = table.freeze({
    artifact = 5, pandora = 6, bank = 16, dwelling = 17, multiDwelling = 20,
    derelict = 24, utopia = 25, event = 26, pass = 33, well = 49, mine = 53,
    monster = 54, pyramid = 63, crypt = 84, wreck = 85, castaway = 86, town = 98,
})
local guardedSites = {
    sites.artifact, sites.pandora, sites.dwelling, sites.multiDwelling, sites.event,
    sites.pass, sites.well, sites.monster, sites.town,
}
local function encounter(object: C.Object, subtype: number): "guard" | "bank" | "chamber" | "other"
    if object == sites.pyramid then
        if subtype == 15 then return "chamber" end
        if subtype == 0 or subtype == 57 then return "guard" end
    elseif object == sites.mine then
        if subtype == 7 then return "bank" end
    elseif object == sites.derelict or object == sites.wreck then
        if subtype == 0 then return "bank" end
    elseif object == sites.bank or object == sites.utopia or object == sites.crypt then
        return "bank"
    elseif object == sites.castaway then
        if subtype == 0 then return "guard" end
    elseif table.find(guardedSites, object) then
        return "guard"
    end
    return "other"
end

-- What the wild side of a battle guards. A leader whom it found on the way
-- does not change that.
local function around(battle: W.Battle): "guard" | "bank" | "chamber" | "other"
    if battle:player(1) or (battle.town and battle.town.owner) then return "other" end
    if battle.town then return encounter(sites.town, 0) end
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
    sites = sites, encounter = encounter, around = around, commander = commander, soldier = Combat.soldier,
    headStart = headStart, drawChance = drawChance,
})
