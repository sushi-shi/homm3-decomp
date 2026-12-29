--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")

local unit = C.creature

-- Third stack by hero, with minimum and maximum headcounts.
local knights = {
    {unit.marksman, 1, 1}, {unit.marksman, 1, 2}, {unit.griffin, 1, 3}, {unit.waterElemental, 1, 3},
    {unit.halberdier, 1, 2}, {unit.halberdier, 2, 3}, {unit.archer, 1, 2}, {unit.halberdier, 1, 4},
}
local rangers = {
    {unit.marksman, 1, 2}, {unit.battleDwarf, 4, 6}, {unit.woodElf, 1, 2}, {unit.dendroidGuard, 1, 1},
    {unit.dwarf, 2, 4}, {unit.grandElf, 1, 1}, {unit.dwarf, 1, 4}, {unit.woodElf, 1, 1},
}

local function recruits(e: E.Recruits, r: E.RecruitsResult)
    if e.random and G.enabled("balanced_army") then return end
    local hero = e.hero
    local function stack(slot: number, id: number, low: number, high: number)
        r.unit[slot] = id
        r.low[slot] = low
        r.high[slot] = high
    end

    if hero < 8 or (hero >= 16 and hero <= 23) then
        local row = if hero < 8 then knights[hero + 1] else rangers[hero - 16 + 1]
        stack(2, row[1], row[2], row[3])
    end
    if hero == C.hero.ufretin then
        stack(0, unit.battleDwarf, 5, 6)
        stack(1, unit.battleDwarf, 4, 6)
    elseif hero >= 18 and hero <= 31 then
        stack(0, unit.centaur, 13, 17)
        if hero == C.hero.ivor then stack(1, unit.woodElf, 2, 3) end
        if hero >= 24 then stack(2, -1, 0, 0) end
    elseif hero == C.hero.josephine then
        stack(2, unit.ironGolem, 1, 1)
    elseif hero == C.hero.straker then
        for i = 0, 2 do stack(i, unit.zombie, 4, 5) end
    elseif hero == C.hero.galthran or hero == C.hero.shakti then
        stack(1, -1, 0, 0)
        stack(2, -1, 0, 0)
    elseif hero == C.hero.bron then
        stack(1, unit.gnoll, 10, 15)
        stack(2, unit.gnoll, 10, 15)
    elseif hero == C.hero.wystan then
        stack(0, unit.lizardman, 4, 5)
        stack(1, unit.lizardman, 3, 5)
        stack(2, unit.lizardWarrior, 1, 1)
    elseif hero == C.hero.voy then
        stack(2, unit.waterElemental, 1, 3)
    end
end

local function startingArmy(e: E.HeroStart, r: E.HeroStartResult)
    if not e.loading or not e.random or G.enabled("balanced_army") then return end
    local hero = e.hero
    local function put(slot: number, id: number, count: number)
        r.unit[slot] = id
        r.count[slot] = count
    end

    for i = 0, #r.unit - 1 do
        local id = r.unit[i]
        if hero >= 16 and hero <= 31 then
            if id == unit.dwarf then put(i, if hero == C.hero.ufretin then unit.battleDwarf else unit.centaur, 5) end
            if id == unit.woodElf then put(i, unit.centaur, 10) end
        elseif hero >= 32 and hero <= 47 and id == unit.stoneGolem then
            if hero == C.hero.josephine then put(i, unit.ironGolem, 2) else r.unit[i] = unit.stoneGargoyle end
        elseif hero >= 48 and hero <= 63 and e.policy.enhanced and id == unit.gog then
            r.count[i] = 3
        elseif hero >= 65 and hero <= 79 and id == unit.walkingDead then
            put(i, unit.wight, 3)
        elseif hero == C.hero.bron and id == unit.basilisk then
            put(i, unit.gnoll, 15)
        elseif hero == C.hero.wystan and id == unit.lizardman then
            put(i, unit.gnoll, 12)
        end
    end

    if hero == C.hero.valeska then
        put(1, unit.archer, 5)
        put(2, unit.marksman, 1)
    elseif hero == C.hero.straker then
        put(0, unit.zombie, 5)
        put(1, unit.zombie, 4)
        put(2, unit.zombie, 5)
    elseif hero == C.hero.galthran then
        put(1, -1, 0)
        put(2, -1, 0)
    elseif hero == C.hero.shakti or hero == C.hero.gretchin then
        put(2, -1, 0)
    elseif hero == C.hero.drakon then
        put(2, unit.gnollMarauder, 1)
        put(3, unit.gnollMarauder, 1)
    elseif hero == C.hero.wystan then
        put(2, unit.lizardWarrior, 1)
    end
end

return table.freeze({recruits = recruits, startingArmy = startingArmy})
