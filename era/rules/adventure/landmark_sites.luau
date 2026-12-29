--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")

-- Map subtypes are shared by the map legend, the computer's valuation and the visit.
local sites = table.freeze({
    dwelling = 3, merchant = 8, tower = 9, air = 14, water = 18, altar = 20,
    stones = 21, earth = 23, alms = 24, fire = 29, academy = 32, palace = 33,
    skull = 50, market = 51, school = 62, mirror = 66,
})

local schools: {read [number]: number?} = {
    [sites.air] = C.skill.airMagic,
    [sites.water] = C.skill.waterMagic,
    [sites.earth] = C.skill.earthMagic,
    [sites.fire] = C.skill.fireMagic,
}

local owners: {read [number]: string?} = {
    [sites.dwelling] = "mysterious_dwelling",
    [sites.merchant] = "junk_merchant",
    [sites.tower] = "arcane_tower",
    [sites.altar] = "transformation_altar",
    [sites.stones] = "summoning_stones",
    [sites.alms] = "alms_house",
    [sites.academy] = "battle_academy",
    [sites.palace] = "palace_of_dreams",
    [sites.skull] = "living_skull",
    [sites.market] = "market_of_time",
    [sites.school] = "school_of_wizardry",
    [sites.mirror] = "mirror",
}

local function owns(id: number): boolean
    if schools[id] then return G.feature() == "magic_mushrooms" end
    return owners[id] == G.feature()
end

local function claim(e: E.Visit, r: E.VisitResult): boolean
    if not owns(e.site) then return false end
    r.reply = "claim"
    r.seen = true
    return true
end

local function minimum(stat: number): number
    return if stat < 2 then 0 else 1
end

local function machine(id: number): boolean
    return id == C.skill.ballistics or id == C.skill.artillery or id == C.skill.firstAid
end

local function roomInPack(e: E.Visit): boolean
    for i = 0, #e.items - 1 do
        if e.items[i].id < 0 then return true end
    end
    return false
end

local function allowedItem(e: E.Visit, id: number): boolean
    return id >= C.item.centaurAxe and id <= C.item.gateKey
        and id ~= C.item.highlightedSlot and id ~= C.item.artifactLock
        and not e.banned[id] and e.prices[id] >= 0
end

return table.freeze({
    id = sites,
    schools = schools,
    primary = table.freeze({"Attack", "Defense", "Spell Power", "Knowledge"}),
    goods = table.freeze({"wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold", "mithril"}),
    towns = table.freeze({"Castle", "Rampart", "Tower", "Inferno", "Necropolis", "Dungeon",
        "Stronghold", "Fortress", "Conflux", "Neutral"}),
    maxInt = 2147483647,
    owns = owns,
    claim = claim,
    minimum = minimum,
    machine = machine,
    roomInPack = roomInPack,
    allowedItem = allowedItem,
})
