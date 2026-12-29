--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Policy = require("./roster_policy")
local Settlements = require("./settlements")

local unit, skill, resource = C.creature, C.skill, C.resource
local conflux = 8

-- The towns breed the new lines. The old creatures keep their upgrades.
local function configure(_: E.Configuring, _r: E.ConfiguringResult)
    if not Policy.neutralTown() then return end
    local function train(from: number, into: number)
        local creature = W.game:creature(from)
        if creature then creature:trainInto(into) end
    end
    for tier, line in ipairs(Settlements.lines) do
        W.game.rules:setLine(conflux, tier, line.basic, line.elite)
        train(line.basic, line.elite)
        train(line.original, line.improved)
    end
end

local function messenger(e: E.Creature, r: E.CreatureResult)
    local air = e.id == unit.airMessenger
    local griffin = e.original[if air then unit.royalGriffin else unit.griffin]
    r.fight = griffin.fight
    r.value = griffin.value
    r.growth = griffin.growth
    r.horde = griffin.horde
    r.speed = if air then 8 else 5
    r.attack = if air then 10 else 8
    r.defense = 8
    r.minDamage = if air then 4 else 3
    r.maxDamage = if air then 6 else 5
    r.flying = air
    r.mindImmune = false
    r.wide = false
    r.breath = false
    r.around = false
    r.shooter = false
    r.king = false
end

local function traits(e: E.Creature, r: E.CreatureResult)
    if not Policy.neutralTown() then return end
    for level, line in ipairs(Settlements.lines) do
        if e.id ~= line.basic and e.id ~= line.elite then continue end
        r.town = conflux
        r.tier = level - 1
        if level ~= 3 then
            r.growth = G.measure("growth", r.growth, {rank = level, creature = e.id, low = 1, high = 255})
        end

        -- Morning training makes Rogues cost the same as Halflings.
        local shared = level == 1 and G.enabled("masters_of_life")
        if shared or e.id == unit.rogue or level == 3 or level == 7 then
            r.cost[resource.gold] = G.measure("cost", r.cost[resource.gold], {
                rank = if shared or e.id == line.basic then 1 else 2,
                level = level, resource = resource.gold, creature = e.id, high = 1000000,
            })
        end
        if level == 3 then
            messenger(e, r)
        elseif e.id == unit.gorynych then
            r.cost[resource.mercury] = 1
        elseif e.id == unit.rustDragon then
            r.minDamage = 30
            r.speed = 15
            r.cost[resource.mercury] = 5
            r.cost[resource.sulfur] = 0
            local dragon = e.original[unit.blackDragon]
            r.fight = G.measure("power", dragon.fight, {high = 1000000})
            r.value = G.measure("power", dragon.value, {high = 1000000})
        end
        return
    end
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "creature" then return end
    if e.id == unit.fireMessenger then r.text = T.neutral_town.fireMessenger()
    elseif e.id == unit.airMessenger then r.text = T.neutral_town.airMessenger() end
end

local function recruits(e: E.HeroTroops, r: E.HeroTroopsResult)
    local hero = e.hero
    if not hero or not Policy.neutralTown() or hero.id < 128 or hero.id > 143 then return end
    r.creature[0] = unit.halfling
    r.low[0] = 30
    r.high[0] = 45
    r.creature[1] = unit.boar
    r.low[1] = 2
    r.high[1] = 6
    r.creature[2] = -1
    r.low[2] = 0
    r.high[2] = 0
end

-- The settings of the map for its heroes follow.
local function start(_: E.MapRead, _: E.MapReadResult)
    if not Policy.neutralTown() then return end
    for id = 128, 143 do
        local hero = W.game:hero(id)
        local army = if hero then hero.army else nil
        if not hero or not army then continue end
        if id == C.hero.erdamon then
            hero:setSkill(skill.tactics, 0)
            hero:setSkill(skill.estates, 0)
            hero:setSkill(skill.armorer, 2)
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
    configure = configure, traits = traits, describe = describe,
    recruits = recruits, start = start,
})
