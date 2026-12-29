--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")

local V = require("../api/visit")
local sites = V.sites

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
    return owns(e.site) and V.claim(e, r, e.site)
end

local function minimum(stat: number): number
    return if stat < 2 then 0 else 1
end

local function machine(id: number): boolean
    return id == C.skill.ballistics or id == C.skill.artillery or id == C.skill.firstAid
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
    roomInPack = V.hasRoom,
    allowedItem = allowedItem,
})
