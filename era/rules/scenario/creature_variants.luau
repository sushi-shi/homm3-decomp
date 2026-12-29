--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")

local function curses(e: E.CreatureRanks, r: E.CreatureRanksResult)
    if e.basic then return end
    local unit = C.creature
    local cyclops = e.unit == unit.cyclops or e.unit == unit.cyclopsKing
    local sorrow = e.unit == unit.lich or e.unit == unit.powerLich or e.unit == unit.nightmare
    local after = e.unit == unit.hellSteed
    if not cyclops and not sorrow and not after and e.unit ~= unit.magog then return end
    local earthquake, fireball, deathRipple = 14, 21, 24
    for i = 0, #r.rows - 1 do
        local row = r.rows[i]
        if row.kind ~= string.byte("a") and row.kind ~= string.byte("p") then continue end
        if row.detail ~= deathRipple and row.detail ~= fireball and row.detail ~= earthquake then continue end
        if cyclops then
            row.kind = string.byte("f")
            row.detail = string.byte("E")
            local unlock = G.measure("limit", 0, {high = 11})
            for rank = 0, #row.level - 1 do
                row.level[rank] = if rank >= unlock then 1 else 0
            end
        elseif (row.kind == string.byte("a")) == after then
            row.kind = if after then string.byte("K") else string.byte("J")
            row.detail = if sorrow then 50 else 42
            -- Rank records and combat rolls use whole percentages.
            for rank = 0, #row.level - 1 do
                row.level[rank] = G.measure("chance", 0, {rank = rank}) // 100
            end
        end
    end
end

-- Set for the rest of a map whose dwellings are shuffled. Two numbers for
-- each town keep the original town of its basic and its upgraded creatures,
-- one digit to base nine for each tier.
local festival = State.game("festival")
local tiers, towns = 7, 9
local seeds: {State.Global} = {}
for row = 1, 2 * towns do seeds[row] = State.game("festival." .. tostring(row)) end

local function draw()
    local sources: {{number}} = {}
    -- Each of the fourteen dwellings has its own permutation of the towns.
    for dwelling = 1, 2 * tiers do
        local order = {0, 1, 2, 3, 4, 5, 6, 7, 8}
        for i = #order, 2, -1 do
            local j = G.roll(0, i - 1) + 1
            order[i], order[j] = order[j], order[i]
        end
        sources[dwelling] = order
    end
    for row, seed in ipairs(seeds) do
        local town, first = (row - 1) // 2 + 1, (row - 1) % 2 * tiers
        local code = 0
        for tier = tiers, 1, -1 do code = code * towns + sources[first + tier][town] end
        seed:set(code)
    end
end

local function mix(e: E.Ready, _r: E.ReadyResult)
    local game, rules = W.game, W.game.rules
    if festival:get() == 0 then
        if e.loading then return end
        draw()
        festival:set(1)
    end
    local bred: {{creature: number, town: number, dwelling: number}} = {}
    for row, seed in ipairs(seeds) do
        local code = seed:get()
        for tier = 0, tiers - 1 do
            local dwelling = (row - 1) % 2 * tiers + tier
            local unit = rules:bred(code % towns, dwelling)
            if unit then table.insert(bred, {creature = unit.id, town = (row - 1) // 2, dwelling = dwelling}) end
            code //= towns
        end
    end
    for _, one in ipairs(bred) do rules:breed(one.town, one.dwelling, one.creature) end
    for id = 0, 196 do
        local creature = game:creature(id)
        if creature and creature:is(C.trait.dragon) then rules:trait(id, C.trait.undead, true) end
    end
    rules:trait(C.creature.grandElf, C.trait.shooter, false)
    local speed, slow = G.measure("power", 0, {high = 99}), game:creature(C.creature.skeleton)
    for _ = 1, 6 do
        if not slow or speed == 0 then break end
        rules:speed(slow.id, speed)
        slow = slow.upgrade
    end
end

-- 0 for a shot, 1 for a hero's spell, 2 for a sacrifice.
local function happens(rank: number): boolean
    local chance = G.measure("chance", 0, {rank = rank})
    return chance > 0 and G.roll(1, 10000) <= chance
end

-- A person's shot can hit any other stack on the side of the target.
local function stray(e: E.Aiming, r: E.AimingResult)
    local battle, shooter, target = e.battle, e.stack, e.target
    if festival:get() == 0 or not shooter or not target or not battle:human(battle.control) then return end
    local side = if shooter.creature == C.creature.ballista then 1 - target.side else target.side
    local others: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.alive and stack.id ~= shooter.id and stack.creature ~= C.creature.arrowTowers then
            table.insert(others, stack)
        end
    end
    if #others == 0 or not happens(0) then return end
    local aim = others[G.roll(0, #others - 1) + 1]
    if aim.id == target.id then return end
    r.aim = aim.id
    W.ui:sound("gemToast.wav")
end

-- The next spell that kills a whole stack has its own sound.
local cheer = State.battle("festival.cheer")
-- And a Sacrifice may bring back a single hit point.
local weak = State.battle("festival.weak")
local function cast(e: E.Aiming, r: E.AimingResult)
    if festival:get() == 0 then return end
    cheer:set(e.battle, if happens(1) then 1 else 0)
    weak:set(e.battle, if r.spell == C.spell.sacrifice and happens(2) then 1 else 0)
end

local function cheers(e: E.Damaging, r: E.DamagingResult)
    if cheer:get(e.battle) ~= 0 and r.amount >= e.target.life then W.ui:sound("gemNani.wav") end
end

local function calm(e: E.Ordered, _r: E.OrderedResult)
    cheer:set(e.battle, 0)
    weak:set(e.battle, 0)
end

-- What makes a spell cheaper makes it dearer.
local function discount(_: E.HeroNumber, r: E.HeroNumberResult)
    if festival:get() ~= 0 and r.value > 0 then r.value = -r.value end
end

local function sacrifice(_: E.HeroNumber, r: E.HeroNumberResult)
    local battle = W.game.battle
    if battle and weak:get(battle) ~= 0 then r.value = 1 end
end

return table.freeze({
    curses = curses, mix = mix, stray = stray, cast = cast, cheers = cheers, calm = calm, sacrifice = sacrifice,
    discount = discount,
})
