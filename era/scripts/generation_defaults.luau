--!strict
--@library
-- The additional random map treasures and the Generation Settings pages.
-- A -1 variant is the fallback for a whole object type. Missing columns
-- use that fallback, then the limits of the selected template.
export type Definition = {
    kind: number, variant: number, extra: boolean?, enabled: boolean?,
    map: number?, zone: number?, value: number?, density: number?, option: number?,
}

local definitions: {Definition} = {
    -- RMG_CustomizeObjectProperties.era (wog_RMG_CustomizeObjectProperties.json): Border Guards
    -- and Keymaster's Tents are no treasures. Tents stand only where a Border Guard needs one.
    {kind=9, variant=-1, enabled=false},
    {kind=10, variant=-1, enabled=false},
    -- Objects_CreatureBanksExtender.era (wog_CreatureBanks.json): WoG's banks 11 to 20, the
    -- Beholders' Sanctuary and eight banks after Horn of the Abyss. Some are switched off there.
    {kind=16, variant=-1, zone=5},
    {kind=16, variant=11, extra=true, value=1500, density=80},
    {kind=16, variant=12, extra=true, value=1000, density=100},
    {kind=16, variant=13, extra=true, enabled=false, value=15000, density=50},
    {kind=16, variant=14, extra=true, enabled=false, value=15000, density=50},
    {kind=16, variant=15, extra=true, enabled=false, value=15000, density=50},
    {kind=16, variant=16, extra=true, enabled=false, value=15000, density=50},
    {kind=16, variant=17, extra=true, value=1500, density=80},
    {kind=16, variant=18, extra=true, value=1500, density=80},
    {kind=16, variant=19, extra=true, value=1500, density=80},
    {kind=16, variant=20, extra=true, value=1500, density=80},
    {kind=16, variant=21, extra=true, value=2500, density=100},
    {kind=16, variant=24, extra=true, value=5000, density=50},
    {kind=16, variant=25, extra=true, enabled=false, value=1500, density=100},
    {kind=16, variant=26, extra=true, value=4000, density=20},
    {kind=16, variant=27, extra=true, value=1500, density=100},
    {kind=16, variant=28, extra=true, enabled=false, value=7000, density=100},
    {kind=16, variant=29, extra=true, value=1500, density=100},
    {kind=16, variant=30, extra=true, value=3500, density=80},
    {kind=16, variant=31, extra=true, value=9500, density=70},
    -- RMG_CustomizeObjectProperties.era: the game's Elemental Conflux and Golem Factory, which
    -- its own generator leaves out. Their value is the one of their creatures.
    {kind=20, variant=-1, density=20},
    {kind=20, variant=0, extra=true},
    {kind=20, variant=1, extra=true},
    {kind=55, variant=-1, zone=4},
    {kind=57, variant=-1, zone=1},
    -- Objects_WoGObjectsExtender.era (wog_scripts_rmg.json of WoG Scripts): the objects of the
    -- scripts, each with its option. The first is the Pyramid of the game.
    {kind=63, variant=-1, map=256, zone=1},
    {kind=63, variant=0, zone=3},
    {kind=63, variant=2, extra=true, value=4000, density=80, option=17},
    {kind=63, variant=3, extra=true, zone=3, value=7000, density=60, option=15},
    {kind=63, variant=8, extra=true, value=4000, density=100, option=108},
    {kind=63, variant=9, extra=true, value=8000, density=40, option=104},
    {kind=63, variant=10, extra=true, value=9000, density=30, option=141},
    {kind=63, variant=11, extra=true, value=9000, density=30, option=141},
    {kind=63, variant=12, extra=true, value=9000, density=30, option=141},
    {kind=63, variant=13, extra=true, value=9000, density=30, option=141},
    {kind=63, variant=14, extra=true, value=9000, density=30, option=110},
    {kind=63, variant=15, extra=true, value=10000, density=20, option=70},
    {kind=63, variant=18, extra=true, value=9000, density=30, option=110},
    {kind=63, variant=20, extra=true, value=10000, density=20, option=14},
    {kind=63, variant=21, extra=true, value=10000, density=20, option=32},
    {kind=63, variant=22, extra=true, value=9000, density=30, option=60},
    {kind=63, variant=23, extra=true, value=9000, density=30, option=110},
    {kind=63, variant=24, extra=true, value=4000, density=50, option=18},
    {kind=63, variant=29, extra=true, value=9000, density=30, option=110},
    {kind=63, variant=32, extra=true, value=8000, density=30, option=16},
    {kind=63, variant=33, extra=true, value=8000, density=30, option=11},
    {kind=63, variant=48, extra=true, value=3000, density=100, option=17},
    {kind=63, variant=50, extra=true, value=10000, density=20, option=12},
    {kind=63, variant=51, extra=true, value=10000, density=30, option=109},
    {kind=63, variant=52, extra=true, value=5000, density=50, option=26},
    {kind=63, variant=57, extra=true, zone=2, value=6000, density=30, option=30},
    {kind=63, variant=62, extra=true, zone=3, value=10000, density=30, option=28},
    {kind=63, variant=65, extra=true, value=10000, density=30, option=44},
    {kind=63, variant=66, extra=true, value=9000, density=40, option=52},
    -- RMG_CustomizeObjectProperties.era: limits for the game's own treasures.
    {kind=84, variant=-1, zone=5},
    {kind=88, variant=0, zone=6},
    {kind=89, variant=-1, zone=4},
    {kind=90, variant=-1, zone=3},
    -- Scrolls by the level of the spell during generation.
    {kind=93, variant=1, map=96, zone=6},
    {kind=93, variant=2, map=64, zone=5},
    {kind=93, variant=3, map=48, zone=4},
    {kind=93, variant=4, map=32, zone=3, value=5000},
    {kind=93, variant=5, map=24, zone=2, value=8000},
    {kind=93, variant=6, map=16, zone=1, value=12500},
    {kind=95, variant=-1, zone=2},
    {kind=97, variant=-1, zone=1},
    {kind=99, variant=-1, zone=1},
    {kind=100, variant=-1, zone=4},
    {kind=102, variant=-1, zone=5},
    {kind=109, variant=-1, zone=4},
    {kind=112, variant=-1, zone=4},
    -- Objects_CommonHotaObjectsPack.era: the warehouses, the colosseum and the gazebo.
    {kind=142, variant=0, extra=true, zone=1, value=2250, density=30},
    {kind=142, variant=1, extra=true, zone=1, value=2500, density=30},
    {kind=142, variant=2, extra=true, zone=1, value=2250, density=30},
    {kind=142, variant=3, extra=true, zone=1, value=2500, density=30},
    {kind=142, variant=4, extra=true, zone=1, value=2500, density=30},
    {kind=142, variant=5, extra=true, zone=1, value=2500, density=30},
    {kind=142, variant=6, extra=true, zone=1, value=6000, density=30},
    {kind=142, variant=7, extra=true, zone=1, value=6000, density=30},
    {kind=144, variant=2, extra=true, map=32, value=3000, density=50},
    {kind=144, variant=6, extra=true, map=32, zone=2, value=1500, density=50},
    -- RMG_CustomizeObjectProperties.era: the Freelancer's Guild of the game.
    {kind=213, variant=-1, zone=1, value=1000, density=50},
    {kind=213, variant=0, extra=true},
}

