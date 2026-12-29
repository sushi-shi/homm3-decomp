--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

local castle, stronghold, fortress, conflux = 0, 6, 7, 8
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

local function choose(e: E.TownTypes, r: E.TownTypesResult)
    r.box.kind = "check"
    r.box.count = #e.names
    r.box.text = T.neutral_towns.choose()
    r.deny = T.neutral_towns.noSelection()
    for i = 0, #e.names - 1 do
        r.box.marks[i] = e.last < 0 or allowed(e.last, i)
        r.box.rows[i] = if i == conflux and G.enabled("neutral_town") then T.neutral_town.name() else e.names[i]
    end
end

local function convert(e: E.TownSelection, r: E.TownSelectionResult)
    if allowed(e.allowed, e.faction) then return end
    local choices: {number} = {}
    for town = castle, conflux do
        if allowed(e.allowed, town) then table.insert(choices, town) end
    end
    if #choices == 0 then return end

    local faction = choices[1 + G.roll(0, #choices - 1)]
    r.faction = faction
    for i = 0, #e.tiers - 1 do
        local tier = e.tiers[i]
        if tier >= 0 and tier < 7 then r.line[i] = tier end
    end
    r.level = if faction == castle then 4 elseif faction == stronghold or faction == fortress then 3 else 5
end

return table.freeze({utopia = utopia, construction = construction, choose = choose, convert = convert})
