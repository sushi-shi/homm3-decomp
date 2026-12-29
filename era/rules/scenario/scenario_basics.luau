--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")

type Portrait = {hero: number, art: string, maps: number}
local chronicles: {[string]: Portrait} = {
    ["hc1 - warlords of the wasteland"] = {hero = 102, art = "W", maps = 8},
    ["hc2 - conquest of the underworld"] = {hero = 6, art = "U", maps = 8},
    ["hc3 - masters of the elements"] = {hero = 147, art = "E", maps = 8},
    ["hc4 - clash of the dragons"] = {hero = 148, art = "C", maps = 8},
    ["hc5 - the world tree"] = {hero = 102, art = "W", maps = 5},
    ["hc6 - the fiery moon"] = {hero = 102, art = "W", maps = 5},
    ["hc7 - revolt of the beastmasters"] = {hero = 112, art = "B", maps = 8},
    ["hc8 - the sword of frost"] = {hero = 151, art = "F", maps = 8},
}

local function campaign(_: E.Configuring, _r: E.ConfiguringResult)
    local game = W.game
    local file = string.lower(game.campaignFile or "")
    if string.sub(file, -4) == ".h3c" then
        file = string.sub(file, 1, -5)
    end
    local entry = chronicles[file]
    if not entry or game.chapter < 1 or game.chapter > entry.maps then return end
    local prefix = "Tarnum" .. entry.art
    local hero = game:hero(entry.hero)
    if hero then hero:portray(prefix .. "S.pcx", prefix .. "L.pcx") end
end

-- The players at this computer choose who sees the whole map.
local function reveal(_: E.MapPrepared, _r: E.MapPreparedResult)
    local game = W.game
    local seats: {W.Player}, rows: {string}, marked: {number} = {}, {}, {}
    for color = 0, 7 do
        local player = game:player(color)
        if player and player.alive then
            table.insert(seats, player)
            table.insert(rows, player.colorName .. "  " .. player.name)
            if player.human then table.insert(marked, #rows) end
        end
    end
    local chosen = W.ui:check(T.open_map.choosePlayers(), rows, marked)
    for _, row in ipairs(chosen or {}) do
        for z = 0, game.layers - 1 do
            local center = game:square(game.size // 2, game.size // 2, z)
            if center then seats[row]:reveal(center, game.size) end
        end
    end
end

-- Towns that decide the scenario keep their walls, and so does a town that
-- could not build them again.
local function settlements(_: E.MapPrepared, _r: E.MapPreparedResult)
    local game = W.game
    local walls = {C.building.castle, C.building.citadel, C.building.fort}
    for _, town in ipairs(game.towns) do
        if town == game.goalTown or town == game.vitalTown or not town:built(C.building.fort) then continue end
        local lost = false
        for _, wall in ipairs(walls) do
            lost = lost or (town:built(wall) and not town:allowed(wall))
        end
        if not lost then
            for _, wall in ipairs(walls) do town:demolish(wall) end
        end
    end
end

local function storage(e: E.CityCapacity, r: E.CityCapacityResult)
    local tier = {2, 1, 1, 0, 0, 0, 0, 0, 0}
    local bonus = {3, 4, 4, 8, 6, 7, 8, 6, 10}
    local scale = if e.castle then 4 elseif e.citadel then 3 else 2
    local weekly = e.growth * scale // 2
    if e.horde and e.tier == tier[e.town + 1] then
        weekly += bonus[e.town + 1]
    end
    if e.secondHorde then
        if e.town == 1 and e.tier == 4 then weekly += 2 end
        if e.town == 3 and e.tier == 2 then weekly += 3 end
    end
    r.limit = G.measure("limit", weekly, {high = 32767})
end

local function upgrade(e: E.TrainingOffered, r: E.TrainingOfferedResult)
    local next = e.creature and e.creature.upgrade
    if r.target < 0 and e.built and next then r.target = next.id end
end

local function roads(e: E.TerrainCost, r: E.TerrainCostResult)
    local steps = {10, 20, 5, 20, 25, 15, 5, 10}
    local fixed = {100, 0, 80, 65, 50}
    for rank = 0, #r.cost - 1 do
        r.cost[rank] = if e.surface < 8
            then G.measure("power", 100 + 3 * steps[e.surface + 1], {rank = rank, low = 1, high = 1000})
            else fixed[e.surface - 7]
    end
end

local function marching(e: E.SkillRules, r: E.SkillRulesResult)
    if e.phase ~= "rates" or e.rank == 0 then return end
    local floor = G.measure("limit", 0, {rank = math.min(e.rank, 3), high = 20})
    for speed = 0, floor - 1 do
        r.speed[speed] = math.max(r.speed[speed], floor)
    end
end

local function sailing(e: E.SkillRules, r: E.SkillRulesResult)
    if e.phase ~= "arrival" or not e.sailing then return end
    local rank = e.skills[C.skill.navigation]
    if rank == 0 then return end
    local bonus = G.measure("power", 0, {rank = math.min(rank, 3), high = 3})
    r.stackAttack = math.min(1000, r.stackAttack + bonus)
    r.stackDefense = math.min(1000, r.stackDefense + bonus)
end

local function ringSet(e: E.SkillRules, r: E.SkillRulesResult)
    if e.phase ~= "resistance" then return end
    local orb = C.item.orbOfVulnerability
    if e.worn[orb] or e.opposing[orb] then return end
    if e.worn[C.item.garnitureOfInterference] and e.worn[C.item.surcoatOfCounterpoise]
        and e.worn[C.item.bootsOfPolarity] then
        local bonus = math.min(99, G.measure("chance", 0) // 100)
        r.resistance = math.min(100, r.resistance + bonus)
    end
end

return table.freeze({
    campaign = campaign, reveal = reveal, settlements = settlements, storage = storage, upgrade = upgrade, roads
    = roads, marching = marching, sailing = sailing, ringSet = ringSet,
})
