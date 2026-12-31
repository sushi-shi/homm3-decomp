--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")

local U = C.creature
local utopia = C.object.dragonUtopia

-- The stock that the game has drawn decides which four dragons guard the
-- site, how many of them and how much gold.
local courts = {
    {U.blackDragon, U.goldDragon, U.redDragon, U.greenDragon},
    {U.darknessDragon, U.diamondDragon, U.blackDragon, U.goldDragon},
    {U.dracolich, U.bloodDragon, U.ghostDragon, U.boneDragon},
    {U.azureDragon, U.crystalDragon, U.rustDragon, U.faerieDragon},
}

local function court(vault: W.Object)
    local level: C.Row = if vault.kind == utopia then vault.grade else 0
    local army = vault.guards
    if level == 0 or not army then return end
    local counts: {number} = {}
    for i, unit in ipairs(courts[level]) do
        local count = G.measure("power", 0, {of = "dragonmaster", creature = unit, quantity = 1, level = level, high = 32767})
        if count == 0 or not W.game:creature(unit) then return end
        counts[i] = count
    end
    for slot = 1, 7 do army:set(slot, courts[level][slot] or U.blackDragon, counts[slot] or 0) end
    vault:setPrize(C.resource.gold, G.measure("reward", 0, {
        of = "dragonmaster", resource = C.resource.gold, quantity = 1, level = level,
    }))
end

local function dragons(_: E.MapPrepared, _r: E.MapPreparedResult)
    for _, vault in ipairs(W.game:objects(utopia)) do court(vault) end
end

-- Dragon Utopias suppress morale for every defending stack, including
-- reinforcements, even when the map author supplied a different army.
local function calm(battle: W.Battle, stack: W.Stack)
    local place = battle.place
    if stack.side == C.side.defender and place and place.kind == utopia
        and (G.enabled("dragonmaster") or G.enabled("guard_growth")) then
        stack:mark(C.trait.noMorale, true)
    end
end

local function utopiaMorale(e: E.BattleSetup, _r: E.BattleSetupResult)
    for _, stack in ipairs(e.battle:stacks(C.side.defender)) do calm(e.battle, stack) end
end

local function newcomer(e: E.StackEntered, _r: E.StackEnteredResult)
    calm(e.battle, e.stack)
end

return table.freeze({court = court, dragons = dragons, utopiaMorale = utopiaMorale, newcomer = newcomer})
