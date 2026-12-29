--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Policy = require("./roster_policy")

local unit, skill, resource = C.creature, C.skill, C.resource
local conflux = 8

-- Each line pairs the neutral dwelling and its upgrade with the old
-- Conflux dwelling. An elemental altar also counts as an old dwelling.
local lines = {
    {basic = unit.halfling, elite = unit.rogue, dwelling = 73, upgraded = 78,
        original = unit.pixie, improved = unit.sprite, site = 59, altar = -1},
    {basic = unit.boar, elite = unit.nomad, dwelling = 75, upgraded = 77,
        original = unit.airElemental, improved = unit.stormElemental, site = 69, altar = 7},
    {basic = unit.fireMessenger, elite = unit.airMessenger, dwelling = 16, upgraded = 7,
        original = unit.waterElemental, improved = unit.iceElemental, site = 72, altar = 47},
    {basic = unit.werewolf, elite = unit.troll, dwelling = 98, upgraded = 79,
        original = unit.fireElemental, improved = unit.energyElemental, site = 71, altar = 16},
    {basic = unit.sorceress, elite = unit.enchanter, dwelling = 97, upgraded = 66,
        original = unit.earthElemental, improved = unit.magmaElemental, site = 70, altar = 13},
    {basic = unit.hellSteed, elite = unit.nightmare, dwelling = 99, upgraded = 92,
        original = unit.psychicElemental, improved = unit.magicElemental, site = 60, altar = -1},
    {basic = unit.gorynych, elite = unit.rustDragon, dwelling = 91, upgraded = 65,
        original = unit.firebird, improved = unit.phoenix, site = 61, altar = -1},
}

local function roster(e: E.TownRoster, r: E.TownRosterResult)
    if not e.expanded or e.town ~= conflux then return end
    local line = lines[e.tier + 1]
    r.basic = line.basic
    r.upgrade = line.elite
    r.castleReduction = 0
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
    for level, line in ipairs(lines) do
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

local function fort(e: E.HillFort, r: E.HillFortResult)
    if not Policy.neutralTown() or e.mapSetup then return end
    for _, line in ipairs(lines) do
        if e.creature == line.basic then r.upgrade = line.elite end
        if e.creature == line.original then r.upgrade = line.improved end
    end
end

local function outpost(e: E.Settlement, r: E.SettlementResult)
    if not Policy.neutralTown() or e.site < 0 then return end
    for _, line in ipairs(lines) do
        local forward = e.site == line.site or e.site == line.altar
        -- Messenger dwellings reuse old altars, so they only convert forward.
        if not forward and (line.basic == unit.fireMessenger or
            (e.site ~= line.dwelling and e.site ~= line.upgraded)) then continue end
        local elite = G.enabled("upgraded_dwellings") and G.roll(0, 9999) < G.measure("chance", 0, {of = "upgraded_dwellings"})
        if forward then
            r.site = if elite then line.upgraded else line.dwelling
            r.unit = if elite then line.elite else line.basic
        else
            r.site = line.site
            r.unit = if elite then line.improved else line.original
        end
        return
    end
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
            for _, line in ipairs(lines) do
                if troop.creature == line.original then troop:become(line.basic)
                elseif troop.creature == line.improved then troop:become(line.elite) end
            end
        end
    end
end

return table.freeze({
    roster = roster, traits = traits, describe = describe,
    fort = fort, outpost = outpost, recruits = recruits, start = start,
})
