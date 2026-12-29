--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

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

local function campaign(e: E.Scenario, r: E.ScenarioResult)
    local file = string.lower(e.campaign)
    if string.sub(file, -4) == ".h3c" then
        file = string.sub(file, 1, -5)
    end
    local entry = chronicles[file]
    if not entry or e.scenario < 1 or e.scenario > entry.maps then return end
    local prefix = "Tarnum" .. entry.art
    r.portrait = entry.hero
    r.portraitSmall = prefix .. "S.pcx"
    r.portraitLarge = prefix .. "L.pcx"
end

local function reveal(e: E.NewGame, r: E.NewGameResult)
    r.title = T.open_map.choosePlayers()
    for i = 0, #e.players - 1 do
        local seat = e.players[i]
        if seat.occupied then
            r.reveal[i] = seat.human
            r.rows[i] = e.colors[i] .. "  " .. e.names[i]
        end
    end
end

local function townless(_: E.Scenario, r: E.ScenarioResult)
    r.allowTownless = true
end

local function tavern(_: E.Scenario, r: E.ScenarioResult)
    r.tavernPreview = true
end

local function inspect(_: E.Scenario, r: E.ScenarioResult)
    r.artifactInfo = true
end

local function assembly(_: E.Scenario, r: E.ScenarioResult)
    r.singleSlot = true
end

local function settlements(_: E.StartingTown, r: E.StartingTownResult)
    r.removeForts = true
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

local function upgrade(e: E.TownUpgrade, r: E.TownUpgradeResult)
    if r.target < 0 and e.upgradedDwelling and e.upgrade >= 0 then
        r.target = e.upgrade
    end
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
    campaign = campaign, reveal = reveal, townless = townless, tavern = tavern,
    inspect = inspect, assembly = assembly, settlements = settlements, storage = storage,
    upgrade = upgrade, roads = roads, marching = marching, sailing = sailing, ringSet = ringSet,
})
