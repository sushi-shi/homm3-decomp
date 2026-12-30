--!strict
-- What features change in the numbers of creatures. The percentages of
-- Battle Extender go by the creature's own numbers, so `toughen` runs before
-- the others add to them, and what multiplies the sum, `outlast`, after them.
local E = require("../api/events")
local C = require("../api/catalog")
local W = require("../api/world")
local Combat = require("../api/combat")
local unit, resource = C.creature, C.resource

local function soldiers(change: (W.Creature) -> ())
    for id = 0, unit.dracolich do
        local creature = if Combat.soldier(id) then W.game:creature(id) else nil
        if creature then change(creature) end
    end
end

local function toughen(_: E.Configuring, _r: E.ConfiguringResult)
    soldiers(function(creature: W.Creature)
        creature.defense = math.min(255, creature.defense + 1 + 3 * creature.defense // 10)
        creature.speed = math.clamp(creature.speed + 1 + -3 * creature.speed // 10, 1, 99)
    end)
end

-- Units of a resource that one recruit costs at least.
type Bill = {read resource: C.Resource, read amount: number}
local bills: {[C.Creature]: Bill} = {
    [unit.champion] = {resource = resource.ore, amount = 2},
    [unit.warUnicorn] = {resource = resource.gems, amount = 1},
    [unit.nagaGuardian] = {resource = resource.mercury, amount = 1},
    [unit.efreetSultan] = {resource = resource.sulfur, amount = 1},
    [unit.blackLord] = {resource = resource.crystal, amount = 1},
    [unit.scorpicore] = {resource = resource.crystal, amount = 1},
    [unit.cyclopsLord] = {resource = resource.gems, amount = 1},
    [unit.wyvernMonarch] = {resource = resource.mercury, amount = 1},
    [unit.magicElemental] = {resource = resource.sulfur, amount = 1},
}

-- The first tier has 1.6 times its health, the seventh as much as before.
local function outlast(_: E.Configuring, _r: E.ConfiguringResult)
    soldiers(function(creature: W.Creature)
        creature.health = math.clamp(creature.health * (17 - creature.tier) // 10, 1, 1000000)
        creature.shots = creature.shots * 3 // 4
        local bill = bills[creature.id]
        if bill then creature:setCost(bill.resource, math.max(bill.amount, creature:cost(bill.resource))) end
    end)
end

type Change = {defense: number?, health: number?, growth: number?, gold: number?}
local function adjust(units: {C.Creature}, change: Change)
    for _, id in ipairs(units) do
        local creature = W.game:creature(id)
        if not creature then continue end
        if change.defense then creature.defense = math.clamp(creature.defense + change.defense, 0, 255) end
        if change.health then creature.health = math.clamp(creature.health + change.health, 1, 1000000) end
        if change.growth then creature.growth = math.clamp(creature.growth + change.growth, 1, 255) end
        if change.gold then
            creature:setCost(resource.gold, math.clamp(creature:cost(resource.gold) + change.gold, 0, 1000000))
        end
    end
end

local function conflux(_: E.Configuring, _r: E.ConfiguringResult)
    adjust({unit.pixie, unit.sprite}, {growth = -5})
    adjust({unit.airElemental, unit.stormElemental, unit.waterElemental, unit.iceElemental}, {growth = -1})
    adjust({unit.earthElemental, unit.magmaElemental}, {growth = 1})
end

local function inferno(_: E.Configuring, _r: E.ConfiguringResult)
    adjust({unit.imp, unit.familiar}, {growth = 5})
    adjust({unit.hellHound, unit.cerberus}, {growth = 1})
    adjust({unit.efreetSultan}, {defense = 1, health = 10, gold = 50})
    adjust({unit.pitFoe}, {gold = -25})
    adjust({unit.archDevil}, {gold = -600})
end

-- Wights give up a third of their health and Wraiths a sixth, rounded so that
-- whole parts are left.
local function spectral(_: E.Configuring, _r: E.ConfiguringResult)
    local wight, wraith = W.game:creature(unit.wight), W.game:creature(unit.wraith)
    if wight then wight.health = math.max(1, wight.health // 3 * 2) end
    if wraith then wraith.health = math.max(1, wraith.health // 6 * 5) end
end

return table.freeze({
    toughen = toughen, outlast = outlast, conflux = conflux, inferno = inferno, spectral = spectral,
})
