--!strict
-- The battles in the Adventure Cave: ten underground fields with their own
-- walls, starting places, guards and dangers.
local C = require("../api/catalog")
local E = require("../api/events")
local F = require("./quest_field")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").adventure_cave

local creature, spell, O = C.creature, C.spell, C.obstacle

-- The fields of the cave: the fork behind its entrance, the camp of the rogues
-- and the chambers of the monsters. `last` is the end of them.
export type Arena = number
local arena = table.freeze({
    none = 0, fork = 1, camp = 2, archers = 3, den = 4, maze = 5, graves = 6, vault = 7, sanctuary = 8, hive = 9,
    mirrors = 10, last = 10,
})
-- The field of the battle that a hero fights in a cave, or 11 to 20 for its
-- harder form.
local trial = State.game("adventure_cave.trial") :: State.Global<Arena>

local function layout(): Arena
    local field = trial:get()
    return if field > arena.none then 1 + (field - 1) % arena.last else arena.none
end

local function fight(hero: W.Hero, unit: C.Creature, count: number, field: Arena): boolean
    trial:set(field)
    local won = hero:fight(unit, count)
    trial:set(arena.none)
    return won
end

-- The fork, the rogue hideout, then the eight monster chambers.
-- Each pair gives an obstacle and its anchor on the 17 by 11 field.
local walls = {
    {
        {O.suS11b, 36}, {O.suS11b, 155}, {O.suS11b, 146}, {O.suS02, 92}, {O.suS02, 178}, {O.suS01, 63},
        {O.rgS05, 43}, {O.rgS05, 103}, {O.gRk01, 99}, {O.fFs00, 160}, {O.suS01, 184}, {O.fFs01, 14},
        {O.suS02, 6}, {O.bhS14b, 51},
    },
    {
        {O.suS01, 18}, {O.suS02, 3}, {O.rgS05, 38}, {O.suS02, 171}, {O.suS11b, 173}, {O.rgS01, 163},
        {O.rgS02, 77}, {O.btS04, 167}, {O.rgS03, 65}, {O.rgS01, 99}, {O.rgS04, 47}, {O.swS04, 154},
    },
    {
        {O.suS01, 18}, {O.rgS03, 29}, {O.swS02, 86}, {O.swS02, 120}, {O.swS02, 92}, {O.swS02, 126},
        {O.suS11b, 182}
    },
    {
        {O.dino1, 69}, {O.skel1, 171}, {O.bhS03, 105}, {O.skel1, 38}, {O.skel1, 160}, {O.dino2, 127},
        {O.skel1, 96}, {O.bhS03, 60}, {O.dino1, 11}, {O.skel1, 6}
    },
    {
        {O.fFs00, 14}, {O.fFs00, 15}, {O.fFs00, 20}, {O.fFs00, 21}, {O.fFs00, 22}, {O.fFs00, 23}, {O.fFs00, 24},
        {O.fFs00, 25}, {O.fFs00, 26}, {O.fFs00, 27}, {O.fFs00, 28}, {O.fFs00, 29}, {O.fFs00, 32}, {O.fFs00, 38},
        {O.fFs00, 49}, {O.fFs00, 52}, {O.fFs00, 53}, {O.fFs00, 54}, {O.fFs00, 55}, {O.fFs00, 58}, {O.fFs00, 59},
        {O.fFs00, 60}, {O.fFs00, 61}, {O.fFs00, 62}, {O.fFs00, 63}, {O.fFs00, 64}, {O.fFs00, 81}, {O.fFs00, 88},
        {O.fFs00, 89}, {O.fFs00, 90}, {O.fFs00, 91}, {O.fFs00, 92}, {O.fFs00, 95}, {O.fFs00, 96}, {O.fFs00, 97},
        {O.fFs00, 98}, {O.fFs00, 107}, {O.fFs00, 114}, {O.fFs00, 115}, {O.fFs00, 120}, {O.fFs00, 121},
        {O.fFs00, 122}, {O.fFs00, 125}, {O.fFs00, 126}, {O.fFs00, 127}, {O.fFs00, 128}, {O.fFs00, 129},
        {O.fFs00, 132}, {O.fFs00, 148}, {O.fFs00, 149}, {O.fFs00, 154}, {O.fFs00, 155}, {O.fFs00, 156},
        {O.fFs00, 157}, {O.fFs00, 158}, {O.fFs00, 159}, {O.fFs00, 160}, {O.fFs00, 163}, {O.fFs00, 166},
        {O.fFs00, 179}, {O.fFs00, 180}, {O.fFs00, 185},
    },
    {
        {O.hGs03, 36}, {O.hGs01, 103}, {O.hGs01, 138}, {O.hGs01, 173}, {O.hGs00, 71}, {O.hGs00, 124},
        {O.hGs00, 24}, {O.hGs00, 143}, {O.eFs01, 158}, {O.hGs00, 110}, {O.hGs00, 59}, {O.eFs03, 24},
        {O.hGs00, 78}, {O.hGs00, 146}, {O.hGs01, 165}, {O.eFs00, 150}, {O.hGs01, 132}, {O.hGs01, 99},
        {O.hGs00, 64}, {O.hGs04, 28},
    },
    {
        {O.fFs01, 8}, {O.fFs01, 10}, {O.fFs00, 25}, {O.fFs00, 29}, {O.fFs01, 42}, {O.fFs01, 44}, {O.fFs00, 65},
        {O.fFs01, 76}, {O.fFs01, 78}, {O.fFs00, 93}, {O.fFs00, 97}, {O.fFs01, 110}, {O.fFs01, 112},
        {O.fFs00, 133}, {O.fFs01, 144}, {O.fFs01, 146}, {O.fFs00, 161}, {O.fFs00, 165}, {O.fFs01, 178},
        {O.fFs01, 180},
    },
    {
        {O.bhS03, 20}, {O.skel1, 106}, {O.swS11b, 159}, {O.eFs01, 160}, {O.grS02, 162}, {O.gRk01, 179},
        {O.dino3, 171}, {O.swS11b, 74}, {O.gRk01, 27}, {O.gRk01, 9}, {O.eFs02, 24},
    },
    {
        {O.fFs01, 43}, {O.lvS17, 56}, {O.fFs03, 78}, {O.lvS17, 86}, {O.fFs01, 105}, {O.fFs02, 113},
        {O.fFs03, 139}, {O.fFs00, 143}, {O.lvS17, 161}, {O.lvS04, 18}, {O.fFs02, 183}, {O.fFs01, 171},
        {O.fFs01, 30},
    },
    {
        {O.lPs00, 22}, {O.lPs00, 23}, {O.lPs00, 24}, {O.lPs00, 25}, {O.lPs00, 26}, {O.lPs00, 38}, {O.lPs00, 45},
        {O.lPs00, 46}, {O.lPs00, 47}, {O.lPs00, 48}, {O.lPs00, 49}, {O.lPs00, 55}, {O.lPs00, 56}, {O.lPs00, 57},
        {O.lPs00, 58}, {O.lPs00, 59}, {O.lPs00, 66}, {O.lPs00, 71}, {O.lPs00, 78}, {O.lPs00, 79}, {O.lPs00, 80},
        {O.lPs00, 81}, {O.lPs00, 82}, {O.lPs00, 88}, {O.lPs00, 89}, {O.lPs00, 90}, {O.lPs00, 91}, {O.lPs00, 92},
        {O.lPs00, 99}, {O.lPs00, 104}, {O.lPs00, 111}, {O.lPs00, 112}, {O.lPs00, 113}, {O.lPs00, 114},
        {O.lPs00, 115}, {O.lPs00, 121}, {O.lPs00, 122}, {O.lPs00, 123}, {O.lPs00, 124}, {O.lPs00, 125},
        {O.lPs00, 132}, {O.lPs00, 137}, {O.lPs00, 144}, {O.lPs00, 145}, {O.lPs00, 146}, {O.lPs00, 147},
        {O.lPs00, 148}, {O.lPs00, 154}, {O.lPs00, 155}, {O.lPs00, 156}, {O.lPs00, 157}, {O.lPs00, 158},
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
    [arena.fork] = {{unit = C.creature.troglodyte, count = 10, hexes = {4, 31, 48, 173, 165}}},
    [arena.camp] = {{unit = C.creature.rogue, count = 10, hexes = {60, 95, 129, 110, 80, 47, 133, 148}}},
    [arena.vault] = {
        {unit = C.creature.goldGolem, count = 10, hexes = {27, 163}},
        {unit = C.creature.archMage, count = 90, hexes = {99}},
    },
    [arena.hive] = {
        {unit = C.creature.familiar, count = 25, hexes = {58, 60, 73, 78, 107, 112, 126, 127, 128}},
        {unit = C.creature.magog, count = 30, hexes = {38, 45, 164}},
    },
}
-- Land Mines for the archers and Quicksand for the Liches.
local mines = {40, 42, 82, 83, 116, 117, 141, 143, 145, 57, 58, 59, 60, 124, 125, 126, 127, 128, 129}
local sand = {76, 77, 93, 94, 95, 110, 111}

local function descend(e: E.FieldChosen, r: E.FieldChosenResult)
    if trial:get() == arena.none then return end
    r.terrain = C.terrain.subterranean
    if e.ground == C.ground.coast then r.ground = C.ground.invalid end
    r.picture = "CmBkSub.pcx"
    r.machines = false
end

local function furnish(e: E.FieldLaid, r: E.FieldLaidResult)
    local field = layout()
    if field == arena.none then return end
    r.own = true
    r.tactics = false
    for _, wall in ipairs(walls[field]) do e.battle:obstruct(wall[1], wall[2]) end
end

-- The guards stand in seven groups. In the mirror chamber each is as large
-- as the group of the hero that it faces.
local function muster(e: E.HeroFights, _: E.HeroFightsResult)
    local field = layout()
    local first = e.foe.troops[1]
    if field == arena.none or not first then return end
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
local nowhere = 0

-- Positions are the rear hexes, with the other half facing the enemy.
-- Left  [rear][+] --->       <--- [-][rear]  Right
-- Give every stack its legal home before relocating displaced stacks.
local function arrange(battle: W.Battle, field: Arena)
    local used: {[number]: boolean} = {}
    local troops: {[number]: W.Stack} = {}
    for side = C.side.attacker, C.side.defender do
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.slot > C.row.none then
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
    local plan: {[number]: C.Hex} = {}
    for pass: Turn = turn.home, turn.nearby do
        for i, home in ipairs(positions[field]) do
            local stack = troops[i]
            if not stack or plan[i] then continue end
            local step = if not stack:is(C.trait.doubleWide) then 0 elseif i <= 7 then 1 else -1
            local place: C.Hex = nowhere
            if free(home) and free(home + step) then
                place = home
            elseif pass == turn.home then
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
            if place == nowhere then return end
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
    if field > arena.none then arrange(e.battle, field) end
end

-- The strongest of the hero's stacks that a Basilisk could petrify, the one
-- nearest to the guards among equals.
local function prey(battle: W.Battle): W.Stack?
    local chosen: W.Stack? = nil
    local most, nearest = -1, math.huge
    for _, stack in ipairs(battle:stacks(C.side.attacker)) do
        local kind = W.game:creature(stack.creature)
        if not kind or not stack.alive or stack.control ~= C.side.attacker or stack:is(C.trait.catapult)
            or not stack:accepts(spell.stoneGaze, C.side.defender) then continue end
        local worth, distance = math.max(1, kind.fightValue) * stack.count, F.distance(F.homes[1], stack.hex)
        if worth > most or (worth == most and distance < nearest) then
            chosen, most, nearest = stack, worth, distance
        end
    end
    return chosen
end

local function begin(e: E.BattleStarted, _: E.BattleStartedResult)
    local field, battle = layout(), e.battle
    if field == arena.none then return end
    for _, wave in ipairs(arrivals[field] or {}) do
        for _, hex in ipairs(wave.hexes) do F.post(battle, C.side.defender, wave.unit, wave.count, hex, 19) end
    end
    local first = battle:stacks(C.side.defender)[1]
    if first and field == arena.archers then
        for _, hex in ipairs(mines) do first:trap(spell.landMine, hex) end
    elseif first and field == arena.sanctuary then
        for _, hex in ipairs(sand) do first:trap(spell.quicksand, hex) end
    elseif field == arena.den then
        local victim = prey(battle)
        if victim then
            victim:affect(spell.stoneGaze, 2, C.mastery.basic)
            W.ui:log(victim.name .. "   Petrified")
        end
    end
end

-- The last guard of a kind that still stands.
local function guard(battle: W.Battle, unit: C.Creature): W.Stack?
    local last: W.Stack? = nil
    for _, stack in ipairs(battle:stacks(C.side.defender)) do
        if stack.alive and stack.creature == unit then last = stack end
    end
    return last
end

-- The dangers of the place, once a round.
local function threaten(e: E.RoundStarted, _: E.RoundStartedResult)
    local field, battle = layout(), e.battle
    if field == arena.none then return end
    local round, harder = battle.round, trial:get() > arena.last
    local party: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(C.side.attacker)) do
        if stack.alive then table.insert(party, stack) end
    end
    if field == arena.archers and harder and round > 1 then
        local archer = guard(battle, creature.sharpshooter)
        if not archer then return end
        for _, hex in ipairs({63, 148}) do archer:cast(spell.fireWall, hex, C.mastery.basic, 1) end
    elseif field == arena.den and round == 2 then
        local basilisk = guard(battle, creature.greaterBasilisk)
        if basilisk then
            basilisk:activate()
            for _, stack in ipairs(party) do
                if stack.alive then stack:affect(spell.stoneGaze, 3, C.mastery.none) end
            end
            if not battle.quick then W.ui:sound("PARALYZE.wav") end
        end
        -- Crusaders come to the rescue.
        F.join(battle, C.side.attacker, creature.crusader, 30)
    elseif field == arena.graves and round >= 2 and round <= 5 and W.game:creature(creature.ghost) then
        F.join(battle, C.side.defender, creature.ghost, 30)
    elseif field == arena.vault then
        local mage = guard(battle, creature.archMage)
        if round == 1 then
            if mage then mage:affect(spell.antiMagic, 3, C.mastery.expert) end
            return
        end
        if round == 2 then
            local sapper = mage or guard(battle, creature.goldGolem)
            if sapper then
                for _, hex in ipairs({25, 93, 161}) do sapper:cast(spell.removeObstacle, hex, C.mastery.expert, 3) end
            end
        end
        if not mage then return end
        for _, stack in ipairs(party) do
            if stack.alive and mage.alive then mage:cast(spell.magicBolt, stack.hex, C.mastery.basic, 1) end
        end
    elseif field == arena.sanctuary and harder and round == 2 then
        local poisoned = false
        for _, stack in ipairs(party) do
            if stack:is(C.trait.alive) then
                stack:affect(spell.poison, 4, C.mastery.expert)
                poisoned = true
            end
        end
        if poisoned and battle:human(C.side.attacker) then W.ui:message(words.poison()) end
    end
end

return table.freeze({
    arena = arena, fight = fight, descend = descend,
    furnish = furnish, muster = muster, assemble = assemble, begin = begin, threaten = threaten,
})
