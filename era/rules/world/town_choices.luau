--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")

local game, ui = W.game, W.ui
local castle, conflux = 0, 8
local resource = C.resource

-- The builder's faction determines which rare resource costs extra.
local preferred = {
    resource.gems, resource.crystal, resource.gems, resource.mercury, resource.mercury,
    resource.sulfur, resource.crystal, resource.sulfur, resource.mercury,
}

local function utopia(e: E.AdventureEnd, r: E.AdventureEndResult)
    if e.visit.object == 25 and e.arrived and e.sameObject and e.progress.empty
        and e.visit.human and e.currentPlayer then
        r.task = "town"
    end
end

local names = T.dragon_towns.names
local towns = {
    names.orb, names.bone, names.fang, names.tail, names.eye, names.liver, names.sinew, names.tongue,
    names.spine, names.heart, names.heel, names.scales, names.claw, names.blood, names.wing, names.paw,
}

-- A first unused name is ready if the placement succeeds. Only a built
-- town spends a draw, from the first group with any unused names.
local function townName(e: E.DragonTown): string
    local taken: {[string]: boolean} = {}
    for i = 0, e.towns - 1 do taken[e.existing[i]] = true end
    for _, suffix in ipairs({"", " II", " III"}) do
        local choices: {string} = {}
        for _, name in ipairs(towns) do
            local candidate = name() .. suffix
            if not taken[candidate] then table.insert(choices, candidate) end
        end
        if #choices > 0 then
            local pick = if e.accepted and #choices > 1 then G.roll(0, #choices - 1) else 0
            return choices[1 + pick]
        end
    end
    return ""
end

local function construction(e: E.DragonTown, r: E.DragonTownResult)
    local text = T.dragon_towns
    if e.towns >= 48 or not e.clear then
        r.message = if e.towns >= 48 then text.townLimit() else text.noSpace()
        return
    end

    r.name = townName(e)
    if e.accepted then return end
    r.fort = 3
    r.guild = 3
    r.build = true
    for i = 0, #e.stock - 1 do
        local price = G.measure("cost", 0, {
            rank = if i == preferred[e.faction + 1] then 1 else 0,
            resource = i, high = 1000000,
        })
        r.price[i] = price
        if e.stock[i] < price then r.build = false end
    end
    r.message = if r.build then text.rebuild() else text.noSupplies()
end

local function allowed(mask: number, town: number): boolean
    return bit32.btest(mask, bit32.lshift(1, town))
end

-- The person marks the factions. The answer is offered again next time.
local kept = State.profile("neutral_towns.allowed", 511)
local function choose(): number
    local last = kept:get()
    while true do
        local rows: {string}, marked: {number} = {}, {}
        for faction = castle, conflux do
            rows[faction + 1] = if faction == conflux and G.enabled("neutral_town") then T.neutral_town.name()
                else game:factionName(faction)
            if allowed(last, faction) then table.insert(marked, faction + 1) end
        end
        local answer = ui:check(T.neutral_towns.choose(), rows, marked)
        if not answer then return 0 end
        local mask = 0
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
local function rank(faction: number, unit: number): (number, boolean)
    for _, upgraded in ipairs({false, true}) do
        for tier = 1, 7 do
            local recruit = game:recruit(faction, tier, upgraded)
            if recruit and recruit.id == unit then return tier, upgraded end
        end
    end
    local creature = game:creature(unit)
    return if creature then creature.tier else 0, false
end

-- The garrison keeps its numbers, tiers and upgrades.
local function convert(town: W.Town, mask: number)
    local before, army = town.faction, town.army
    if town.owner or allowed(mask, before) or not army then return end
    local choices: {number} = {}
    for faction = castle, conflux do
        if allowed(mask, faction) then table.insert(choices, faction) end
    end
    local faction = choices[1 + G.roll(0, #choices - 1)]
    local troops = army.troops
    local units: {number} = {}
    for i, troop in ipairs(troops) do
        local tier, upgraded = rank(before, troop.creature)
        local recruit = if tier >= 1 and tier <= 7 then game:recruit(faction, tier, upgraded) else nil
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

return table.freeze({utopia = utopia, construction = construction, settle = settle})
