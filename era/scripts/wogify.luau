--!strict
--@setting 100
-- WoG 195. Scale the release's original replacement percentages by option.
-- The host leaves one object of each source kind and checks the footprint.
local api = require("./api")

local small = {9,14,18,23,29,50,48,24,15}
local wide = {8,2,3,57,52}
local pair = {62,65}
local right = {10,13,12,20}
local halls = {33,32}
local gates = {21,66}
local shrine = {22}
local terrain: {[number]: number} = {[24]=3, [10]=1, [13]=3, [12]=2}

local function replacement(kind: number, sub: number): (number, {number})
    if kind == 88 then return 60, small
    elseif kind == 100 then return 20, small
    elseif kind == 113 then return 15, small
    elseif kind == 112 then return 10, small
    elseif kind == 16 and sub == 1 or (kind == 55 or kind == 84) and sub == 0 then return 80, wide
    elseif kind == 16 and (sub == 2 or sub == 3) then return 70, pair
    elseif kind == 64 then return 75, pair
    elseif kind == 23 then return 25, pair
    elseif kind == 16 and (sub == 0 or sub == 4 or sub == 5) then return 70, right
    elseif kind == 96 or kind == 106 or kind == 28 then return 75, right
    elseif kind == 14 then return 80, right
    elseif kind == 25 then return 40, halls
    elseif kind == 107 then return 60, gates
    elseif kind == 89 or kind == 90 then return 40, shrine
    elseif kind == 38 then return 50, shrine end
    return 0, {}
end

local function place(e: api.Placement, r: api.PlacementResult, multiplier: number)
    if e.stones and (e.object == 93 or e.object == 79 and
        (e.subtype == 1 or e.subtype >= 3 and e.subtype <= 5)) then
        -- Power Stone calls to FU671 pass literal rates, even with custom building odds.
        local chance = if e.object == 93 then 20 else 10
        if e.roll < chance then r.chest = 7+e.pick%4 end
        return
    end
    if e.object == 101 and e.subtype == 0 then
        if e.roll < 50 * multiplier // 100 then
            if e.traps and (not e.scrolls or e.pick%2 == 0) then r.chest = 1
            elseif e.scrolls then r.chest = 5 end
        end
        return
    end
    local chance, group = replacement(e.object, e.subtype)
    if e.roll >= chance * multiplier // 100 then return end
    local candidates: {number} = {}
    for _, site in group do
        if e.available[site] then table.insert(candidates, site) end
    end
    if #candidates == 0 then return end
    local chosen = candidates[e.pick % #candidates + 1]
    if terrain[chosen] and terrain[chosen] ~= e.terrain then return end
    if e.terrain < 8 then r.landmark = chosen end
end

return {onPlacement=place}
