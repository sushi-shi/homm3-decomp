--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local Policy = require("./roster_policy")
local Settlements = require("./settlements")
local Prices = require("./factions_rates")
local Origins = require("../heroes/hero_origins")

local unit, skill, resource, trait = C.creature, C.skill, C.resource, C.trait
local conflux = C.faction.conflux

-- The towns breed the new lines. The old creatures keep their upgrades.
local function configure(_: E.Configuring, _r: E.ConfiguringResult)
    if not Policy.neutralTown() then return end
    local function train(from: C.Creature, into: C.Creature)
        local creature = W.game:creature(from)
        if creature then creature:trainInto(into) end
    end
    for tier, line in ipairs(Settlements.lines) do
        W.game.rules:setLine(conflux, tier, line.basic, line.elite)
        train(line.basic, line.elite)
        train(line.original, line.improved)
    end
end

-- The messengers of the third dwelling breed and count like Griffins.
local function messenger(creature: W.Creature)
    local air = creature.id == unit.airMessenger
    local griffin = W.game:creature(if air then unit.royalGriffin else unit.griffin)
    if griffin then
        creature.fightValue = griffin.fightValue
        creature.worth = griffin.worth
        creature.growth = griffin.growth
        creature.hordeGrowth = griffin.hordeGrowth
    end
    creature.speed = if air then 8 else 5
    creature.attack = if air then 10 else 8
    creature.defense = 8
    creature.minDamage = if air then 4 else 3
    creature.maxDamage = if air then 6 else 5
    creature:grant(trait.flyingArmy, air)
    for _, id in ipairs({trait.immuneToMindSpells, trait.doubleWide, trait.hasExtendedAttack, trait.multiHeaded, trait.shootingArmy, trait.king1}) do
        creature:grant(id, false)
    end
end

local function settle(creature: W.Creature, level: number, basic: boolean)
    local id = creature.id
    creature.faction = conflux
    creature.tier = level
    if level ~= 3 then
        creature.growth = G.measure("growth", creature.growth, {rank = level, creature = id, low = 1, high = 255})
    end

    -- Morning training makes Rogues cost the same as Halflings.
    local shared = level == 1 and G.enabled("masters_of_life")
    if shared or id == unit.rogue or level == 3 or level == 7 then
        creature:setCost(resource.gold, G.measure("cost", creature:cost(resource.gold), {
            rank = if shared or basic then Prices.grade.basic else Prices.grade.upgraded,
            level = level, resource = resource.gold, creature = id, high = 1000000,
        }))
    end
    if level == 3 then
        messenger(creature)
    elseif id == unit.gorynych then
        creature:setCost(resource.mercury, 1)
    elseif id == unit.rustDragon then
        creature.minDamage = 30
        creature.speed = 15
        creature:setCost(resource.mercury, 5)
        creature:setCost(resource.sulfur, 0)
        local dragon = W.game:creature(unit.blackDragon)
        if dragon then
            creature.fightValue = G.measure("power", dragon.fightValue, {high = 1000000})
            creature.worth = G.measure("power", dragon.worth, {high = 1000000})
        end
    end
end

local function traits(_: E.Configuring, _r: E.ConfiguringResult)
    if not Policy.neutralTown() then return end
    for level, line in ipairs(Settlements.lines) do
        for _, id in ipairs({line.basic, line.elite}) do
            local creature = W.game:creature(id)
            if creature then settle(creature, level, id == line.basic) end
        end
    end
end

-- Before a rule that makes all creatures of the game tougher.
local health = {[unit.fireMessenger] = 30, [unit.airMessenger] = 30, [unit.rustDragon] = 300}
local function endurance(_: E.Configuring, _r: E.ConfiguringResult)
    for _, id in ipairs({unit.fireMessenger, unit.airMessenger, unit.rustDragon}) do
        local creature = W.game:creature(id)
        if creature then creature.health = health[id] end
    end
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local fire, air = W.game:creature(unit.fireMessenger), W.game:creature(unit.airMessenger)
    if fire then fire.ability = T.neutral_town.fireMessenger() end
    if air then air.ability = T.neutral_town.airMessenger() end
end

local function recruits(e: E.HeroTroops, r: E.HeroTroopsResult)
    local hero = e.hero
    if not hero or not Policy.neutralTown() or Origins.factionOf(hero.id) ~= C.faction.conflux then return end
    r.creature[0] = unit.halfling
    r.low[0] = 30
    r.high[0] = 45
    r.creature[1] = unit.boar
    r.low[1] = 2
    r.high[1] = 6
    r.creature[2] = unit.none
    r.low[2] = 0
    r.high[2] = 0
end

-- The settings of the map for its heroes follow.
local function start(_: E.MapRead, _: E.MapReadResult)
    if not Policy.neutralTown() then return end
    for id = C.hero.pasis, C.hero.grindan do
        local hero = W.game:hero(id)
        local army = if hero then hero.army else nil
        if not hero or not army then continue end
        if id == C.hero.erdamon then
            hero:setSkill(skill.battleTactics, 0)
            hero:setSkill(skill.estates, 0)
            hero:setSkill(skill.defense, C.mastery.advanced)
        end
        for _, troop in ipairs(army.troops) do
            for _, line in ipairs(Settlements.lines) do
                if troop.creature == line.original then troop:become(line.basic)
                elseif troop.creature == line.improved then troop:become(line.elite) end
            end
        end
    end
end

return table.freeze({
    configure = configure, traits = traits, endurance = endurance, describe = describe,
    recruits = recruits, start = start,
    -- The estimate of a battle knows the old troops.
    fight = Combat.tactical({unit.fireMessenger, unit.airMessenger, unit.rustDragon}),
})
