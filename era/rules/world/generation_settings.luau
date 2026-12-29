--!strict
local E = require("../api/events")
local G = require("../api/game")
local Objects = require("./generation_objects")

local bank, dwelling, groupDwelling, prison, pyramid, seer, scroll = 16, 17, 20, 62, 63, 83, 93
local warehouse, academy, guild = 142, 144, 213
local maxValue = 2147483647

local function dwellingEnabled(variant: number): boolean
    if variant < 80 or variant > 100 then return true end
    return G.enabled(if variant < 89 then "elite_dwellings" else "wild_dwellings")
end

-- The Conflux and Golem Factory use the mean weekly value over all
-- four slots. The first resident determines which zone can take the offer.
local function offer(e: E.GenerationOffer, r: E.GenerationOfferResult)
    for i = 0, #r.prices - 1 do r.prices[i] = -1 end
    local first = e.units[0]
    local single = e.kind == dwelling
    if first.id < 0 or (single and not dwellingEnabled(e.variant)) then return end
    local slots = if single then 1 else #e.units
    local total = 0
    for i = 0, slots - 1 do
        local unit = e.units[i]
        if unit.id < 0 then continue end
        local price = if single and e.value >= 0 then e.value else unit.value
        local weekly = math.min(maxValue, price * unit.growth)
        total += weekly
        if unit.town >= 0 and e.towns > 0 then
            local matching = e.counts[unit.town]
            total += weekly * matching // e.towns + price * (if single then matching else e.towns) // 2
        end
    end
    r.prices[first.town + 1] = math.min(maxValue, total // slots)
end

local function row(e: E.GenerationRow, r: E.GenerationRowResult)
    local overrides = e.overrides
    local configured = e.kind ~= seer and (overrides.enabled >= 0 or overrides.mapLimit >= 0
        or overrides.zoneLimit >= 0 or overrides.value >= -1 or overrides.hasDensity)
    r.install = configured or e.extended or (e.variant == -1 and (e.commonMap >= 0 or e.commonZone >= 0))

    local v = r.values
    local inherited = e.inherited
    v.enabled = inherited.enabled
    v.zoneLimit = inherited.zoneLimit
    v.mapLimit = inherited.mapLimit
    v.value = inherited.value
    v.density = inherited.density

    local site = e.kind == pyramid and e.variant > 0
    local d = Objects.definition(e.kind, e.variant)
    if d then
        r.install = true
        if d.disabled then v.enabled = false end
        v.zoneLimit = d.zone or v.zoneLimit
        v.mapLimit = d.map or v.mapLimit
        v.value = d.value or v.value
        v.density = d.density or v.density
    elseif site and e.scatter then
        -- A site from another rule may request scattering for an existing
        -- pyramid subtype with no generation settings of its own.
        r.install = true
        if v.value < 0 then v.value = 5000 end
        if v.density < 0 then v.density = 50 end
    end

    if configured then
        if overrides.enabled >= 0 then v.enabled = overrides.enabled ~= 0 end
        if overrides.mapLimit >= 0 then v.mapLimit = overrides.mapLimit end
        if overrides.zoneLimit >= 0 then v.zoneLimit = overrides.zoneLimit end
        if overrides.value >= -1 then v.value = overrides.value end
        if overrides.hasDensity then v.density = overrides.density end
    end
    r.perKind = v.zoneLimit >= 0
    if v.mapLimit < 0 then v.mapLimit = e.commonMap end
    if v.zoneLimit < 0 then v.zoneLimit = e.commonZone end
    if e.kind == groupDwelling and e.variant >= 0 and v.value < 0 then
        local sum = 0
        for i = 0, #e.creatureValues - 1 do sum += e.creatureValues[i] end
        v.value = math.min(maxValue, sum)
    end

    -- Standard dwellings already have one draw each, including 80..100.
    r.order = "ordinary"
    if e.kind == dwelling and not dwellingEnabled(e.variant) then
        r.install = true
        v.enabled = false
    elseif e.kind == scroll and e.variant == 6 then
        r.order = "last"
    elseif e.variant >= 0 and e.pictured then
        if site then
            local owner = if d then d.owner else nil
            if e.scatter or (owner and G.enabled(owner)) then r.order = "extra" end
        elseif e.kind == bank and e.variant >= 11 and e.variant <= 20 then
            if G.enabled("wild_banks") then r.order = "extra" end
        elseif (d and (e.kind == bank or e.kind == groupDwelling or e.kind == warehouse or e.kind == academy or e.kind == guild))
            or (e.extended and (v.value > 0 or v.density > 0)) then
            r.order = "extra"
        end
    end
end

local pages = {
    -- Places
    {7, 13, 14, 22, 28, 30, 31, 35, 38, 48, 49, 51, 56, 57, 58, 60, 64, 78, 80, 94, 95, 96, 97, 99, 105, 106, 108, 110, guild},
    -- Learning, income, banks, dwellings and prisons
    {2, 4, 23, 32, 41, 47, 61, 81, 88, 89, 90, 92, 100, 102, 104, 107, 113},
    {39, 55, 109, 112, warehouse},
    {bank, 24, 25, 84, 85},
    {dwelling, groupDwelling},
    {prison},
    -- Landmarks depend on subtype. Treasure and boxes have their own pages.
    {pyramid},
    {12, 29, 76, 79, 82, 86, 101},
    {6},
}
local function page(kind: number, subtype: number): number
    if kind == pyramid and subtype == 0 then return 1 end
    if kind == academy then return if subtype == 2 or subtype == 6 then 1 else 0 end
    for i, group in ipairs(pages) do
        if table.find(group, kind) then return i - 1 end
    end
    return -1
end

local function edit(e: E.GenerationEdit, r: E.GenerationEditResult)
    local v = e.values
    local enabled, map, zone = v.enabled, v.mapLimit, v.zoneLimit
    local value, density = v.value, v.density
    r.page = page(e.kind, e.subtype)
    r.extraRolls = 0
    if e.mode == "roll" then
        -- The settings stream previews seven words. A zero multiplier
        -- leaves the shift word available for the next field.
        enabled = e.rolls[0] % 2 == 1
        map = if map > 100 then e.rolls[1] % 100 else e.rolls[1] % math.max(map, 2)
        zone = if zone > 100 then e.rolls[2] % 100 // 2 else e.rolls[2] % math.max(zone, 2)
        local cursor = 3
        local function amount(original: number): number
            local base = math.max(2, original)
            local factor = e.rolls[cursor] % 15
            cursor += 1
            if factor == 0 then return base end
            local shift = e.rolls[cursor] % 5
            cursor += 1
            return math.min(maxValue, base * factor // (2 ^ shift))
        end
        value = amount(value)
        density = amount(density)
        r.extraRolls = cursor - 5
    end
    if e.mode ~= "generate" then
        map = math.clamp(map, 0, math.max(e.typeLimit, 0))
        zone = math.clamp(zone, 0, map)
    end
    r.enabled = enabled and map ~= 0 and zone ~= 0 and density ~= 0 and density >= -1
    r.mapLimit = math.max(-1, map)
    r.zoneLimit = math.max(-1, zone)
    r.value = math.max(-1, value)
    r.density = math.clamp(density, -1, 99999)
end

return table.freeze({offer = offer, row = row, edit = edit})
