--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")

local U = C.creature
local utopia = 25

-- The rolled court decides which four dragons guard the site. Quantities
-- and treasure use the same level even if a previous rule changed the gold.
local courts = {
    {U.blackDragon, U.goldDragon, U.redDragon, U.greenDragon},
    {U.darknessDragon, U.diamondDragon, U.blackDragon, U.goldDragon},
    {U.dracolich, U.bloodDragon, U.ghostDragon, U.boneDragon},
    {U.azureDragon, U.crystalDragon, U.rustDragon, U.faerieDragon},
}

local function dragons(e: E.BankStock, r: E.BankStockResult)
    if e.object ~= utopia then return end
    local level = e.state + 1
    local court = courts[level]
    local counts: {number} = {}
    for i, unit in ipairs(court) do
        if not e.available[unit] then return end
        local count = G.measure("power", 0, {creature = unit, quantity = 1, level = level, high = 32767})
        if count == 0 then return end
        counts[i] = count
    end
    r.replace = true
    for i = 0, #r.guards - 1 do
        local guard = r.guards[i]
        guard.unit = court[i + 1] or -1
        guard.count = counts[i + 1] or 0
    end
    r.resources[C.resource.gold] = G.measure("reward", 0, {resource = C.resource.gold, quantity = 1, level = level})
end

-- Dragon Utopias suppress morale for every defending stack, including
-- reinforcements, even when the map author supplied a different army.
local function calm(battle: W.Battle, stack: W.Stack)
    local place = battle.place
    if stack.side == 1 and place and place.kind == utopia
        and (G.enabled("dragonmaster") or G.enabled("guard_growth")) then
        stack:mark(C.trait.noMorale, true)
    end
end

local function utopiaMorale(e: E.BattleSetup, _r: E.BattleSetupResult)
    for _, stack in ipairs(e.battle:stacks(1)) do calm(e.battle, stack) end
end

local function newcomer(e: E.StackEntered, _r: E.StackEnteredResult)
    calm(e.battle, e.stack)
end

return table.freeze({dragons = dragons, utopiaMorale = utopiaMorale, newcomer = newcomer})