local byType: {[number]: {[number]: Definition}} = {}
for _, row in definitions do
    if not byType[row.kind] then byType[row.kind] = {} end
    byType[row.kind][row.variant] = row
end

local function lookup(kind: number, variant: number): Definition?
    local entries = byType[kind]
    return if entries then entries[variant] else nil
end

local pages: {[number]: number} = {}
local function assign(page: number, kinds: {number})
    for _, kind in kinds do pages[kind] = page end
end

assign(0, {7,13,14,22,28,30,31,35,38,48,49,51,56,57,58,60,64,78,80,94,95,96,97,99,105,106,108,110,144,213}) -- Place
assign(1, {2,4,23,32,41,47,61,81,88,89,90,92,100,102,104,107,113}) -- Learning
assign(2, {39,55,109,112,142}) -- Income
assign(3, {16,24,25,84,85}) -- Bank
assign(4, {17,20}) -- Dwelling
assign(5, {62}) -- Prison
assign(7, {12,29,76,79,82,86,101}) -- Treasure
assign(8, {6}) -- Box

local function page(kind: number, subtype: number): number
    if kind == 144 and (subtype == 2 or subtype == 6) then return 1 end
    if kind == 63 then return if subtype == 0 then 1 else 6 end
    return pages[kind] or -1
end

return {definitions=definitions, lookup=lookup, page=page}
