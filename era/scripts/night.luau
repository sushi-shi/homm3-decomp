--!strict
--@library
-- Map order and prices for ERA Scripts 795.
local api = require("./api")

-- Start at @, then the four cardinal neighbors, then the diagonals.
-- The last sixteen cells are visited in groups of four in the outer ring.
-- 22 18 10 14 23
-- 17  6  2  7 19
-- 13  5  @  3 11
-- 21  9  4  8 15
-- 25 16 12 20 24
local dx = {0,0,1,0,-1,-1,1,1,-1,0,2,0,-2,1,2,-1,-2,-1,2,1,-2,-2,2,2,-2}
local dy = {0,-1,0,1,0,-1,-1,1,1,-2,0,2,0,-2,1,2,-1,-2,-1,2,1,-2,-2,2,2}
local function patrol(e: api.NightPatrol, r: api.NightPatrolResult)
    r.attempts = math.min(1000000, e.squares // 36)
    r.radius = 5 + 4*(e.scouting + (if e.speculum then 1 else 0) + (if e.spyglass then 1 else 0))
    for i = 0, r.radius-1 do r.dx[i], r.dy[i] = dx[i+1], dy[i+1] end
end

local function scale(res: number): number
    return if res == 6 then 200 elseif res == 0 or res == 2 then 2 else 1
end

local function seed(e: api.NightSeed, r: api.NightSeedResult)
    local s, d = r.site, e.draw
    r.place = true
    s.unit, s.other = -1, -1
    local kind = d[0] % 9
    if kind == 0 then
        s.kind = "stash"
        s.resource = d[1] % 7
        s.quantity = (5 + d[2] % 9) * scale(s.resource)
        s.unit = d[3] % 8 * 14 + d[2] % 9
        s.subtype = 15 + d[4] % 11
    elseif kind == 1 then
        s.kind = "merchant"
        s.subtype, s.resource = e.artifact, d[1] % 7
        s.quantity = e.rarity * 1000
        if s.resource ~= 6 then s.quantity = s.quantity * scale(s.resource) // 500 end
        r.place = e.artifact >= 0 and s.quantity > 0
    elseif kind == 2 then
        s.kind = "instructor"
        s.subtype, s.variant, s.quantity = d[1] % 4, d[2] % 5, d[3] % 2
    elseif kind == 3 then
        s.kind = "mentor"
        s.subtype, s.variant, s.resource = d[1] % 4, d[2] % 3 + 1, d[3] % 7
        s.quantity = s.variant * 5 * scale(s.resource)
    elseif kind == 4 then
        s.kind = "ghost"
        s.quantity = d[1] % 5 + 1
    elseif kind == 5 then
        s.kind = "necromancer"
        s.subtype, s.variant, s.quantity = d[1] % 4, d[3] % 3, 1 + d[2] % 3
    elseif kind == 6 then
        s.kind = "hoarder"
        s.quantity = 75 + d[1] % 51
    elseif kind == 7 then
        s.kind = "conflict"
        local town, tier = d[1] % 9, d[3] % 7
        local enemy, level = (town + 3 + d[2] % 4) % 9, math.min(6, tier + 1 + d[5] % 3)
        s.unit = e.troops[town*14 + tier + d[4]%2*7]
        s.other = e.troops[enemy*14 + level + d[6]%2*7]
        r.place = s.unit >= 0 and s.other >= 0
        s.quantity = 4 + d[7] % 9
    else
        s.kind = "assassins"
        s.subtype = e.day + 10 + d[1] % 21
        s.quantity = (50 + d[2] % 51) * s.subtype // 500 * 500
        s.resource = 6
    end
end

local function description(e: api.Description, r: api.DescriptionResult)
    local range = 0
    if e.kind == "skill" and e.id == 3 then range = e.rank * 4 end
    if e.kind == "artifact" and (e.id == 52 or e.id == 53) then range = 4 end
    if range > 0 then r.text ..= "\nScouts up to " .. tostring(range) .. " additional squares during the night." end
end

return table.freeze({seed=seed, patrol=patrol, description=description})
