--!strict
--@builtin
-- Table decisions run before a map exists, in the selected profile.
local api = require("./api")
local defaults = require("./generation_defaults")
local spell = require("./ids").spell
local templates = require("./generation_templates")
local banks = require("./generation_banks")
local creatures = require("./generation_creatures")
local choices = require("./generation_choices")

-- Ordinary spells share their native box and scroll level. Travel
-- spells have a separate scroll at level six. A dry map also removes
-- water travel from that scroll, by giving it the unused level seven.
local function spells(e: api.GenerationSpells, r: api.GenerationSpellsResult)
    for id = 0, 69 do
        local level = e.levels[id]
        if not e.water and (id == spell.summonBoat or id == spell.scuttleBoat or id == spell.waterWalk) then
            level = 7
        elseif id == spell.fly or id == spell.waterWalk or id == spell.dimensionDoor or id == spell.townPortal then
            level = 6
        end
        r.levels[id] = level
        r.scrolls[id] = not e.disabled[id] and e.hasSchool[id] and level >= 1 and level <= 6
        r.boxes[id] = not e.disabled[id] and level >= 1 and level <= 5
    end
end

local function profile(e: api.GenerationProfile, r: api.GenerationProfileResult)
    -- HeroesStartingParameters clears the campaign-only restriction even
    -- when Advanced Classes has its zero setting.
    r.expansionHeroes = api.profile.advanced_classes ~= nil
    -- The ERA generator excludes captives. The page can show older
    -- choices but a preset or a roll must never add a prison to the map.
    r.blocked[62] = true
    r.mapLimit, r.zoneLimit = e.mapLimit, e.zoneLimit
    r.snow, r.fixes = templates.snow, templates.fixes
    r.count = #defaults.definitions
    for i, d in defaults.definitions do
        local key = r.definitions[i-1]
        key.kind, key.variant, key.option = d.kind, d.variant, d.option or 0
        key.pictures = templates.count(d.kind, d.variant)
    end
end

-- Read each type before its variants. A zero is an explicit limit.
-- A type-specific zone limit counts individual subtypes, while the
-- general limit counts the whole type in a zone.
local function row(e: api.GenerationRow, r: api.GenerationRowResult)
    local d = defaults.lookup(e.kind, e.variant)
    local base, o, values = e.inherited, e.overrides, r.values
    local configured = e.kind ~= 83 and (o.enabled >= 0 or o.mapLimit >= 0 or
        o.zoneLimit >= 0 or o.value >= -1 or o.hasDensity)
    r.install = d ~= nil or configured or e.extended or
        (e.variant == -1 and (e.commonMap >= 0 or e.commonZone >= 0))

    values.enabled = base.enabled and not (d ~= nil and d.enabled == false)
    values.mapLimit = (d and d.map) or base.mapLimit
    values.zoneLimit = (d and d.zone) or base.zoneLimit
    values.value = (d and d.value) or base.value
    values.density = (d and d.density) or base.density
    if configured then
        if o.enabled >= 0 then values.enabled = o.enabled ~= 0 end
        if o.mapLimit >= 0 then values.mapLimit = o.mapLimit end
        if o.zoneLimit >= 0 then values.zoneLimit = o.zoneLimit end
        if o.value >= -1 then values.value = o.value end
        if o.hasDensity then values.density = o.density end
    end
    r.perKind = values.zoneLimit ~= -1
    if values.mapLimit == -1 then values.mapLimit = e.commonMap end
    if values.zoneLimit == -1 then values.zoneLimit = e.commonZone end
    if e.kind == 20 and e.variant >= 0 and values.value == -1 then
        local total = 0
        for i = 0, 3 do total += e.creatureValues[i] end
        values.value = math.min(total, 2147483647)
    end

    -- The ordinary Pyramid needs no option. New type 63 templates and
    -- extra dwellings or banks need a usable value or density as well.
    r.order = "ordinary"
    if e.kind == 93 and e.variant == 6 then
        r.order = "last"
    elseif e.kind == 63 and e.variant > 0 then
        local active = e.optionId >= 0 and e.optionId < 1000 and e.optionValue ~= 0
        if e.pictured and (e.listing or active) and (values.value > 0 or values.density > 0) then
            r.order = "extra"
        end
    elseif (d and d.extra) or (e.extended and (values.value > 0 or values.density > 0)) then
        r.order = "extra"
    end
end

local function randomLimit(old: number, draw: number, divisor: number): number
    if old > 100 then return math.floor((draw % 100) / divisor) end
    return draw % math.max(old, 2)
end

-- A zero factor leaves the amount alone and skips its shift word.
-- Multiply in the same 32-bit width as the plugin before the signed shift.
local function randomAmount(old: number, rolls: {read [number]: number}, at: number): (number, number)
    local amount = math.max(old, 2)
    local factor = rolls[at] % 15
    if factor == 0 then return amount, at+1 end
    local shifted = bit32.arshift(amount * factor, rolls[at+1] % 5)
    local result = if shifted < 0x80000000 then shifted else shifted - 0x100000000
    return result, at+2
end

local function edit(e: api.GenerationEdit, r: api.GenerationEditResult)
    local v = e.values
    local enabled, map, zone = v.enabled, v.mapLimit, v.zoneLimit
    local value, density = v.value, v.density
    r.extraRolls = 0
    if e.mode == "roll" then
        enabled = e.rolls[0] % 2 ~= 0
        map = randomLimit(map, e.rolls[1], 1)
        zone = randomLimit(zone, e.rolls[2], 2)
        local at: number
        value, at = randomAmount(value, e.rolls, 3)
        density, at = randomAmount(density, e.rolls, at)
        r.extraRolls = at-5
    end
    if e.mode ~= "generate" then
        map = math.clamp(map, 0, e.typeLimit)
        zone = math.clamp(zone, 0, map)
    end
    if map == 0 or zone == 0 or density == 0 or density < -1 then enabled = false end
    if density > 99999 then enabled = true end
    r.enabled = enabled
    r.mapLimit, r.zoneLimit = map, zone
    r.value, r.density = math.max(value, -1), math.clamp(density, -1, 99999)
    r.page = defaults.page(e.kind, e.subtype)
end

return {
    onGenerationProfile=api.at(300,profile),
    onGenerationHeroes=api.at(300,choices.heroes),
    onGenerationSeat=api.at(300,choices.seat),
    onGenerationSelection=api.at(300,choices.selection),
    onGenerationSpells=api.at(300,spells),
    onGenerationTemplate=api.at(300,templates.picture),
    onGenerationBank=api.at(300,banks.setup),
    onGenerationRoster=api.at(300,creatures.roster),
    onCreatureDefaults=api.at(300,creatures.defaults),
    onGenerationDwelling=api.at(300,creatures.dwelling),
    onGenerationOffer=api.at(300,creatures.offer),
    onGenerationRow=api.at(300,row),
    onGenerationEdit=api.at(300,edit),
}
