--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Origins = require("../heroes/hero_origins")

local unit = C.creature

-- Third stack by hero, with minimum and maximum headcounts.
type Company = {C.Amount | C.Creature}
local knights: {Company} = {
    {unit.heavyCrossbowman, 1, 1}, {unit.heavyCrossbowman, 1, 2}, {unit.griffin, 1, 3}, {unit.waterElemental, 1, 3},
    {unit.halberdier, 1, 2}, {unit.halberdier, 2, 3}, {unit.lightCrossbowman, 1, 2}, {unit.halberdier, 1, 4},
}
local rangers: {Company} = {
    {unit.heavyCrossbowman, 1, 2}, {unit.battleDwarf, 4, 6}, {unit.woodElf, 1, 2}, {unit.treefolk, 1, 1},
    {unit.dwarf, 2, 4}, {unit.grandElf, 1, 1}, {unit.dwarf, 1, 4}, {unit.woodElf, 1, 1},
}

local function recruits(e: E.HeroTroops, r: E.HeroTroopsResult)
    if not e.hero or W.game.generated and G.enabled("balanced_army") then return end
    local hero = e.hero.id
    local function stack(slot: C.Amount, id: C.Creature, low: C.Amount, high: C.Amount)
        r.creature[slot] = id
        r.low[slot] = low
        r.high[slot] = high
    end

    local class = Origins.professionOf(hero)
    if class == C.profession.knight or class == C.profession.ranger then
        local row = if class == C.profession.knight then knights[hero + 1] else rangers[hero - C.hero.mephala + 1]
        stack(2, row[1], row[2], row[3])
    end
    if hero == C.hero.ufretin then
        stack(0, unit.battleDwarf, 5, 6)
        stack(1, unit.battleDwarf, 4, 6)
    elseif Origins.factionOf(hero) == C.faction.rampart and hero ~= C.hero.mephala then
        stack(0, unit.centaur, 13, 17)
        if hero == C.hero.ivor then stack(1, unit.woodElf, 2, 3) end
        if class == C.profession.druid then stack(2, unit.none, 0, 0) end
    elseif hero == C.hero.rugard then
        stack(2, unit.ironGolem, 1, 1)
    elseif hero == C.hero.straker then
        for i = 0, 2 do stack(i, unit.zombieLord, 4, 5) end
    elseif hero == C.hero.galThran or hero == C.hero.shakti then
        stack(1, unit.none, 0, 0)
        stack(2, unit.none, 0, 0)
    elseif hero == C.hero.bron then
        stack(1, unit.gnoll, 10, 15)
        stack(2, unit.gnoll, 10, 15)
    elseif hero == C.hero.oris then
        stack(0, unit.primitiveLizardman, 4, 5)
        stack(1, unit.primitiveLizardman, 3, 5)
        stack(2, unit.advancedLizardman, 1, 1)
    elseif hero == C.hero.voy then
        stack(2, unit.waterElemental, 1, 3)
    end
end

-- What the hero has in the seven places, and what the hero gets.
type Stack = {unit: C.Creature, count: C.Amount}
local function rearm(hero: C.Hero, army: {Stack})
    local function put(slot: C.Amount, id: C.Creature, count: C.Amount)
        army[slot + 1] = {unit = id, count = count}
    end

    local faction = Origins.factionOf(hero)
    for i = 0, 6 do
        local id, count = army[i + 1].unit, army[i + 1].count
        if faction == C.faction.rampart then
            if id == unit.dwarf then put(i, if hero == C.hero.ufretin then unit.battleDwarf else unit.centaur, 5) end
            if id == unit.woodElf then put(i, unit.centaur, 10) end
        elseif faction == C.faction.tower and id == unit.stoneGolem then
            if hero == C.hero.rugard then put(i, unit.ironGolem, 2) else put(i, unit.stoneGargoyle, count) end
        elseif faction == C.faction.inferno and G.enabled("enhanced_monsters") and id == unit.gog then
            put(i, unit.gog, 3)
        elseif faction == C.faction.necropolis and hero ~= C.hero.straker and id == unit.zombie then
            put(i, unit.wight, 3)
        elseif hero == C.hero.bron and id == unit.basilisk then
            put(i, unit.gnoll, 15)
        elseif hero == C.hero.oris and id == unit.primitiveLizardman then
            put(i, unit.gnoll, 12)
        end
    end

    if hero == C.hero.rislav then
        put(1, unit.lightCrossbowman, 5)
        put(2, unit.heavyCrossbowman, 1)
    elseif hero == C.hero.straker then
        put(0, unit.zombieLord, 5)
        put(1, unit.zombieLord, 4)
        put(2, unit.zombieLord, 5)
    elseif hero == C.hero.galThran then
        put(1, unit.none, 0)
        put(2, unit.none, 0)
    elseif hero == C.hero.shakti or hero == C.hero.gretchin then
        put(2, unit.none, 0)
    elseif hero == C.hero.drakon then
        put(2, unit.gnollMarauder, 1)
        put(3, unit.gnollMarauder, 1)
    elseif hero == C.hero.oris then
        put(2, unit.advancedLizardman, 1)
    end
end

-- A hero who would be left without any troops keeps the old ones.
local function startingArmies(_: E.MapRead, _: E.MapReadResult)
    if not W.game.generated or G.enabled("balanced_army") then return end
    for _, hero in ipairs(W.game.heroes) do
        local army = hero.army
        if not army then continue end
        local stacks: {Stack} = {}
        for i = 1, 7 do stacks[i] = {unit = unit.none, count = 0} end
        for _, troop in ipairs(army.troops) do stacks[troop.slot] = {unit = troop.creature, count = troop.count} end
        local before = table.clone(stacks)
        rearm(hero.id, stacks)
        local total = 0
        for _, stack in ipairs(stacks) do total += stack.count end
        if total == 0 and hero.owner then continue end
        for i, stack in ipairs(stacks) do
            if stack ~= before[i] then army:set(i, stack.unit, stack.count) end
        end
    end
end

return table.freeze({recruits = recruits, startingArmies = startingArmies})
