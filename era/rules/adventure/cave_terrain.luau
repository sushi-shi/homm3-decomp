--!strict
-- The battles in the Adventure Cave: ten underground fields with their own
-- walls, starting places, guards and dangers.
local C = require("../api/catalog")
local E = require("../api/events")
local F = require("./quest_field")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").adventure_cave

local creature, spell = C.creature, C.spell

-- The fields of the cave: the fork behind its entrance, the camp of the rogues
-- and the chambers of the monsters.
export type Arena = number
local arena = table.freeze({
    none = 0, fork = 1, camp = 2, archers = 3, den = 4, maze = 5, graves = 6, vault = 7, sanctuary = 8, hive = 9,
    mirrors = 10,
})
-- The field of the battle that a hero fights in a cave, or 11 to 20 for its
-- harder form.
local trial = State.game("adventure_cave.trial") :: State.Global<Arena>

local function layout(): Arena
    local field = trial:get()
    return if field > 0 then 1 + (field - 1) % 10 else 0
end

local function fight(hero: W.Hero, unit: C.Creature, count: number, field: Arena): boolean
    trial:set(field)
    local won = hero:fight(unit, count)
    trial:set(0)
    return won
end

-- The fork, the rogue hideout, then the eight monster chambers.
-- Each pair gives an obstacle and its anchor on the 17 by 11 field.
local walls = {
    {
        {47, 36}, {47, 155}, {47, 146}, {46, 92}, {46, 178}, {45, 63}, {44, 43}, {44, 103},
        {20, 99}, {79, 160}, {45, 184}, {80, 14}, {46, 6}, {60, 51},
    },
    {
        {45, 18}, {46, 3}, {44, 38}, {46, 171}, {47, 173}, {40, 163}, {41, 77}, {55, 167},
        {42, 65}, {40, 99}, {43, 47}, {37, 154},
    },
    {{45, 18}, {42, 29}, {35, 86}, {35, 120}, {35, 92}, {35, 126}, {47, 182}},
    {{0, 69}, {3, 171}, {57, 105}, {3, 38}, {3, 160}, {1, 127}, {3, 96}, {57, 60}, {0, 11}, {3, 6}},
    {
        {79, 14}, {79, 15}, {79, 20}, {79, 21}, {79, 22}, {79, 23}, {79, 24}, {79, 25},
        {79, 26}, {79, 27}, {79, 28}, {79, 29}, {79, 32}, {79, 38}, {79, 49}, {79, 52},
        {79, 53}, {79, 54}, {79, 55}, {79, 58}, {79, 59}, {79, 60}, {79, 61}, {79, 62},
        {79, 63}, {79, 64}, {79, 81}, {79, 88}, {79, 89}, {79, 90}, {79, 91}, {79, 92},
        {79, 95}, {79, 96}, {79, 97}, {79, 98}, {79, 107}, {79, 114}, {79, 115}, {79, 120},
        {79, 121}, {79, 122}, {79, 125}, {79, 126}, {79, 127}, {79, 128}, {79, 129}, {79, 132},
        {79, 148}, {79, 149}, {79, 154}, {79, 155}, {79, 156}, {79, 157}, {79, 158}, {79, 159},
        {79, 160}, {79, 163}, {79, 166}, {79, 179}, {79, 180}, {79, 185},
    },
    {
        {64, 36}, {62, 103}, {62, 138}, {62, 173}, {61, 71}, {61, 124}, {61, 24}, {61, 143},
        {67, 158}, {61, 110}, {61, 59}, {69, 24}, {61, 78}, {61, 146}, {62, 165}, {66, 150},
        {62, 132}, {62, 99}, {61, 64}, {65, 28},
    },
    {
        {80, 8}, {80, 10}, {79, 25}, {79, 29}, {80, 42}, {80, 44}, {79, 65}, {80, 76}, {80, 78},
        {79, 93}, {79, 97}, {80, 110}, {80, 112}, {79, 133}, {80, 144}, {80, 146}, {79, 161},
        {79, 165}, {80, 178}, {80, 180},
    },
    {
        {57, 20}, {3, 106}, {38, 159}, {67, 160}, {23, 162}, {20, 179}, {2, 171}, {38, 74},
        {20, 27}, {20, 9}, {68, 24},
    },
    {
        {80, 43}, {53, 56}, {82, 78}, {53, 86}, {80, 105}, {81, 113}, {82, 139}, {79, 143},
        {53, 161}, {51, 18}, {81, 183}, {80, 171}, {80, 30},
    },
    {
        {75, 22}, {75, 23}, {75, 24}, {75, 25}, {75, 26}, {75, 38}, {75, 45}, {75, 46},
        {75, 47}, {75, 48}, {75, 49}, {75, 55}, {75, 56}, {75, 57}, {75, 58}, {75, 59},
        {75, 66}, {75, 71}, {75, 78}, {75, 79}, {75, 80}, {75, 81}, {75, 82}, {75, 88},
        {75, 89}, {75, 90}, {75, 91}, {75, 92}, {75, 99}, {75, 104}, {75, 111}, {75, 112},
        {75, 113}, {75, 114}, {75, 115}, {75, 121}, {75, 122}, {75, 123}, {75, 124}, {75, 125},
        {75, 132}, {75, 137}, {75, 144}, {75, 145}, {75, 146}, {75, 147}, {75, 148}, {75, 154},
        {75, 155}, {75, 156}, {75, 157}, {75, 158},
    },
}
local positions: {{C.Hex}} = {
    {57, 59, 90, 77, 125, 111, 127, 3, 133, 30, 137, 70, 164, 174},
    {36, 53, 69, 86, 103, 121, 138, 41, 58, 75, 93, 109, 127, 144},
    {96, 92, 88, 86, 90, 94, 98, 140, 39, 142, 41, 144, 43, 146},
    {21, 53, 56, 89, 121, 124, 157, 31, 48, 65, 82, 116, 133, 150},
    {1, 35, 69, 86, 103, 137, 171, 80, 31, 147, 47, 131, 48, 164},
    {89, 57, 125, 93, 61, 129, 97, 42, 162, 131, 56, 160, 63, 123},
    {1, 35, 69, 86, 103, 137, 171, 94, 26, 162, 96, 28, 164, 95},
    {35, 52, 69, 86, 103, 120, 137, 31, 167, 99, 66, 134, 64, 132},
    {74, 76, 91, 93, 95, 108, 110, 57, 59, 61, 90, 97, 125, 129},
    {39, 72, 105, 138, 130, 97, 64, 42, 75, 108, 141, 128, 95, 62},
}
-- Guards who come once the troops are arranged.
type Wave = {unit: C.Creature, count: number, hexes: {number}}
local arrivals: {[Arena]: {Wave}} = {
    [1] = {{unit = C.creature.troglodyte, count = 10, hexes = {4, 31, 48, 173, 165}}},
    [2] = {{unit = C.creature.rogue, count = 10, hexes = {60, 95, 129, 110, 80, 47, 133, 148}}},
    [7] = {
        {unit = C.creature.goldGolem, count = 10, hexes = {27, 163}},
        {unit = C.creature.archMage, count = 90, hexes = {99}},
    },
    [9] = {
        {unit = C.creature.familiar, count = 25, hexes = {58, 60, 73, 78, 107, 112, 126, 127, 128}},
        {unit = C.creature.magog, count = 30, hexes = {38, 45, 164}},
    },
}
-- Land Mines for the archers and Quicksand for the Liches.
local mines = {40, 42, 82, 83, 116, 117, 141, 143, 145, 57, 58, 59, 60, 124, 125, 126, 127, 128, 129}
local sand = {76, 77, 93, 94, 95, 110, 111}

