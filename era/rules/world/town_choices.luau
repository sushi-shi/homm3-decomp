--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local State = require("../api/state")
local Laws = require("./laws")
local Origins = require("../heroes/hero_origins")

local game, ui = W.game, W.ui
local castle, conflux = C.faction.castle, C.faction.conflux
local resource = C.resource

-- The builder's faction determines which rare resource costs extra.
local preferred = {
    resource.gems, resource.crystal, resource.gems, resource.mercury, resource.mercury,
    resource.sulfur, resource.crystal, resource.sulfur, resource.mercury,
}

local names = T.dragon_towns.names
local towns = {
    names.orb, names.bone, names.fang, names.tail, names.eye, names.liver, names.sinew, names.tongue,
    names.spine, names.heart, names.heel, names.scales, names.claw, names.blood, names.wing, names.paw,
}

-- The names that no town of the map has yet, from the first group with any.
local function unused(): {string}
    local taken: {[string]: boolean} = {}
    for _, town in ipairs(game.towns) do taken[town.name] = true end
    for _, suffix in ipairs({"", " II", " III"}) do
        local choices: {string} = {}
        for _, name in ipairs(towns) do
            local candidate = name() .. suffix
            if not taken[candidate] then table.insert(choices, candidate) end
        end
        if #choices > 0 then return choices end
    end
    return {"Dragonholm"}
end

-- A person who has cleared a Dragon Utopia may rebuild it as a town of the
-- hero's own faction.
local pictures = C.picture
local function rebuild(e: E.Visited, _: E.VisitedResult)
    local hero, site, words = e.hero, e.object, T.dragon_towns
    if not e.human or not hero or not site or site.kind ~= C.object.dragonCity or not site.emptied then return end
    local owner = hero.owner
    if not owner or owner ~= game.current then return end
    local faction: C.Faction = Origins.home(hero)
    local full = #game.towns >= 48
    if full or not site:roomForTown(faction) then
        ui:message(if full then words.townLimit() else words.noSpace(),
            {N.buildingPicture(faction), C.building.castle})
        return
    end

    local price: {number} = {}
    local bill = {pictures.townIcon, faction}
    local affordable = true
    for id = resource.wood, resource.gold do
        price[id] = G.measure("cost", 0, {
            rank = if id == preferred[faction + 1] then 1 else 0, resource = id, high = 1000000,
        })
        if owner:resource(id) < price[id] then affordable = false end
        table.insert(bill, pictures.smallWood + id)
        table.insert(bill, price[id])
    end
    if not affordable then
        ui:message(words.noSupplies(), bill)
        return
    end
    if not ui:ask(words.rebuild(), bill) then return end
    local choices = unused()
    local town = site:foundTown(owner, faction, choices[1], 3, C.fort.castle)
    if not town then return end
    if #choices > 1 then town:rename(choices[1 + G.roll(0, #choices - 1)]) end
    for id = resource.wood, resource.gold do owner:take(id, price[id]) end
    local gate = town.square
    if Laws.holds("everyGrail") and faction ~= conflux then town:build(C.building.holyGrail) end
    if gate then hero:teleport(gate) end
end

-- A set of factions, one bit for each.
type Selection = number
local selection = table.freeze({none = 0, all = 511})

local function allowed(mask: Selection, town: C.Faction): boolean
    return bit32.btest(mask, bit32.lshift(1, town))
end

-- The person marks the factions. The answer is offered again next time.
local kept = State.profile("neutral_towns.allowed", selection.all) :: State.Global<Selection>
local function choose(): Selection
    local last: Selection = kept:get()
    while true do
        local rows: {string}, marked: {number} = {}, {}
        for faction = castle, conflux do
            rows[faction + 1] = if faction == conflux and G.enabled("neutral_town") then T.neutral_town.name()
                else game:factionName(faction)
            if allowed(last, faction) then table.insert(marked, faction + 1) end
        end
        local answer = ui:check(T.neutral_towns.choose(), rows, marked)
        if not answer then return 0 end
        local mask: Selection = 0
        for _, row in ipairs(answer) do mask += bit32.lshift(1, row - 1) end
        if mask > 0 then
            kept:set(mask)
            return mask
        end
        last = 0
        ui:message(T.neutral_towns.noSelection())
    end
end

-- The tier of a creature and whether it is the upgraded form. The upgrades
-- of Conflux can have another tier than their dwelling.
local function rank(faction: C.Faction, unit: C.Creature): (C.Amount, boolean)
    for _, upgraded in ipairs({false, true}) do
        for tier = 1, 7 do
            local recruit = game.rules:bred(faction, tier + (if upgraded then 6 else -1))
            if recruit and recruit.id == unit then return tier, upgraded end
        end
    end
    local creature = game:creature(unit)
    return if creature then creature.tier else 0, false
end

-- The garrison keeps its numbers, tiers and upgrades.
local function convert(town: W.Town, mask: Selection)
    local before, army = town.faction, town.army
    if town.owner or allowed(mask, before) or not army then return end
    local choices: {C.Faction} = {}
    for faction = castle, conflux do
        if allowed(mask, faction) then table.insert(choices, faction) end
    end
    local faction = choices[1 + G.roll(0, #choices - 1)]
    local troops = army.troops
    local units: {C.Creature} = {}
    for i, troop in ipairs(troops) do
        local tier, upgraded = rank(before, troop.creature)
        local recruit = if tier >= 1 and tier <= 7 then game.rules:bred(faction, tier + (if upgraded then 6 else -1)) else nil
        if not recruit and tier >= 1 and tier <= 7 then return end
        units[i] = if recruit then recruit.id else troop.creature
    end
    if not town:become(faction) then return end
    for i, troop in ipairs(troops) do
        if troop.creature ~= units[i] then troop:become(units[i]) end
    end
end

local function settle(_: E.MapPrepared, _: E.MapPreparedResult)
    local mask = choose()
    if mask == 0 then return end
    for _, object in ipairs(game:objects(C.object.town)) do
        local town = object.town
        if town then convert(town, mask) end
    end
end

return table.freeze({rebuild = rebuild, settle = settle})
