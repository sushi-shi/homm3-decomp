--!strict
--@library
-- WoG's additions to CRTRAITS. Attributes use the game's signed 32-bit
-- field. The dragon flag alone occupies its high bit. The scenario's
-- Creature handlers see these values after the table is complete.
local api = require("./api")

local wide, fly, shoot, breath, alive = 1, 2, 4, 8, 16
local king1, king2, king3, mind = 0x80, 0x100, 0x200, 0x400
local melee, fire, twice, free = 0x1000, 0x4000, 0x8000, 0x10000
local noMorale, undead, heads, fireball = 0x20000, 0x40000, 0x80000, 0x100000
local dragon = -2147483648

type Unit = {sprite: string, sound: string, town: number, tier: number, flags: number}
local units: {[number]: Unit} = {}
local function add(id: number, sprite: string, sound: string, town: number, tier: number, flags: number)
    units[id] = {sprite=sprite, sound=sound, town=town, tier=tier, flags=flags}
end

-- The shipped extended fixes give War Zealots two strikes, preserve
-- the Gorynych king bit and remove fire immunity from Ghosts and Messengers.
add(150, "zm150z.def", "aagl", 0, 6, wide + fly + alive + king2 + free)
add(151, "zm151z.def", "godr", 1, 6, wide + fly + breath + alive + king1 + dragon)
add(152, "zm152z.def", "gtit", 2, 6, alive + king3 + mind + melee + twice)
add(153, "zm153z.def", "advl", 3, 6, alive + king2 + free)
add(154, "zm154z.def", "ghdr", 4, 6, wide + fly + king1 + mind + noMorale + undead + dragon)
add(155, "zm155z.def", "bkdr", 5, 6, wide + fly + breath + alive + king1 + mind + dragon)
add(156, "zm156z.def", "bmth", 6, 6, wide + fly + alive + king1)
add(157, "zm157z.def", "chyd", 7, 6, wide + alive + king1 + free + heads)
add(158, "zm158z.def", "phoe", 8, 6, wide + fly + breath + alive + king1 + fire)
add(159, "zm159g.def", "wrth", -1, 2, fly + mind + noMorale)
add(160, "zm160g.def", "aagl", -1, 6, mind + fire + noMorale)
add(161, "zm161g.def", "aagl", -1, 6, mind + fire + noMorale)
add(162, "zm162g.def", "aagl", -1, 6, mind + fire + noMorale)
add(163, "zm163g.def", "aagl", -1, 6, mind + fire + noMorale)
add(164, "zm164gd.def", "sglm", -1, 5, mind + noMorale)
add(165, "zm165gd.def", "sglm", -1, 5, mind + noMorale)
add(166, "zm166gd.def", "sglm", -1, 5, mind + noMorale)
add(167, "zm167gd.def", "sglm", -1, 5, mind + noMorale)
add(168, "zm168dg.def", "bkdr", -1, 6,
    wide + fly + king1 + breath + mind + free + noMorale + heads + dragon)
add(169, "zm169zl.def", "zelt", -1, 4, alive + melee + twice)
add(170, "zm170sw.def", "hcrs", -1, 4, alive + fireball)
add(171, "zm171sr.def", "hcrs", -1, 4, alive + fireball)
add(172, "zm172n.def", "bgor", -1, 5, wide + breath + mind + noMorale)
add(173, "zm173m.def", "aagl", -1, 2, alive)

-- The defending commander uses the same appearance as the attacker.
add(174, "zm174npc.def", "crus", 0, 6, fly)
add(175, "zm175npc.def", "monk", 1, 6, fly)
add(176, "zm176npc.def", "lich", 2, 6, fly)
add(177, "zm177npc.def", "sgrg", 3, 6, fly)
add(178, "zm178npc.def", "gnol", 4, 6, fly + mind + noMorale + undead)
add(179, "zm179npc.def", "pfoe", 5, 6, fly)
add(180, "zm180npc.def", "trll", 6, 6, fly)
add(181, "zm181npc.def", "amag", 7, 6, fly)
add(182, "zm182npc.def", "geni", 8, 6, fly + mind + noMorale)

