--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Draw = require("./world_draws")
local U, S, R = C.creature, C.skill, C.resource
local game = W.game

local function building(e: E.TownBan, r: E.TownBanResult)
    if not Draw.succeeds("random_starts", if e.human then 1 else 0, e.difficulty) then return end
    local pick = G.roll(0, 8)
    if pick == 0 then
        r.building = if e.town == 0 then 3 elseif e.town == 6 or e.town == 7 then 2 else 4
    elseif pick == 1 then
        r.building = if e.town == 7 then 22 else 15
    else
        r.building = 35 + pick
    end
end

-- Visit prohibitions leave compulsory routes, prisons and resources accessible.
local curses = {
    2, 4, 6, 10, 22, 23, 24, 25, 26, 28, 29, 30, 31, 32, 33, 34, 37,
    39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 50, 51, 52, 53, 55, 56, 57, 58, 59, 60, 61,
}
local penalties: {[number]: number} = {[2] = -1, [4] = 50, [6] = 3, [10] = 50}
local function burdens(e: E.Hindrance, r: E.HindranceResult)
    if not Draw.succeeds("random_starts", if e.human then 1 else 0, e.difficulty) then return end
    r.kind = curses[1 + G.roll(0, #curses - 1)]
    r.value = penalties[r.kind] or 0
    r.days = G.measure("duration", 0, {low = 1, high = 999})
end

local patrols: {[number]: {{number}}} = {
    [R.mercury] = {{U.gog, U.hellHound, U.imp}, {U.walkingDead, U.wight, U.skeleton}},
    [R.sulfur] = {{U.harpy, U.beholder, U.troglodyte}, {U.lizardman, U.serpentFly, U.gnoll}},
    [R.crystal] = {{U.dwarf, U.woodElf, U.centaur}, {U.wolfRider, U.orc, U.goblin}},
    [R.gems] = {{U.stoneGargoyle, U.stoneGolem, U.gremlin}, {U.archer, U.griffin, U.pikeman}},
    [R.gold] = {{U.stormElemental, U.sprite, U.iceElemental}, {U.rogue, U.halfling, U.nomad}},
}
-- A mine's subtype is its resource. An abandoned mine has another one.
local function mines(_: E.MapPrepared, _: E.MapPreparedResult)
    local size = math.max(1, game.size * game.layers // 32)
    for _, mine in ipairs(game:objects(C.object.mine)) do
        local army = mine.guards
        if not army or mine.owner or #army.troops > 0 then continue end
        local choices = patrols[mine.subtype]
        if not choices or not Draw.succeeds("guarded_mines") then continue end
        local guards = choices[1 + G.roll(0, 1)]
        local ranks = if mine.subtype == R.gold then {2, 3, 1} else {2, 1, 3}
        local counts: {number} = {}
        local complete = true
        for i, unit in ipairs(guards) do
            local minimum = G.measure("power", size, {rank = ranks[i], low = 1, high = 2147483647 // 6})
            counts[i] = math.min(1000000, G.roll(minimum, 2 * minimum))
            if not game:creature(unit) then complete = false end
        end
        -- A patrol takes post only when this game has all its creatures.
        if complete then
            for i, unit in ipairs(guards) do army:add(unit, counts[i]) end
        end
    end
end

local function growth(e: E.VaryGrowth, r: E.VaryGrowthResult)
    r.paired = true
    if e.growth >= 3 then
        r.growth = G.measure("growth", e.growth, {rank = G.roll(0, 10000), low = 1, high = 1000})
    end
end

local military = {S.archery, S.leadership, S.ballistics, S.tactics, S.artillery, S.offence, S.armorer, S.luck, S.firstAid}
local general = {S.pathfinding, S.logistics, S.scouting, S.diplomacy, S.navigation, S.eagleEye, S.estates, S.scholar, S.learning}
local magical = {S.wisdom, S.mysticism, S.airMagic, S.waterMagic, S.fireMagic, S.earthMagic, S.intelligence, S.sorcery, S.resistance}
local pools = {military, general, magical}

local function draw(pool: {number}, faction: number): number
    local skill = pool[1 + G.roll(0, #pool - 1)]
    if faction == 4 and (skill == S.leadership or skill == S.diplomacy or skill == S.wisdom) then
        return S.necromancy
    end
    return skill
end

local function training(e: E.StartSkills, r: E.StartSkillsResult)
    local pool = general
    if e.ability == 0 and e.subject >= 0 and e.subject < 28 then
        r.first = e.subject
        for _, group in ipairs(pools) do
            if table.find(group, e.subject) then pool = group end
        end
        if e.subject == S.necromancy then pool = magical end
    elseif e.ability == 1 or e.ability == 4 or e.ability == 6 then
        pool = military
        r.first = if e.unit == U.ballista then S.artillery
            elseif e.unit == U.firstAidTent then S.firstAid
            elseif e.ranged then S.archery
            elseif e.attack > e.defense then S.offence
            elseif e.attack < e.defense then S.armorer else S.tactics
    elseif e.ability == 3 then
        pool = magical
        r.first = if bit32.btest(e.schools, 4) then S.waterMagic
            elseif bit32.btest(e.schools, 2) then S.fireMagic
            elseif bit32.btest(e.schools, 1) then S.airMagic
            elseif bit32.btest(e.schools, 8) then S.earthMagic else draw(magical, e.faction)
    else
        r.first = draw(general, e.faction)
    end
    if G.enabled("mixed_skills") then pool = pools[1 + G.roll(0, 2)] end
    r.second = draw(pool, e.faction)
    r.book = r.first == S.scholar or r.second == S.scholar
end

return table.freeze({building = building, burdens = burdens, mines = mines, growth = growth, training = training})
