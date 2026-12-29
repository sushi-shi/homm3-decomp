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

-- Set for the rest of a map whose dwellings are shuffled.
local festival = State.game("festival")

local function mix(e: E.FestivalMix, r: E.FestivalMixResult)
    if e.mode == "new" then
        -- Each of the fourteen slots has its own permutation of the nine towns.
        for slot = 0, 13 do
            local towns = {0, 1, 2, 3, 4, 5, 6, 7, 8}
            for i = #towns, 2, -1 do
                local j = G.roll(0, i - 1) + 1
                towns[i], towns[j] = towns[j], towns[i]
            end
            for town, source in ipairs(towns) do
                r.sources[(town - 1) * 14 + slot] = source
            end
        end
    else
        for i = 0, #e.sources - 1 do r.sources[i] = e.sources[i] end
    end
    r.undeadDragons = true
    r.reverseDiscount = true
    r.disarm = C.creature.grandElf
    r.slow = C.creature.skeleton
    r.speed = G.measure("power", 0, {high = 99})
    festival:set(1)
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
local function cast(e: E.Aiming, _r: E.AimingResult)
    if festival:get() ~= 0 and happens(1) then cheer:set(e.battle, 1) end
end

local function cheers(e: E.Damaging, r: E.DamagingResult)
    if cheer:get(e.battle) ~= 0 and r.amount >= e.target.life then W.ui:sound("gemNani.wav") end
end

local function calm(e: E.Ordered, _r: E.OrderedResult)
    cheer:set(e.battle, 0)
end

local function sacrifice(_: E.HeroNumber, r: E.HeroNumberResult)
    if festival:get() ~= 0 and happens(2) then r.value = 1 end
end

return table.freeze({
    curses = curses, mix = mix, stray = stray, cast = cast, cheers = cheers, calm = calm, sacrifice = sacrifice,
})
