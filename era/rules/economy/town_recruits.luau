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
    local plain = creature.tier - 1
    local better = plain + 7
    for _, town in ipairs(towns) do
        if town.faction ~= creature.faction then continue end
        if unit ~= town:unit(plain) and unit ~= town:unit(better) then continue end
        local place = if town:has(C.building.upgradedDwelling1 + plain) then better
            elseif town:has(C.building.dwelling1 + plain) and unit == town:unit(plain) then plain
            else nil
        if place then
            if town:setRecruits(place, town:recruits(place) + count) then dwelling:setRecruits(slot, 0) end
            return
        end
    end
end

local function mobilize(e: E.TurnStarted, _: E.TurnStartedResult)
    local player, game = e.player, W.game
    if not player or game.weekday ~= G.measure("duration", 0, {low = 1, high = 7}) then return end
    local towns = player.towns
    if #towns == 0 then return end
    local dragon = game:creature(C.creature.bloodDragon)
    local ceiling = G.measure("limit", if dragon then dragon.fightValue else -1)
    for _, kind in ipairs({C.object.creatureGenerator1, C.object.creatureGenerator4}) do
        for _, dwelling in ipairs(game:objects(kind)) do
            if dwelling.owner ~= player then continue end
            for slot = 0, 3 do send(dwelling, slot, towns, ceiling) end
        end
    end
end

local function curriculum(_e: E.FactionSetup, r: E.FactionSetupResult)
    if G.enabled("town_estates") then r.options.estates = true end
    if G.enabled("estate_income") then r.options.estatesII = true end
    if G.enabled("daily_learning") then r.options.learning = true end
end

return table.freeze({ mobilize = mobilize, curriculum = curriculum })
