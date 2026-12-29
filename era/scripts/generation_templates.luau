--!strict
--@library
-- Original object masks have six rows of eight squares. The first
-- three rows hold the footprint in these templates. The other three
-- are clear. The visit square is always in the first row.
--
--              +--------+    Black Tower
--       walk   |#.######|    # walkable
--       visit  |.D......|    D entrance
--              +--------+
-- The low terrain bit means dirt. The high bit means water.
local api = require("./api")

type Picture = {
    kind: number, variant: number, name: string, walk: number, visit: number,
    allowed: number, terrain: number, category: number,
}

local objects: {[number]: {[number]: {Picture}}} = {}
local snow: {Picture} = {}
local fixes: {Picture} = {}

local function add(group: {Picture}?, kind: number, variant: number, name: string,
                   walk: number, visit: number, allowed: number, terrain: number, category: number?)
    local item: Picture = {kind=kind, variant=variant, name=name, walk=walk, visit=visit,
        allowed=allowed, terrain=terrain, category=category or 0}
    if group then
        table.insert(group, item)
    else
        if not objects[kind] then objects[kind] = {} end
        local types = objects[kind]
        if not types[variant] then types[variant] = {} end
        table.insert(types[variant], item)
    end
end

-- Creature Banks and RMG.objectGeneration
add(nil, 16, 21, "SANCT_WT.def", 0x3f3fff, 0x80, 0x100, 0x100)
add(nil, 16, 24, "avmnsion.def", 0x1fffff, 0x40, 0x1ff, 0x0ff)
add(nil, 16, 25, "avbone02.def", 0x1f3fff, 0x40, 0x1ff, 0x010)
add(nil, 16, 26, "avredtwr.def", 0xdfdfff, 0x20, 0x1ff, 0x0ff)
add(nil, 16, 27, "avblktwr.def", 0xbfffff, 0x40, 0x1ff, 0x0e3)
add(nil, 16, 27, "avblktgr.def", 0xbfffff, 0x40, 0x1ff, 0x014)
add(nil, 16, 27, "avblktsn.def", 0xbfffff, 0x40, 0x1ff, 0x008)
add(nil, 16, 28, "avivtow1.def", 0x3fffff, 0x80, 0x1ff, 0x008)
add(nil, 16, 28, "avivtow2.def", 0x3fffff, 0x80, 0x1ff, 0x002)
add(nil, 16, 29, "avcmetry.def", 0x1fffff, 0x40, 0x0c1, 0x0c1)
add(nil, 16, 29, "avcmetrs.def", 0x1fffff, 0x40, 0x008, 0x008)
add(nil, 16, 29, "avcmetrh.def", 0x1fffff, 0x40, 0x034, 0x034)
add(nil, 16, 30, "AVXbnk90.def", 0x3fffff, 0x80, 0x1ff, 0x0f7)
add(nil, 16, 30, "AVXbnk9s.def", 0x3fffff, 0x80, 0x1ff, 0x008)
add(nil, 16, 31, "AVXbnk80.def", 0xbfffff, 0x40, 0x1ff, 0x0ff)
add(nil, 142, 0, "avwrhswd.def", 0x3fffff, 0x80, 0x1ff, 0x0ff)
add(nil, 142, 1, "avwrhsmc.def", 0x3fffff, 0x80, 0x1ff, 0x0ff)
add(nil, 142, 2, "avwrhsor.def", 0x3fffff, 0x80, 0x1ff, 0x0ff)
add(nil, 142, 3, "avwrhssf.def", 0x3fffff, 0x80, 0x1ff, 0x0ff)
add(nil, 142, 4, "avwrhscr.def", 0x3fffff, 0x80, 0x1ff, 0x0ff)
add(nil, 142, 5, "avwrhsgm.def", 0x3fffff, 0x80, 0x1ff, 0x0ff)
add(nil, 142, 6, "avwrhsgl.def", 0x3fffff, 0x80, 0x1ff, 0x0ff)
add(nil, 142, 7, "avwrhsmt.def", 0x3fffff, 0x80, 0x1ff, 0x0ff)
add(nil, 144, 2, "AVSmgarn.def", 0x1f1fff, 0x40, 0x1ff, 0x0ff)
add(nil, 144, 6, "AVXgazeb.def", 0xbfffff, 0x40, 0x1ff, 0x0ff)

