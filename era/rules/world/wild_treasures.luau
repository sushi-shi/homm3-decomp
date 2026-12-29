--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local I = C.item
local Draw = require("./world_draws")

local function banners(e: E.BankBanner, r: E.BankBannerResult)
    local bonus = if Draw.succeeds("wild_relics") then 1 else 0
    r.banners = bonus + (if e.object == 25 then 1 else 0)
end

local function rarities(e: E.Artifact, r: E.ArtifactResult)
    if e.id == I.slavasRingOfPower or e.id == I.crimsonShieldOfRetribution then r.rarity = 3 end
end

-- The first five counters measure spacing between drops. The last three
-- count rare items across the whole map, regardless of spacing.
local officers, relics, majors, minors, sets = 0, 1, 2, 3, 4
local shields, rings, axes = 5, 6, 7
local pools: {[number]: {number}} = {
    [officers] = {
        I.axeOfSmashing, I.mithrilMail, I.swordOfSharpness, I.helmOfImmortality, I.pendantOfSorcery,
        I.bootsOfHaste, I.bowOfSeeking, I.dragonEyeRing, I.hardenedShield,
    },
    [relics] = {I.magicWand, I.goldTowerArrow, I.monstersPower, I.dragonheart, I.gateKey},
    [majors] = {I.crimsonShieldOfRetribution, I.slavasRingOfPower},
    [minors] = {I.warlordsBanner},
    [sets] = {I.barbarianLordsAxeOfFerocity},
}
local limits: {[number]: number} = {
    [I.crimsonShieldOfRetribution] = shields, [I.slavasRingOfPower] = rings,
    [I.barbarianLordsAxeOfFerocity] = axes,
}

local function interval(counter: number): number
    return G.measure("limit", 0, {rank = counter + 1, low = 1, high = 32767})
end

local function intervals(e: E.WorldItems, r: E.WorldItemsResult)
    for i = officers, sets do r.counters[i] = G.roll(0, interval(i) - 1) end
    r.counters[shields] = e.copies[I.crimsonShieldOfRetribution]
    r.counters[rings] = e.copies[I.slavasRingOfPower]
    r.counters[axes] = e.copies[I.barbarianLordsAxeOfFerocity]
end

local function due(r: E.WorldItemResult, counter: number): boolean
    r.counters[counter] = math.min(2147483647, r.counters[counter] + 1)
    return r.counters[counter] >= interval(counter)
end

local function draw(e: E.WorldItem, r: E.WorldItemResult, counter: number)
    local cap = G.measure("limit", 0)
    local valid: {number} = {}
    for _, id in ipairs(pools[counter]) do
        if not e.available[id] or (id == I.slavasRingOfPower and not e.commanders) then continue end
        local limit = limits[id]
        if limit and r.counters[limit] >= cap then continue end
        table.insert(valid, id)
    end
    if #valid == 0 then return end
    r.id = valid[1 + G.roll(0, #valid - 1)]
    local limit = limits[r.id]
    if limit then r.counters[limit] += 1 end
    r.counters[counter] = 0
end

local function replace(e: E.WorldItem, r: E.WorldItemResult)
    if e.banned or e.custom or e.id < I.centaurAxe or e.id == I.armageddonsBlade or e.id >= I.magicWand then return end
    if e.id >= I.angelicAlliance then
        if due(r, sets) and not G.enabled("no_ferocity") then draw(e, r, sets) end
        return
    elseif e.quality == 16 then
        if due(r, relics) then draw(e, r, relics) end
        return
    end
    if e.quality == 8 and due(r, majors) then draw(e, r, majors) end
    if e.quality == 4 and due(r, minors) then draw(e, r, minors) end
    if r.id < 0 and e.commanders and e.quality >= 2 and e.quality <= 8 and due(r, officers) then
        draw(e, r, officers)
        r.minor = r.id >= 0
    end
end

return table.freeze({banners = banners, rarities = rarities, intervals = intervals, replace = replace})
