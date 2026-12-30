--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local game = W.game
local Policy = require("./roster_policy")

local unit, resource = C.creature, C.resource
local rampart, conflux = C.faction.rampart, C.faction.conflux

-- A Castle adds fewer of the strongest than the usual two.
local function birds(_: E.Configuring, _r: E.ConfiguringResult)
    if Policy.birds() and not G.enabled("enhanced_monsters") then
        game.rules:slowCastle(conflux, 7, G.measure("growth", 0, {high = 50}))
    end
end

-- A Hill Fort also trains the dragons back. Doing it everywhere would let
-- upgrades run in a circle.
local function dragons(_: E.Configuring, _r: E.ConfiguringResult)
    if not Policy.rampartDragons() then return end
    game.rules:setLine(rampart, 7, unit.faerieDragon, unit.diamondDragon)
    game.rules:slowCastle(rampart, 7, G.measure("growth", 0, {high = 50}))
    local diamond = game:creature(unit.diamondDragon)
    if diamond and not G.enabled("enhanced_monsters") then diamond:retrain(unit.faerieDragon, false) end
end

-- What a Hill Fort offers for creatures that have no upgrade.
local function exchanges(_: E.Configuring, _r: E.ConfiguringResult)
    if Policy.neutralTown() then return end
    local function offer(from: number, into: number, free: boolean)
        local creature = game:creature(from)
        if creature and game:creature(into) then creature:retrain(into, free) end
    end
    offer(unit.masterGremlin, unit.halfling, false)
    if Policy.rampartDragons() then return end
    offer(unit.crystalDragon, unit.faerieDragon, true)
    offer(unit.faerieDragon, unit.rustDragon, true)
end

local function dragonTraits(_: E.Configuring, _r: E.ConfiguringResult)
    if not Policy.rampartDragons() then return end
    local enhanced = G.enabled("enhanced_monsters")
    for grade, id in ipairs({unit.faerieDragon, unit.diamondDragon}) do
        local dragon = game:creature(id)
        if not dragon then continue end
        dragon.tier = 7
        if enhanced then
            if id == unit.faerieDragon then
                dragon:setCost(resource.gems, 0)
                dragon:setCost(resource.crystal, 8)
            end
            continue
        end
        -- Only positive differences are charged, so each direction can cost
        -- a different resource.
        for kind = resource.wood, resource.gold do
            local price = 0
            if kind == resource.crystal or kind == resource.gold then
                price = G.measure("cost", 0, {rank = grade, resource = kind, creature = id, low = 1, high = 1000000})
            end
            dragon:setCost(kind, price)
        end
    end
end

local function dragonExchange(e: E.TrainingOffered, r: E.TrainingOfferedResult)
    if r.target < 0 and e.creature and e.creature.id == unit.diamondDragon and e.town and e.town.faction == rampart
        and not G.enabled("enhanced_monsters") then
        r.target = unit.faerieDragon
    end
end

-- Inferno Muster already supplies the shared changes when enabled.
type Change = {
    attack: number?, defense: number?, health: number?, speed: number?, maxDamage: number?, shots: number?,
    growth: number?, gold: number?,
}
local function raise(id: number, by: Change)
    local creature = game:creature(id)
    if not creature then return end
    if by.attack then creature.attack = math.min(1000, creature.attack + by.attack) end
    if by.defense then creature.defense = math.min(1000, creature.defense + by.defense) end
    if by.health then creature.health = math.clamp(creature.health + by.health, 1, 1000000) end
    if by.speed then creature.speed = math.min(1000, creature.speed + by.speed) end
    if by.maxDamage then
        creature.maxDamage = math.clamp(creature.maxDamage + by.maxDamage, creature.minDamage, 1000)
    end
    if by.shots then creature.shots = math.max(0, creature.shots + by.shots) end
    if by.growth then creature.growth = math.min(1000, creature.growth + by.growth) end
    if by.gold then
        creature:setCost(resource.gold, math.clamp(creature:cost(resource.gold) + by.gold, 0, 1000000))
    end
end

local function balance(_: E.Configuring, _r: E.ConfiguringResult)
    local inferno, enhanced = not G.enabled("inferno_muster"), G.enabled("enhanced_monsters")
    if not Policy.neutralTown() then raise(unit.halfling, {defense = 2, shots = -10, speed = 1, maxDamage = -1}) end
    raise(unit.advancedLizardman, {maxDamage = -2})
    if inferno then
        raise(unit.hellHound, {growth = 1})
        raise(unit.cerberus, {growth = 1})
        raise(unit.efreetSultan, {defense = 1, health = 10, gold = 50})
    end
    if enhanced then return end
    if inferno then
        raise(unit.imp, {growth = 5})
        raise(unit.familiar, {growth = 5})
        raise(unit.pitFoe, {gold = -25})
        raise(unit.archDevil, {gold = -600})
    end
    raise(unit.gog, {defense = 1, health = 2, gold = 10})
    raise(unit.magog, {defense = 1, health = 2, maxDamage = 1})
    local magog = game:creature(unit.magog)
    if magog then magog:grant(C.trait.twoAttacks, true) end
    raise(unit.dualHornedDemon, {health = 5, maxDamage = 1, gold = 20})
    raise(unit.wyvernMonarch, {attack = 2, defense = 1})
    raise(unit.chaosHydra, {attack = 2, health = 50, speed = 2, gold = 500})
    if not Policy.birds() then raise(unit.phoenix, {health = -50}) end
end

-- After a rule that toughens all creatures by a percentage, which counts what
-- the game gives them.
local function lizards(_: E.Configuring, _r: E.ConfiguringResult)
    local lizard = game:creature(unit.advancedLizardman)
    if not lizard then return end
    lizard.attack = math.max(0, lizard.attack - 1)
    lizard.defense = math.max(0, lizard.defense - 2)
    lizard:setCost(resource.gold, lizard:cost(resource.gold) + 20)
end

local function doubleShot(_: E.Configuring, _r: E.ConfiguringResult)
    local lizard, magog = game:creature(unit.advancedLizardman), game:creature(unit.magog)
    local note = " " .. T.rebalanced_factions.doubleShot()
    if lizard then lizard.ability ..= note end
    if magog and not G.enabled("enhanced_monsters") then magog.ability ..= note end
end

-- Every Monday the monarchs gain what the week adds to the one before.
local function mature(_: E.DayStarted, _r: E.DayStartedResult)
    if game.weekday ~= C.weekday.monday or G.enabled("enhanced_monsters") then return end
    local monarch = game:creature(unit.wyvernMonarch)
    if not monarch then return end
    local week = 1 + (game.day - 1) // 7
    local function gain(stat: "health" | "cost"): number
        local function total(rank: number): number
            return if rank < 1 then 0 else G.measure(stat, 0, {rank = rank, high = 1000000})
        end
        return total(week) - total(week - 1)
    end
    local hp, gold = gain("health"), gain("cost")
    if hp ~= 0 then monarch.health += hp end
    if gold ~= 0 then monarch:raiseCost(resource.gold, gold) end
end

return table.freeze({
    birds = birds, dragons = dragons, dragonTraits = dragonTraits, dragonExchange = dragonExchange,
    balance = balance, lizards = lizards, doubleShot = doubleShot, mature = mature, exchanges = exchanges,
    fight = Combat.tactical({unit.advancedLizardman}),
})