-- RMG.wog
add(snow, 38, 0, "AVSidol0.def", 0x7fffff, 0x80, 0x1ff, 0x0f7)
add(snow, 38, 0, "Z358O2.def", 0x7fffff, 0x80, 0x1ff, 0x008)
add(snow, 41, 0, "AVSlibr0.def", 0x0f3fff, 0x40, 0x1ff, 0x0f7)
add(snow, 41, 0, "Z358O3.def", 0x0f3fff, 0x40, 0x1ff, 0x008)
add(snow, 95, 0, "AVXtvrn0.def", 0x3fffff, 0x40, 0x1ff, 0x0f7)
add(snow, 95, 0, "Z358O7.def", 0x3fffff, 0x40, 0x1ff, 0x008)
add(snow, 100, 0, "AVSgzbo0.def", 0x7fffff, 0x80, 0x1ff, 0x0f7)
add(snow, 100, 0, "Z358O1.def", 0x7fffff, 0x80, 0x1ff, 0x008)
add(snow, 102, 0, "Z358O6.def", 0xbfffff, 0x40, 0x1ff, 0x008)
add(snow, 103, 0, "AvTCave.def", 0x1fbfff, 0x40, 0x0ff, 0x0f7)
add(snow, 103, 0, "z358o5.def", 0x1fbfff, 0x40, 0x0ff, 0x008)
add(snow, 112, 0, "AVMwndd0.def", 0xbfffff, 0x40, 0x1ff, 0x0f7)
add(snow, 113, 0, "AVSwtch0.def", 0xbfffff, 0x40, 0x1ff, 0x0f7)
add(snow, 113, 0, "Z358O4.def", 0xbfffff, 0x40, 0x1ff, 0x008)

-- RMG.wog fix lite
add(fixes, 63, 66, "sfzerk.def", 0x3fffff, 0x80, 0x1ff, 0x0ff, 1)
add(fixes, 25, 0, "AVSutop0.def", 0x8f830f, 0x40, 0x1ff, 0x0f7)
add(fixes, 25, 0, "UtopiaSN.def", 0x8f830f, 0x40, 0x1ff, 0x008)
add(fixes, 25, 0, "UtopiaWt.def", 0x8f830f, 0x40, 0x1ff, 0x100)
add(fixes, 35, 0, "AVXhils0.def", 0x3fffff, 0x80, 0x1ff, 0x002)
add(fixes, 35, 0, "AVXhilm0.def", 0x3fffff, 0x80, 0x1ff, 0x010)
add(fixes, 35, 0, "AVXhilr0.def", 0x3fffff, 0x80, 0x1ff, 0x020)
add(fixes, 35, 0, "AVXhilu0.def", 0x3fffff, 0x80, 0x1ff, 0x040)
add(fixes, 35, 0, "AVXhill0.def", 0x3fffff, 0x80, 0x1ff, 0x080)
add(fixes, 84, 0, "AVXgyne0.def", 0x1fffff, 0x40, 0x1ff, 0x005)
add(fixes, 84, 0, "AVXgysw0.def", 0x1fffff, 0x40, 0x1ff, 0x010)
add(fixes, 94, 0, "AVXstbl1.def", 0x3fffff, 0x80, 0x1ff, 0x008)
add(fixes, 96, 0, "AVStmpl0.def", 0x3fffff, 0x40, 0x1ff, 0x0f7)
add(fixes, 96, 0, "AVStmpl1.def", 0x3fffff, 0x40, 0x1ff, 0x008)
add(fixes, 104, 0, "AVSuniv0.def", 0x0f0f8f, 0x40, 0x1ff, 0x0f7)
add(fixes, 104, 0, "AVSuniv1.def", 0x0f0f8f, 0x40, 0x1ff, 0x008)
add(fixes, 108, 0, "AVXtomb0.def", 0x3fffff, 0x80, 0x1ff, 0x0f7)
add(fixes, 108, 0, "AVXtomb1.def", 0x3fffff, 0x80, 0x1ff, 0x008)

local function list(kind: number, variant: number): {Picture}?
    local types = objects[kind]
    return if types then types[variant] else nil
end

local function count(kind: number, variant: number): number
    local items = list(kind, variant)
    return if items then #items else 0
end

local function picture(e: api.GenerationTemplate, r: api.GenerationTemplateResult)
    r.use = false
    local target = r.picture
    if e.configured then
        -- A malformed replacement suppresses only this property index.
        if not e.valid then return end
        local chosen = e.picture
        target.kind, target.variant, target.name = chosen.kind, chosen.variant, chosen.name
        target.allowed, target.terrain = chosen.allowed, chosen.terrain
        target.category, target.flat = chosen.category, chosen.flat
        for y = 0, 5 do
            target.walk[y], target.visit[y] = chosen.walk[y], chosen.visit[y]
        end
        r.use = true
        return
    end
    local items = list(e.kind, e.variant)
    if e.source == "snow" then items = snow end
    if e.source == "fixes" then items = fixes end
    if not items then return end
    local chosen = items[e.index+1]
    if not chosen then return end
    target.kind, target.variant, target.name = chosen.kind, chosen.variant, chosen.name
    target.allowed, target.terrain = chosen.allowed, chosen.terrain
    target.category, target.flat = chosen.category, false
    for y = 0, 5 do
        target.walk[y] = if y < 3 then bit32.extract(chosen.walk, 16 - y*8, 8) else 255
        target.visit[y] = if y == 0 then chosen.visit else 0
    end
    r.use = true
end

return {count=count, snow=#snow, fixes=#fixes, picture=picture}
