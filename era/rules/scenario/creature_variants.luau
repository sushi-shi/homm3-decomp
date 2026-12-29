--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")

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
end

local function prank(e: E.FestivalAction, r: E.FestivalActionResult)
    if e.kind == "arrow" and e.targets <= 0 then return end
    local rank = if e.kind == "arrow" then 0 elseif e.kind == "action" then 1 else 2
    local chance = G.measure("chance", 0, {rank = rank})
    if chance == 0 or G.roll(1, 10000) > chance then return end
    if e.kind == "arrow" then
        r.index = G.roll(0, e.targets - 1)
    else
        r.prank = true
    end
end

return table.freeze({curses = curses, mix = mix, prank = prank})
