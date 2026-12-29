--!strict
local E = require("../api/events")
local G = require("../api/game")

local borderGuard, keymaster, bank, dwelling, groupDwelling = 9, 10, 16, 17, 20
local pyramid, scroll, warehouse, academy, guild = 63, 93, 142, 144, 213

-- Type rows precede their variants. Omitted values inherit the type's
-- settings. Zero limits suppress a draw.
type Definition = {
    kind: number, variant: number, value: number?, density: number?,
    zone: number?, map: number?, owner: string?, disabled: boolean?,
}
local function landmark(variant: number, owner: string, value: number, density: number, zone: number?): Definition
    return {kind = pyramid, variant = variant, owner = owner, value = value, density = density, zone = zone}
end

local definitions: {Definition} = {
    {kind = borderGuard, variant = -1, disabled = true},
    {kind = keymaster, variant = -1, disabled = true},
    {kind = bank, variant = -1, zone = 5},
    {kind = bank, variant = 11, value = 1500, density = 80},
    {kind = bank, variant = 12, value = 1000, density = 100},
    {kind = bank, variant = 13, value = 15000, density = 50, disabled = true},
    {kind = bank, variant = 14, value = 15000, density = 50, disabled = true},
    {kind = bank, variant = 15, value = 15000, density = 50, disabled = true},
    {kind = bank, variant = 16, value = 15000, density = 50, disabled = true},
    {kind = bank, variant = 17, value = 1500, density = 80},
    {kind = bank, variant = 18, value = 1500, density = 80},
    {kind = bank, variant = 19, value = 1500, density = 80},
    {kind = bank, variant = 20, value = 1500, density = 80},
    {kind = bank, variant = 21, value = 2500, density = 100},
    {kind = bank, variant = 24, value = 5000, density = 50},
    {kind = bank, variant = 25, value = 1500, density = 100, disabled = true},
    {kind = bank, variant = 26, value = 4000, density = 20},
    {kind = bank, variant = 27, value = 1500, density = 100},
    {kind = bank, variant = 28, value = 7000, density = 100, disabled = true},
    {kind = bank, variant = 29, value = 1500, density = 100},
    {kind = bank, variant = 30, value = 3500, density = 80},
    {kind = bank, variant = 31, value = 9500, density = 70},
    {kind = dwelling, variant = 95}, {kind = dwelling, variant = 96},
    {kind = dwelling, variant = 97}, {kind = dwelling, variant = 98},
    {kind = dwelling, variant = 99}, {kind = dwelling, variant = 100},
    {kind = groupDwelling, variant = -1, density = 20},
    {kind = groupDwelling, variant = 0}, {kind = groupDwelling, variant = 1},
    {kind = 55, variant = -1, zone = 4}, {kind = 57, variant = -1, zone = 1},
    {kind = pyramid, variant = -1, zone = 1, map = 256},
    {kind = pyramid, variant = 0, zone = 3},
    landmark(2, "potion_fountains", 4000, 80),
    landmark(3, "mysterious_dwelling", 7000, 60, 3),
    landmark(8, "junk_merchant", 4000, 100),
    landmark(9, "arcane_tower", 8000, 40),
    landmark(10, "sphinxes", 9000, 30),
    landmark(11, "sphinxes", 9000, 30),
    landmark(12, "sphinxes", 9000, 30),
    landmark(13, "sphinxes", 9000, 30),
    landmark(14, "magic_mushrooms", 9000, 30),
    landmark(15, "death_chamber", 10000, 20),
    landmark(18, "magic_mushrooms", 9000, 30),
    landmark(20, "transformation_altar", 10000, 20),
    landmark(21, "summoning_stones", 10000, 20),
    landmark(22, "forgotten_shrine", 9000, 30),
    landmark(23, "magic_mushrooms", 9000, 30),
    landmark(24, "alms_house", 4000, 50),
    landmark(29, "magic_mushrooms", 9000, 30),
    landmark(32, "battle_academy", 8000, 30),
    landmark(33, "palace_of_dreams", 8000, 30),
    landmark(48, "potion_fountains", 3000, 100),
    landmark(50, "living_skull", 10000, 20),
    landmark(51, "market_of_time", 10000, 30),
    landmark(52, "artificer", 5000, 50),
    landmark(57, "adventure_cave", 6000, 30, 2),
    landmark(62, "school_of_wizardry", 10000, 30, 3),
    landmark(65, "emerald_tower", 10000, 30),
    landmark(66, "mirror", 9000, 40),
    {kind = 84, variant = -1, zone = 5},
    {kind = 88, variant = 0, zone = 6},
    {kind = 89, variant = -1, zone = 4},
    {kind = 90, variant = -1, zone = 3},
    {kind = scroll, variant = 1, zone = 6, map = 96},
    {kind = scroll, variant = 2, zone = 5, map = 64},
    {kind = scroll, variant = 3, zone = 4, map = 48},
    {kind = scroll, variant = 4, value = 5000, zone = 3, map = 32},
    {kind = scroll, variant = 5, value = 8000, zone = 2, map = 24},
    {kind = scroll, variant = 6, value = 12500, zone = 1, map = 16},
    {kind = 95, variant = -1, zone = 2},
    {kind = 97, variant = -1, zone = 1},
    {kind = 99, variant = -1, zone = 1},
    {kind = 100, variant = -1, zone = 4},
    {kind = 102, variant = -1, zone = 5},
    {kind = 109, variant = -1, zone = 4},
    {kind = 112, variant = -1, zone = 4},
    {kind = warehouse, variant = 0, value = 2250, density = 30, zone = 1},
    {kind = warehouse, variant = 1, value = 2500, density = 30, zone = 1},
    {kind = warehouse, variant = 2, value = 2250, density = 30, zone = 1},
    {kind = warehouse, variant = 3, value = 2500, density = 30, zone = 1},
    {kind = warehouse, variant = 4, value = 2500, density = 30, zone = 1},
    {kind = warehouse, variant = 5, value = 2500, density = 30, zone = 1},
    {kind = warehouse, variant = 6, value = 6000, density = 30, zone = 1},
    {kind = warehouse, variant = 7, value = 6000, density = 30, zone = 1},
    {kind = academy, variant = 2, value = 3000, density = 50, map = 32},
    {kind = academy, variant = 6, value = 1500, density = 50, zone = 2, map = 32},
    {kind = guild, variant = -1, value = 1000, density = 50, zone = 1},
    {kind = guild, variant = 0},
}

