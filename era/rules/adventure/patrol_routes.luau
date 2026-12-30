--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Encounters = require("./patrol_encounters")
local Goods = require("./mission_goods")
local Sites = require("./patrol_sites")
local Troops = require("./patrol_troops")

local function bundle(resource: C.Resource): number
    return if resource == C.resource.gold then 200 else Goods.dailyProduction(resource)
end

-- One of the fourteen creatures of a faction: a level from 0 and the upgrade.
local function townsman(faction: C.Faction, tier: number, upgraded: number): C.Creature
    local creature = W.game.rules:bred(faction, tier + C.townDwelling.upgraded1 * upgraded)
    return if creature then creature.id else C.creature.none
end

-- A merchant has a treasure or a minor artifact, each as likely as another.
local function ware(): C.Quality
    local treasures, minor = 0, 0
    for id = C.item.centaursAxe, C.item.ironfistOfTheOgre do
        local artifact = W.game:artifact(id)
        if not artifact or artifact.banned or artifact.disabled then continue end
        if artifact.quality == C.quality.treasure then treasures += 1
        elseif artifact.quality == C.quality.minor then minor += 1 end
    end
    return if G.roll(1, math.max(1, treasures + minor)) <= treasures then C.quality.treasure else C.quality.minor
end

-- The terms are drawn once, when somebody hides. Nothing for a merchant
-- without an artifact or for creatures that this game lacks.
local function terms(): Sites.Site?
    local kind: Sites.Encounter = G.roll(Sites.encounter.stash, Sites.encounter.captives)
    local resource: C.Resource, quantity: C.Amount, unit: C.Creature, other: C.Creature, subtype: C.Amount,
        variant: C.Amount = C.resource.wood, 0, C.creature.none, C.creature.none, 0, 0
    if kind == Sites.encounter.stash then
        resource = G.roll(C.resource.wood, C.resource.gold)
        local size = G.roll(5, 13)
        unit = G.roll(C.faction.castle, C.faction.fortress) * 14 + size - 5
        subtype = G.roll(15, 25)
        quantity = size * bundle(resource)
    elseif kind == Sites.encounter.merchant then
        local id = W.game:drawArtifact(ware())
        local artifact = if id then W.game:artifact(id) else nil
        if not artifact then return nil end
        subtype = artifact.id
        resource = G.roll(C.resource.wood, C.resource.gold)
        quantity = 2 ^ math.max(C.quality.treasure, artifact.quality)
            * (if resource == C.resource.gold then 1000 else 2 * bundle(resource))
    elseif kind == Sites.encounter.instructor then
        -- Which troops, by what they are compared, and whether the least of it counts.
        subtype, variant, quantity = G.roll(Troops.group.all, Troops.group.flying),
            G.roll(Troops.order.level, Troops.order.training), G.roll(C.flag.no, C.flag.yes)
    elseif kind == Sites.encounter.mentor then
        subtype, variant, resource = G.roll(C.primary.attack, C.primary.knowledge), G.roll(1, 3),
            G.roll(C.resource.wood, C.resource.gold)
        quantity = variant * 5 * bundle(resource)
    elseif kind == Sites.encounter.spirit then quantity = G.roll(1, 5)
    elseif kind == Sites.encounter.necromancer then
        subtype, quantity, variant = G.roll(Encounters.taste.lowly, Encounters.taste.untrained),
            G.roll(1, 3), G.roll(0, 2)
    elseif kind == Sites.encounter.collector then quantity = G.roll(75, 125)
    elseif kind == Sites.encounter.conflict then
        local faction = G.roll(C.faction.castle, C.faction.conflux)
        local enemy, tier = (faction + 3 + G.roll(0, 3)) % C.faction.count, G.roll(0, 6)
        unit = townsman(faction, tier, G.roll(0, 1))
        other = townsman(enemy, math.min(6, tier + 1 + G.roll(0, 2)), G.roll(0, 1))
        if unit < C.creature.first or other < C.creature.first then return nil end
        quantity = G.roll(4, 12)
    else
        subtype = math.clamp(W.game.day, 1, 999970) + G.roll(10, 30)
        quantity = G.roll(50, 100) * subtype // 500 * 500
        resource = C.resource.gold
    end
    return {kind = kind, resource = resource, quantity = quantity, unit = unit, other = other,
        subtype = subtype, variant = variant}
end

-- Try one random square. Only bare land without somebody hides anybody.
local function hide()
    local game = W.game
    local square = game:square(G.roll(0, game.size - 1), G.roll(0, game.size - 1),
        G.roll(C.layer.surface, game.layers - 1))
    if not square or not square.clear or Sites.at(square) then return end
    local site = terms()
    if site then Sites.hide(square, site) end
end

local function scatter(_: E.MapPrepared, _: E.MapPreparedResult)
    local game = W.game
    for _ = 1, game.size * game.size * game.layers // 36 do hide() end
end

-- Each Scouting rank or instrument extends the search by four squares.
-- 22 18 10 14 23
-- 17  6  2  7 19
-- 13  5  @  3 11
-- 21  9  4  8 15
-- 25 16 12 20 24
local path = {
    {0, 0}, {0, -1}, {1, 0}, {0, 1}, {-1, 0},
    {-1, -1}, {1, -1}, {1, 1}, {-1, 1},
    {0, -2}, {2, 0}, {0, 2}, {-2, 0},
    {1, -2}, {2, 1}, {-1, 2}, {-2, -1},
    {-1, -2}, {2, -1}, {1, 2}, {-2, 1},
    {-2, -2}, {2, -2}, {2, 2}, {-2, 2},
}

local function range(rank: number): number
    return G.measure("limit", 5, {rank = rank, low = 1, high = #path})
end

local function search(e: E.TurnStarted, _: E.TurnStartedResult)
    local player, game = e.player, W.game
    if not player or game.day == 1 then return end
    hide()
    for _, hero in ipairs(player.heroes) do
        -- An encounter may have cost one of the next heroes.
        local home = if hero.owner == player then hero.square else nil
        if not home then continue end
        local rank = hero:skill(C.skill.scouting)
        if hero:wears(C.item.speculum) then rank += 1 end
        if hero:wears(C.item.spyglass) then rank += 1 end
        for step = 1, range(rank) do
            local square = game:square(home.x + path[step][1], home.y + path[step][2], home.z)
            -- The hero's own square counts wherever it is.
            if square and (step == 1 or square.clear) and Encounters.meet(hero, square) then break end
        end
    end
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local extra = range(1) - range(0)
    if extra <= 0 then return end
    for _, id in ipairs({C.item.speculum, C.item.spyglass}) do
        local glass = W.game:artifact(id)
        if glass then
            glass.description = T.night_patrols.searchRange({description = glass.description, squares = extra})
        end
    end
end

return table.freeze({scatter = scatter, search = search, describe = describe})
