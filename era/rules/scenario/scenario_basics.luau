--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Buildings = require("../economy/building_kinds")
local Labor = require("../economy/town_labor")

type Portrait = {hero: C.Hero, art: string, maps: number}
local chronicles: {[string]: Portrait} = {
    ["hc1 - warlords of the wasteland"] = {hero = C.hero.cragHack, art = "W", maps = 8},
    ["hc2 - conquest of the underworld"] = {hero = C.hero.sirChristian, art = "U", maps = 8},
    ["hc3 - masters of the elements"] = {hero = C.hero.dracon, art = "E", maps = 8},
    ["hc4 - clash of the dragons"] = {hero = C.hero.gelu, art = "C", maps = 8},
    ["hc5 - the world tree"] = {hero = C.hero.cragHack, art = "W", maps = 5},
    ["hc6 - the fiery moon"] = {hero = C.hero.cragHack, art = "W", maps = 5},
    ["hc7 - revolt of the beastmasters"] = {hero = C.hero.bron, art = "B", maps = 8},
    ["hc8 - the sword of frost"] = {hero = C.hero.mutare, art = "F", maps = 8},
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
        if town.named or not town:built(C.building.fort) then continue end
        local lost = false
        for _, wall in ipairs(walls) do
            lost = lost or (town:built(wall) and not town:allowed(wall))
        end
        if not lost then
            for _, wall in ipairs(walls) do town:demolish(wall) end
        end
    end
end

-- Extra growth of the tier that a horde building serves in each faction.
local hordeTier = {3, 2, 2, 1, 1, 1, 1, 1, 1}
local hordeGrowth = {3, 4, 4, 8, 6, 7, 8, 6, 10}

local function room(town: W.Town, tier: number, growth: number): number
    local has, faction = C.building, town.faction
    local scale = if town:has(has.castle) then 4 elseif town:has(has.citadel) then 3 else 2
    local weekly = growth * scale // 2
    if tier == hordeTier[faction + 1] and (town:has(has.horde) or town:has(has.hordeUpg)) then
        weekly += hordeGrowth[faction + 1]
    end
    if town:has(has.horde2) or town:has(has.horde2Upg) then
        if faction == C.faction.rampart and tier == 5 then weekly += 2 end
        if faction == C.faction.inferno and tier == 3 then weekly += 3 end
    end
    return math.min(32767, G.measure("limit", weekly, {high = 32767}))
end

-- Each player's turn on a Monday caps the player's own towns and those
-- without an owner. An upgraded dwelling can hold plain recruits as well.
local function storage(e: E.TurnStarted, _: E.TurnStartedResult)
    local game, player = W.game, e.player
    if not player or game.weekday ~= C.weekday.monday or game.day <= 1 then return end
    for _, town in ipairs(game.towns) do
        local owner = town.owner
        if owner and owner ~= player then continue end
        for tier = 1, 7 do
            if not town:has(Buildings.dwelling(tier - 1)) then continue end
            local better = town:has(Buildings.dwelling(tier + 6))
            local plain = game:creature(town:unit(tier - 1))
            local unit = if better then game:creature(town:unit(tier + 6)) else plain
            if not plain or not unit then continue end
            local limit = room(town, tier, plain.growth)
            local stock, upgraded = town:recruits(tier - 1), if better then town:recruits(tier + 6) else 0
            local surplus = math.max(stock, upgraded) - limit
            if surplus <= 0 then continue end
            -- Credit the larger surplus just once.
            if owner and not owner.human and G.enabled("workforce") then Labor.retire(town, unit, surplus) end
            if stock > limit then town:setRecruits(tier - 1, limit) end
            if upgraded > limit then town:setRecruits(tier + 6, limit) end
        end
    end
end

local function upgrade(e: E.TrainingOffered, r: E.TrainingOfferedResult)
    local next = e.creature and e.creature.upgrade
    if r.target < 0 and e.built and next then r.target = next.id end
end

-- The grounds up to lava, then water, rock and the three roads.
local function roads(e: E.HeroNumber, r: E.HeroNumberResult)
    local steps = {10, 20, 5, 20, 25, 15, 5, 10}
    local fixed = {100, 0, 80, 65, 50}
    r.value = if e.id < #steps
        then G.measure("power", 100 + 3 * steps[e.id + 1], {rank = e.amount, low = 1, high = 1000})
        else fixed[e.id - #steps + 1]
end

local function marching(e: E.HeroNumber, r: E.HeroNumberResult)
    local rank = if e.hero then e.hero:skill(C.skill.pathfinding) else 0
    if rank > 0 then
        r.value = math.max(r.value, G.measure("limit", 0, {rank = math.min(rank, C.mastery.expert), high = 20}))
    end
end

-- Navigation strengthens troops that fight at sea.
local function crew(e: E.TroopStats, r: E.TroopStatsResult)
    local hero = assert(e.hero)
    if not e.battle or not hero.sailing then return end
    local rank = hero:rank(C.skill.navigation)
    if rank == 0 then return end
    local bonus = G.measure("power", 0, {rank = math.min(rank, C.mastery.expert), high = 3})
    r.attack += bonus
    r.defense += bonus
end

-- An Orb of Vulnerability on either side undoes the set.
local function ringSet(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero, caster = e.hero, W.game:hero(e.id)
    local orb = C.item.orbOfVulnerability
    if not hero or hero:wears(orb) or (caster and caster:wears(orb)) then return end
    if hero:wears(C.item.garnitureOfInterference) and hero:wears(C.item.surcoatOfCounterpoise)
        and hero:wears(C.item.bootsOfPolarity) then
        r.value += math.min(99, G.measure("chance", 0) // 100)
    end
end

-- 20 wood and ore, 10 of each rare material and gold, by resource.
local gift = table.freeze({20, 10, 20, 10, 10, 10, 12000})
local function endow(_: E.MapPrepared, _r: E.MapPreparedResult)
    for color = 0, 7 do
        local player = W.game:player(color)
        if not player then continue end
        for i, amount in ipairs(gift) do player:give(i - 1, amount) end
    end
end

-- The first building of a day leaves the town free for another one.
local builtOn = State.town("construction.day")
local function construct(e: E.Constructed, _: E.ConstructedResult)
    local town, today = e.town, W.game.day
    if builtOn:get(town) == today then return end
    builtOn:set(town, today)
    town.busy = false
end

-- A hero without troops travels like slow ones.
local function solo(e: E.HeroNumber, r: E.HeroNumberResult)
    if e.hero and #e.hero.army.troops == 0 then r.value = 3 end
end

-- What the features on single skills say in their definitions.
local function installRates()
    for id = 0, C.skill.last do
        for rank: C.Mastery = 1, 5 do
            local amount = G.skillRate(id, math.min(rank, C.mastery.expert), -1)
            if amount > 0 then W.game.rules:skillPower(id, rank, amount) end
        end
    end
end
local function skillRates(_: E.MapPrepared, _r: E.MapPreparedResult) installRates() end
local function loadedRates(_: E.Ready, _r: E.ReadyResult) installRates() end

return table.freeze({
    skillRates = skillRates, loadedRates = loadedRates,
    solo = solo,
    construct = construct,
    endow = endow,
    campaign = campaign, reveal = reveal, settlements = settlements, storage = storage, upgrade = upgrade, roads
    = roads, marching = marching, crew = crew, ringSet = ringSet,
})
