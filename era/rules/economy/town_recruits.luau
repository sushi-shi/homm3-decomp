--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")

-- Send one group to the first town that builds its kind. A full town
-- leaves the entire group at the dwelling.
local function send(dwelling: W.Object, slot: number, towns: {W.Town}, ceiling: number)
    local count, unit = dwelling:recruits(slot), dwelling:unit(slot)
    local creature = W.game:creature(unit)
    if count <= 0 or not creature or creature.tier < 1 or creature.tier > 7 then return end
    if creature.fightValue >= ceiling then return end
    local plain: C.TownDwelling = creature.tier - 1
    local better: C.TownDwelling = plain + C.townDwelling.upgraded1
    for _, town in ipairs(towns) do
        if town.faction ~= creature.faction then continue end
        if unit ~= town:unit(plain) and unit ~= town:unit(better) then continue end
        local place = if town:has(C.building.dwelling0Upg + plain) then better
            elseif town:has(C.building.dwelling0 + plain) and unit == town:unit(plain) then plain
            else nil
        if place then
            if town:setRecruits(place, town:recruits(place) + count) then dwelling:setRecruits(slot, 0) end
            return
        end
    end
end

-- The fighting value of a Blood Dragon, if the game has one.
export type Strength = number
local strength = table.freeze({unknown = -1})

local function mobilize(e: E.TurnStarted, _: E.TurnStartedResult)
    local player, game = e.player, W.game
    if not player
        or game.weekday ~= G.measure("duration", 0, {low = C.weekday.monday, high = C.weekday.sunday}) then return end
    local towns = player.towns
    if #towns == 0 then return end
    local dragon = game:creature(C.creature.bloodDragon)
    local ceiling = G.measure("limit", if dragon then dragon.fightValue else strength.unknown)
    for _, kind in ipairs({C.object.creatureGenerator1, C.object.creatureGenerator4}) do
        for _, dwelling in ipairs(game:objects(kind)) do
            if dwelling.owner ~= player then continue end
            for slot = 0, 3 do send(dwelling, slot, towns, ceiling) end
        end
    end
end

return table.freeze({ strength = strength, mobilize = mobilize, })
