--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local game = W.game
local Policy = require("./roster_policy")

local unit, resource = C.creature, C.resource
local rampart, conflux = 1, 8

local function birdGrowth(e: E.TownRoster, r: E.TownRosterResult)
    if e.town == conflux and e.tier == 6 and r.basic == unit.firebird and r.upgrade == unit.phoenix
        and not G.enabled("enhanced_monsters") then
        r.castleReduction = G.measure("growth", 0, {high = 50})
    end
end

local function dragonRoster(e: E.TownRoster, r: E.TownRosterResult)
    if not e.expanded or e.town ~= rampart or e.tier ~= 6 then return end
    r.basic = unit.faerieDragon
    r.upgrade = unit.diamondDragon
    r.castleReduction = G.measure("growth", 0, {high = 50})
end

local function dragonTraits(e: E.Creature, r: E.CreatureResult)
    if not Policy.rampartDragons() or (e.id ~= unit.faerieDragon and e.id ~= unit.diamondDragon) then return end
    r.tier = 6
    if e.id == unit.faerieDragon then r.cost[resource.gems] = 0 end
    if G.enabled("enhanced_monsters") then
        if e.id == unit.faerieDragon then r.cost[resource.crystal] = 8 end
        return
    end

    -- Only positive differences are charged, so each direction can cost
    -- a different resource.
    local grade = if e.id == unit.faerieDragon then 1 else 2
    for i = 0, #r.cost - 1 do
        if i == resource.crystal or i == resource.gold then
            r.cost[i] = G.measure("cost", 0, {rank = grade, resource = i, creature = e.id, low = 1, high = 1000000})
        else
            r.cost[i] = 0
        end
    end
end

-- Allow the reverse exchange only at the two training venues. Adding it
-- to the world's upgrade paths would create a cycle.
local function dragonFort(e: E.HillFort, r: E.HillFortResult)
    if Policy.rampartDragons() and not e.mapSetup and not e.elsewhere and not G.enabled("enhanced_monsters")
        and e.creature == unit.diamondDragon then
        r.upgrade = unit.faerieDragon
    end
end

local function dragonExchange(e: E.TrainingOffered, r: E.TrainingOfferedResult)
    if r.target < 0 and e.creature and e.creature.id == unit.diamondDragon and e.town and e.town.faction == rampart
        and not G.enabled("enhanced_monsters") then
        r.target = unit.faerieDragon
    end
end

-- Inferno Muster already supplies the shared changes when enabled.
local function balance(e: E.Creature, r: E.CreatureResult)
    local inferno = not G.enabled("inferno_muster")
    local enhanced = G.enabled("enhanced_monsters")
    local id = e.id
    local gold = resource.gold
    if id == unit.halfling then
        if Policy.neutralTown() then return end
        r.defense = math.min(1000, r.defense + 2)
        r.shots = math.max(0, r.shots - 10)
        r.speed = math.min(1000, r.speed + 1)
        r.maxDamage = math.max(r.minDamage, r.maxDamage - 1)
    elseif id == unit.imp or id == unit.familiar then
        if inferno and not enhanced then r.growth = math.min(1000, r.growth + 5) end
    elseif id == unit.gog or id == unit.magog then
        if enhanced then return end
        r.defense = math.min(1000, r.defense + 1)
        r.hitPoints = math.min(1000000, r.hitPoints + 2)
        if id == unit.gog then
            r.cost[gold] = math.min(1000000, r.cost[gold] + 10)
        else
            r.maxDamage = math.min(1000, r.maxDamage + 1)
            r.twice = true
        end
    elseif id == unit.hellHound or id == unit.cerberus then
        if inferno then r.growth = math.min(1000, r.growth + 1) end
    elseif id == unit.hornedDemon then
        if enhanced then return end
        r.hitPoints = math.min(1000000, r.hitPoints + 5)
        r.maxDamage = math.min(1000, r.maxDamage + 1)
        r.cost[gold] = math.min(1000000, r.cost[gold] + 20)
    elseif id == unit.pitLord or id == unit.archDevil then
        if inferno and not enhanced then
            local discount = if id == unit.pitLord then 25 else 600
            r.cost[gold] = math.max(0, r.cost[gold] - discount)
        end
    elseif id == unit.efreetSultan then
        if not inferno then return end
        r.defense = math.min(1000, r.defense + 1)
        r.hitPoints = math.min(1000000, r.hitPoints + 10)
        r.cost[gold] = math.min(1000000, r.cost[gold] + 50)
    elseif id == unit.lizardWarrior then
        r.maxDamage = math.max(r.minDamage, r.maxDamage - 2)
    elseif id == unit.wyvernMonarch then
        if enhanced then return end
        r.attack = math.min(1000, r.attack + 2)
        r.defense = math.min(1000, r.defense + 1)
    elseif id == unit.chaosHydra then
        if enhanced then return end
        r.attack = math.min(1000, r.attack + 2)
        r.hitPoints = math.min(1000000, r.hitPoints + 50)
        r.speed = math.min(1000, r.speed + 2)
        r.cost[gold] = math.min(1000000, r.cost[gold] + 500)
    elseif id == unit.phoenix and not enhanced and not Policy.birds() then
        r.hitPoints = math.max(1, r.hitPoints - 50)
    end
end

local function doubleShot(e: E.Description, r: E.DescriptionResult)
    if e.kind == "creature" and (e.id == unit.lizardWarrior or
        (e.id == unit.magog and not G.enabled("enhanced_monsters"))) then
        r.text ..= " " .. T.rebalanced_factions.doubleShot()
    end
end

-- Every Monday the monarchs gain what the week adds to the one before.
local function mature(_: E.DayStarted, _r: E.DayStartedResult)
    if game.weekday ~= 1 or G.enabled("enhanced_monsters") then return end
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

local function exchanges(e: E.HillFort, r: E.HillFortResult)
    if e.mapSetup or e.elsewhere or Policy.neutralTown() or r.upgrade >= 0 then return end
    if e.creature == unit.masterGremlin then r.upgrade = unit.halfling end
    if Policy.rampartDragons() then return end
    if e.creature == unit.crystalDragon or e.creature == unit.faerieDragon then
        r.upgrade = if e.creature == unit.crystalDragon then unit.faerieDragon else unit.rustDragon
        r.free = true
    end
end

return table.freeze({
    birdGrowth = birdGrowth, dragonRoster = dragonRoster,
    dragonTraits = dragonTraits, dragonFort = dragonFort, dragonExchange = dragonExchange,
    balance = balance, doubleShot = doubleShot, mature = mature, exchanges = exchanges,
})