add(192, "zm192z.def", "ecnt", 1, 2, wide + alive + melee + twice)
add(193, "zm193z.def", "monk", -1, 5, fly + alive)
add(194, "zm194z.def", "monk", -1, 3, alive)
add(195, "zm195z.def", "bgor", -1, 5, wide + breath + alive + fire + noMorale)
add(196, "zm196z.def", "ghdr", 4, 6,
    wide + fly + breath + king1 + mind + melee + noMorale + undead + fireball + dragon)

local dwellings = {
    150,151,152,153,154,155,156,157,158,
    171,170,168,172,164,169,173,192,193,194,195,196,
}

local function roster(e: api.GenerationRoster, r: api.GenerationRosterResult)
    for id = 150, 196 do
        local source = units[if id >= 183 and id < 192 then id-9 else id]
        local target = r.units[id-150]
        target.sprite, target.sound = source.sprite, source.sound
        target.town, target.tier = source.town, source.tier
        target.attributes = source.flags + (if e.shots[id] > 0 then shoot else 0)
    end
    for i, unit in dwellings do r.dwellings[i-1] = unit end
end

-- An additional site may borrow one of the native dwelling portraits.
-- A separate image uses its own frame even if no portrait is available.
local function dwelling(e: api.GenerationDwelling, r: api.GenerationDwellingResult)
    for i = 0, 3 do
        r.creatures[i] = if i == 0 or e.kind == 20 then e.creatures[i] else -1
    end
    local frames = if e.frames > 0 and e.frames <= e.limit then e.frames else e.standard
    r.frame = if e.frame >= 0 and e.frame < frames then e.frame
        elseif e.variant < frames then e.variant else -1
    r.imageFrame = if e.imageFrame >= 0 and e.imageFrame <= 65535 then e.imageFrame else 0
end

-- Pandora's Boxes, Seer Huts and the live creature table all use the
-- same tiers for the upgraded elementals. Weekly traits come later.
local function defaults(e: api.CreatureDefaults, r: api.CreatureDefaultsResult)
    r.tiers[123], r.tiers[125], r.tiers[129] = 2, 4, 3
    if e.generating then return end
    -- A Centaur can learn archery at the sixth rank. In that case
    -- combat needs the shooter flag even before it acquires ammunition.
    r.shots[14] = if e.ranks then 0 else 12
    r.shots[15] = 12
    if e.ranks then r.shooters[14] = true end
end

-- Preserve the width of the intermediate totals, including values
-- supplied by a player in the settings file.
local function signed(n: number): number
    local low = n % 0x100000000
    return if low < 0x80000000 then low else low - 0x100000000
end

local function divide(value: number, by: number): number
    return if value < 0 then math.ceil(value/by) else math.floor(value/by)
end

-- A single dwelling uses its configured price per creature. A multi-unit
-- dwelling uses all four native costs, including empty slots in the
-- denominator. Only the first unit determines which zone can take it.
local function offer(e: api.GenerationOffer, r: api.GenerationOfferResult)
    for i = 0, 9 do r.prices[i] = -1 end
    local first = e.units[0]
    if first.id == -1 then return end
    local slot = first.town + 1
    if e.kind == 17 then
        local ai = if e.value >= 0 then e.value else first.value
        local same = if first.town == -1 then 0 else e.counts[first.town]
        local price = signed(ai * first.growth)
        if e.towns > 0 then price += divide(signed(price * same), e.towns) end
        price += divide(signed(ai * same), 2)
        r.prices[slot] = math.max(-1, signed(price))
        return
    end

    local total = -1
    for i = 0, 3 do
        local unit = e.units[i]
        if unit.id == -1 then continue end
        local price = signed(unit.value * unit.growth)
        if unit.town == -1 then
            total += price
        elseif e.towns > 0 then
            total += price + divide(signed(price * e.counts[unit.town]), e.towns)
                + math.floor(signed(unit.value * e.towns) / 2)
        end
    end
    r.prices[slot] = math.max(-1, math.floor(signed(total) / 4))
end

return {roster=roster, dwelling=dwelling, defaults=defaults, offer=offer}