local function descend(e: E.FieldChosen, r: E.FieldChosenResult)
    if trial:get() == 0 then return end
    r.terrain = C.terrain.subterranean
    if e.ground == C.ground.coast then r.ground = -1 end
    r.picture = "CmBkSub.pcx"
    r.machines = false
end

local function furnish(e: E.FieldLaid, r: E.FieldLaidResult)
    local field = layout()
    if field == 0 then return end
    r.own = true
    r.tactics = false
    for _, wall in ipairs(walls[field]) do e.battle:obstruct(wall[1], wall[2]) end
end

-- The guards stand in seven groups. In the mirror chamber each is as large
-- as the group of the hero that it faces.
local function muster(e: E.HeroFights, _: E.HeroFightsResult)
    local field = layout()
    local first = e.foe.troops[1]
    if field == 0 or not first then return end
    local unit, total = first.creature, 0
    for _, troop in ipairs(e.foe.troops) do total += troop.count end
    local counts: {number} = table.create(7, 0)
    if field == arena.mirrors then
        for _, troop in ipairs(e.hero.army.troops) do counts[troop.slot] = troop.count end
    else
        for i = 1, 7 do counts[i] = total // 7 + (if i <= total % 7 then 1 else 0) end
    end
    for i, count in ipairs(counts) do e.foe:set(i, unit, math.max(1, count)) end
