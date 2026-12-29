--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local V = require("./quest_visit")
local F = require("./quest_field")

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
local positions = {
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
type Wave = {unit: number, count: number, hexes: {number}}
local arrivals: {[number]: {Wave}} = {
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
local mines = {40, 42, 82, 83, 116, 117, 141, 143, 145, 57, 58, 59, 60, 124, 125, 126, 127, 128, 129}
local sand = {76, 77, 93, 94, 95, 110, 111}

local function formation(e: E.BattleDeploy, r: E.BattleDeployResult, layout: number)
    local used: {[number]: boolean} = {}
    local plan: {number} = table.create(14, 0)
    local function free(hex: number): boolean
        return hex > 0 and hex < 186 and hex % 17 ~= 0 and hex % 17 ~= 16 and not used[hex] and not e.blocked[hex]
    end

    -- Positions are the rear hexes, with the other half facing the enemy.
    -- Left  [rear][+] --->       <--- [-][rear]  Right
    -- Give every stack its legal home before relocating displaced stacks.
    for pass = 1, 2 do
        for i, home in ipairs(positions[layout]) do
            local slot = e.slots[i - 1]
            if slot.unit < 0 or plan[i] ~= 0 then continue end
            local step = if not slot.wide then 0 elseif i <= 7 then 1 else -1
            local pos = 0
            if free(home) and free(home + step) then
                pos = home
            elseif pass == 1 then
                continue
            else
                local best = math.huge
                for hex = 1, 185 do
                    if not free(hex) or not free(hex + step) then continue end
                    local dx = 2 * (hex % 17 - home % 17) + home // 17 % 2 - hex // 17 % 2
                    local dy = hex // 17 - home // 17
                    local distance = dx * dx + 3 * dy * dy
                    if distance < best then
                        best, pos = distance, hex
                    end
                end
            end
            if pos == 0 then return end
            plan[i] = pos
            used[pos] = true
            used[pos + step] = true
        end
    end
    for i, pos in ipairs(plan) do r.positions[i - 1] = pos end
end

local function arena(e: E.BattleDeploy, r: E.BattleDeployResult, layout: number)
    local terrain = r.terrain
    r.setTerrain = true
    terrain.cavern = true
    terrain.noTactics = true
    terrain.noMachines = true
    local obstacles = walls[layout]
    for i = 1, 64 do
        local obstacle = obstacles[i]
        terrain.walls[i - 1].id = if obstacle then obstacle[1] else 0
        terrain.walls[i - 1].hex = if obstacle then obstacle[2] else 0
    end
    for i = 0, 6 do
        local count = if layout == 10 then e.slots[i].count else e.enemies // 7 + (if i < e.enemies % 7 then 1 else 0)
        terrain.guards[i] = math.max(1, count)
    end
end

local function placed(r: E.BattleDeployResult, layout: number)
    local extra = arrivals[layout]
    if extra then
        local n = 0
        r.arrivals.radius = 19
        for _, wave in ipairs(extra) do
            for _, hex in ipairs(wave.hexes) do
                F.guard(r.arrivals.stacks[n], wave.unit, wave.count, hex)
                n += 1
            end
        end
        for i = n, 11 do F.guard(r.arrivals.stacks[i], 0, 0, 0) end
    end
    if layout == 3 then
        for i, hex in ipairs(mines) do r.arrivals.mines[i - 1] = hex end
    elseif layout == 8 then
        for i, hex in ipairs(sand) do r.arrivals.sand[i - 1] = hex end
    end
end

local function deploy(e: E.BattleDeploy, r: E.BattleDeployResult)
    if e.site ~= V.sites.cave or e.severity <= 0 then return end
    local layout = 1 + (e.severity - 1) % 10
    if e.stage == "arena" then arena(e, r, layout)
    elseif e.stage == "placed" then placed(r, layout)
    elseif e.stage == "formation" then formation(e, r, layout) end
end

return table.freeze({deploy = deploy})