local function definition(kind: number, variant: number): Definition?
    for _, entry in ipairs(definitions) do
        if entry.kind == kind and entry.variant == variant then return entry end
    end
    return nil
end

-- Each walk byte describes eight tiles. Only the first three rows of
-- these templates can be blocked and the entrance is in the first.
-- Black Tower       passable #    entrance E
--                   #.######      .E......
--                   ########      ........
--                   ########      ........
type Picture = {
    kind: number, variant: number, name: string, walk: number, visit: number,
    allowed: number, terrain: number, category: number,
}
local function image(kind: number, variant: number, name: string, walk: number, visit: number,
                     allowed: number, terrain: number, category: number?): Picture
    return {
        kind = kind, variant = variant, name = name, walk = walk, visit = visit,
        allowed = allowed, terrain = terrain, category = category or 0,
    }
end

local objects = {
    image(bank, 21, "SANCT_WT.def", 0x3f3fff, 0x80, 0x100, 0x100),
    image(bank, 24, "avmnsion.def", 0x1fffff, 0x40, 0x1ff, 0x0ff),
    image(bank, 25, "avbone02.def", 0x1f3fff, 0x40, 0x1ff, 0x010),
    image(bank, 26, "avredtwr.def", 0xdfdfff, 0x20, 0x1ff, 0x0ff),
    image(bank, 27, "avblktwr.def", 0xbfffff, 0x40, 0x1ff, 0x0e3),
    image(bank, 27, "avblktgr.def", 0xbfffff, 0x40, 0x1ff, 0x014),
    image(bank, 27, "avblktsn.def", 0xbfffff, 0x40, 0x1ff, 0x008),
    image(bank, 28, "avivtow1.def", 0x3fffff, 0x80, 0x1ff, 0x008),
    image(bank, 28, "avivtow2.def", 0x3fffff, 0x80, 0x1ff, 0x002),
    image(bank, 29, "avcmetry.def", 0x1fffff, 0x40, 0x0c1, 0x0c1),
    image(bank, 29, "avcmetrs.def", 0x1fffff, 0x40, 0x008, 0x008),
    image(bank, 29, "avcmetrh.def", 0x1fffff, 0x40, 0x034, 0x034),
    image(bank, 30, "AVXbnk90.def", 0x3fffff, 0x80, 0x1ff, 0x0f7),
    image(bank, 30, "AVXbnk9s.def", 0x3fffff, 0x80, 0x1ff, 0x008),
    image(bank, 31, "AVXbnk80.def", 0xbfffff, 0x40, 0x1ff, 0x0ff),
    image(dwelling, 95, "ZAVG173.def", 0x3f3fff, 0x80, 0x1ff, 0x0ff),
    image(dwelling, 96, "ZAVG192.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(dwelling, 97, "ZAVG193.def", 0x3fffff, 0x40, 0x1ff, 0x0ff),
    image(dwelling, 98, "ZAVG194.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(dwelling, 99, "ZAVG195.def", 0x1f1fff, 0x40, 0x1ff, 0x0ff),
    image(dwelling, 100, "ZAVG196.def", 0x3fffff, 0x40, 0x1ff, 0x0ff),
    image(warehouse, 0, "avwrhswd.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(warehouse, 1, "avwrhsmc.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(warehouse, 2, "avwrhsor.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(warehouse, 3, "avwrhssf.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(warehouse, 4, "avwrhscr.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(warehouse, 5, "avwrhsgm.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(warehouse, 6, "avwrhsgl.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(warehouse, 7, "avwrhsmt.def", 0x3fffff, 0x80, 0x1ff, 0x0ff),
    image(academy, 2, "AVSmgarn.def", 0x1f1fff, 0x40, 0x1ff, 0x0ff),
    image(academy, 6, "AVXgazeb.def", 0xbfffff, 0x40, 0x1ff, 0x0ff),
}

local snow = {
    image(38, 0, "AVSidol0.def", 0x7fffff, 0x80, 0x1ff, 0x0f7),
    image(38, 0, "Z358O2.def", 0x7fffff, 0x80, 0x1ff, 0x008),
    image(41, 0, "AVSlibr0.def", 0x0f3fff, 0x40, 0x1ff, 0x0f7),
    image(41, 0, "Z358O3.def", 0x0f3fff, 0x40, 0x1ff, 0x008),
    image(95, 0, "AVXtvrn0.def", 0x3fffff, 0x40, 0x1ff, 0x0f7),
    image(95, 0, "Z358O7.def", 0x3fffff, 0x40, 0x1ff, 0x008),
    image(100, 0, "AVSgzbo0.def", 0x7fffff, 0x80, 0x1ff, 0x0f7),
    image(100, 0, "Z358O1.def", 0x7fffff, 0x80, 0x1ff, 0x008),
    image(102, 0, "Z358O6.def", 0xbfffff, 0x40, 0x1ff, 0x008),
    image(103, 0, "AvTCave.def", 0x1fbfff, 0x40, 0x0ff, 0x0f7),
    image(103, 0, "z358o5.def", 0x1fbfff, 0x40, 0x0ff, 0x008),
    image(112, 0, "AVMwndd0.def", 0xbfffff, 0x40, 0x1ff, 0x0f7),
    image(113, 0, "AVSwtch0.def", 0xbfffff, 0x40, 0x1ff, 0x0f7),
    image(113, 0, "Z358O4.def", 0xbfffff, 0x40, 0x1ff, 0x008),
}

local fixes = {
    image(pyramid, 66, "sfzerk.def", 0x3fffff, 0x80, 0x1ff, 0x0ff, 1),
    image(25, 0, "AVSutop0.def", 0x8f830f, 0x40, 0x1ff, 0x0f7),
    image(25, 0, "UtopiaSN.def", 0x8f830f, 0x40, 0x1ff, 0x008),
    image(25, 0, "UtopiaWt.def", 0x8f830f, 0x40, 0x1ff, 0x100),
    image(35, 0, "AVXhils0.def", 0x3fffff, 0x80, 0x1ff, 0x002),
    image(35, 0, "AVXhilm0.def", 0x3fffff, 0x80, 0x1ff, 0x010),
    image(35, 0, "AVXhilr0.def", 0x3fffff, 0x80, 0x1ff, 0x020),
    image(35, 0, "AVXhilu0.def", 0x3fffff, 0x80, 0x1ff, 0x040),
    image(35, 0, "AVXhill0.def", 0x3fffff, 0x80, 0x1ff, 0x080),
    image(84, 0, "AVXgyne0.def", 0x1fffff, 0x40, 0x1ff, 0x005),
    image(84, 0, "AVXgysw0.def", 0x1fffff, 0x40, 0x1ff, 0x010),
    image(94, 0, "AVXstbl1.def", 0x3fffff, 0x80, 0x1ff, 0x008),
    image(96, 0, "AVStmpl0.def", 0x3fffff, 0x40, 0x1ff, 0x0f7),
    image(96, 0, "AVStmpl1.def", 0x3fffff, 0x40, 0x1ff, 0x008),
    image(104, 0, "AVSuniv0.def", 0x0f0f8f, 0x40, 0x1ff, 0x0f7),
    image(104, 0, "AVSuniv1.def", 0x0f0f8f, 0x40, 0x1ff, 0x008),
    image(108, 0, "AVXtomb0.def", 0x3fffff, 0x80, 0x1ff, 0x0f7),
    image(108, 0, "AVXtomb1.def", 0x3fffff, 0x80, 0x1ff, 0x008),
}

local function template(e: E.GenerationTemplate): Picture?
    if e.source == "snow" then return snow[e.index + 1] end
    if e.source == "fixes" then return fixes[e.index + 1] end
    if e.source == "object" then
        local index = e.index
        for _, pic in ipairs(objects) do
            if pic.kind == e.kind and pic.variant == e.variant then
                if index == 0 then return pic end
                index -= 1
            end
        end
    end
    return nil
end

local function picture(e: E.GenerationTemplate, r: E.GenerationTemplateResult)
    r.use = false
    local out = r.picture
    if e.configured then
        if not e.valid then return end
        local pic = e.picture
        out.name = pic.name
        out.kind = pic.kind
        out.variant = pic.variant
        out.category = pic.category
        out.flat = pic.flat
        out.allowed = pic.allowed
        out.terrain = pic.terrain
        for i = 0, #out.walk - 1 do
            out.walk[i] = pic.walk[i]
            out.visit[i] = pic.visit[i]
        end
    else
        local pic = template(e)
        if not pic then return end
        out.name = pic.name
        out.kind = pic.kind
        out.variant = pic.variant
        out.category = pic.category
        out.flat = false
        out.allowed = pic.allowed
        out.terrain = pic.terrain
        for i = 0, #out.walk - 1 do
            out.walk[i] = if i < 3 then bit32.extract(pic.walk, 16 - 8 * i, 8) else 255
            out.visit[i] = if i == 0 then pic.visit else 0
        end
    end
    r.use = true
end

local function profile(e: E.GenerationProfile, r: E.GenerationProfileResult)
    r.expansionHeroes = G.enabled("extension_heroes") or (G.provider("careers") ~= nil)
    r.blocked[62] = true -- Prison
    r.mapLimit = e.mapLimit
    r.zoneLimit = e.zoneLimit
    r.snow = #snow
    r.fixes = #fixes
    r.count = #definitions
    for i, d in ipairs(definitions) do
        local key = r.definitions[i - 1]
        key.kind = d.kind
        key.variant = d.variant
        local count = 0
        for _, pic in ipairs(objects) do
            if pic.kind == d.kind and pic.variant == d.variant then count += 1 end
        end
        key.pictures = count
    end
end

return table.freeze({definition = definition, picture = picture, profile = profile})