end

-- A stack stands at home if that is free and else as near to it as it can.
export type Turn = number
local turn = table.freeze({home = 1, nearby = 2})
-- No stack stands on the first hex, so its number says that there is no place.
export type Position = number
local position = table.freeze({none = 0})

-- Positions are the rear hexes, with the other half facing the enemy.
-- Left  [rear][+] --->       <--- [-][rear]  Right
-- Give every stack its legal home before relocating displaced stacks.
local function arrange(battle: W.Battle, field: Arena)
    local used: {[number]: boolean} = {}
    local troops: {[number]: W.Stack} = {}
    for side = 0, 1 do
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.slot > 0 then
                troops[7 * side + stack.slot] = stack
            elseif stack.alive then
                used[stack.hex] = true
                used[stack.front] = true
            end
        end
    end
    local function free(hex: number): boolean
        return hex > 0 and hex < 186 and hex % 17 ~= 0 and hex % 17 ~= 16 and not used[hex]
    end
    local plan: {[number]: Position} = {}
    for pass: Turn = 1, 2 do
        for i, home in ipairs(positions[field]) do
            local stack = troops[i]
            if not stack or plan[i] then continue end
            local step = if not stack:is(C.trait.doubleWide) then 0 elseif i <= 7 then 1 else -1
            local place: Position = 0
            if free(home) and free(home + step) then
                place = home
            elseif pass == 1 then
                continue
            else
                local best = math.huge
                for hex = 1, 185 do
                    if not free(hex) or not free(hex + step) then continue end
                    local dx = 2 * (hex % 17 - home % 17) + home // 17 % 2 - hex // 17 % 2
                    local dy = hex // 17 - home // 17
                    local distance = dx * dx + 3 * dy * dy
                    if distance < best then best, place = distance, hex end
                end
            end
            if place == 0 then return end
            plan[i] = place
            used[place] = true
            used[place + step] = true
        end
    end
    local places: {number} = {}
    for i = 1, 14 do
        local stack, place = troops[i], plan[i]
        if stack and place then
            table.insert(places, stack.id)
            table.insert(places, place)
        end
    end
    battle:arrange(places)
end

local function assemble(e: E.BattleSetup, _: E.BattleSetupResult)
    local field = layout()
    if field > 0 then arrange(e.battle, field) end
end

-- The strongest of the hero's stacks that a Basilisk could petrify, the one
-- nearest to the guards among equals.
local function prey(battle: W.Battle): W.Stack?
    local chosen: W.Stack? = nil
    local most, nearest = -1, math.huge
    for _, stack in ipairs(battle:stacks(0)) do
        local kind = W.game:creature(stack.creature)
        if not kind or not stack.alive or stack.control ~= 0 or stack:is(C.trait.catapult)
            or not stack:accepts(spell.stoneGaze, 1) then continue end
        local worth, distance = math.max(1, kind.fightValue) * stack.count, F.distance(F.homes[1], stack.hex)
        if worth > most or (worth == most and distance < nearest) then
            chosen, most, nearest = stack, worth, distance
        end
    end
    return chosen
end

local function begin(e: E.BattleStarted, _: E.BattleStartedResult)
    local field, battle = layout(), e.battle
    if field == 0 then return end
    for _, wave in ipairs(arrivals[field] or {}) do
        for _, hex in ipairs(wave.hexes) do F.post(battle, 1, wave.unit, wave.count, hex, 19) end
    end
    local first = battle:stacks(1)[1]
    if first and field == arena.archers then
        for _, hex in ipairs(mines) do first:trap(spell.landMine, hex) end
    elseif first and field == arena.sanctuary then
        for _, hex in ipairs(sand) do first:trap(spell.quicksand, hex) end
    elseif field == arena.den then
        local victim = prey(battle)
        if victim then
            victim:affect(spell.stoneGaze, 2, 1)
            W.ui:log(victim.name .. "   Petrified")
        end
    end
end

-- The last guard of a kind that still stands.
local function guard(battle: W.Battle, unit: C.Creature): W.Stack?
    local last: W.Stack? = nil
    for _, stack in ipairs(battle:stacks(1)) do
        if stack.alive and stack.creature == unit then last = stack end
    end
    return last
end

-- The dangers of the place, once a round.
local function threaten(e: E.RoundStarted, _: E.RoundStartedResult)
    local field, battle = layout(), e.battle
    if field == 0 then return end
    local round, harder = battle.round, trial:get() > 10
    local party: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(0)) do
        if stack.alive then table.insert(party, stack) end
    end
    if field == arena.archers and harder and round > 1 then
        local archer = guard(battle, creature.sharpshooter)
        if not archer then return end
        for _, hex in ipairs({63, 148}) do archer:cast(spell.fireWall, hex, 1, 1) end
    elseif field == arena.den and round == 2 then
        local basilisk = guard(battle, creature.greaterBasilisk)
        if basilisk then
            basilisk:activate()
            for _, stack in ipairs(party) do
                if stack.alive then stack:affect(spell.stoneGaze, 3, 0) end
            end
            if not battle.quick then W.ui:sound("PARALYZE.wav") end
        end
        -- Crusaders come to the rescue.
        F.join(battle, 0, creature.crusader, 30)
    elseif field == arena.graves and round >= 2 and round <= 5 and W.game:creature(creature.ghost) then
        F.join(battle, 1, creature.ghost, 30)
    elseif field == arena.vault then
        local mage = guard(battle, creature.archMage)
        if round == 1 then
            if mage then mage:affect(spell.antiMagic, 3, 3) end
            return
        end
        if round == 2 then
            local sapper = mage or guard(battle, creature.goldGolem)
            if sapper then
                for _, hex in ipairs({25, 93, 161}) do sapper:cast(spell.removeObstacle, hex, 3, 3) end
            end
        end
        if not mage then return end
        for _, stack in ipairs(party) do
            if stack.alive and mage.alive then mage:cast(spell.magicBolt, stack.hex, 1, 1) end
        end
    elseif field == arena.sanctuary and harder and round == 2 then
        local poisoned = false
        for _, stack in ipairs(party) do
            if stack:is(C.trait.alive) then
                stack:affect(spell.poison, 4, 3)
                poisoned = true
            end
        end
        if poisoned and battle:human(0) then W.ui:message(words.poison()) end
    end
end

return table.freeze({
    arena = arena, fight = fight, fork = arena.fork, camp = arena.camp, descend = descend,
    furnish = furnish, muster = muster, assemble = assemble, begin = begin, threaten = threaten,
})
