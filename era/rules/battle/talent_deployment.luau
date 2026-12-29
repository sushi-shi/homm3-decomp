--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local G = require("../api/game")
local W = require("../api/world")
local Rows = require("./talent_rows")
local N = require("../api/numbers")
local unit, spell = C.creature, C.spell

local function holds(battle: W.Battle, side: number, id: number): boolean
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.slot > 0 and stack.creature == id then return true end
    end
    return false
end

local function signedByte(n: number): number
    return (n + 128) % 256 - 128
end

-- The two sides act in order. A Blood Dragon takes precedence over a
-- Dracolich. The Baron can only lower the opposing hero's luck to zero.
local function auras(e: E.BattleSetup, _: E.BattleSetupResult)
    -- That option lets the same creatures work during the whole battle.
    if G.enabled("creature_auras") then return end
    local battle = e.battle
    for side = 0, 1 do
        local ours, theirs = battle:hero(side), battle:hero(1 - side)
        if ours then
            if holds(battle, side, unit.supremeArchangel) then ours.moraleBonus = signedByte(ours.moraleBonus + 1) end
            if holds(battle, side, unit.ghostBehemoth) then ours.luckBonus = signedByte(ours.luckBonus + 2) end
        end
        if theirs then
            if holds(battle, side, unit.hellBaron) then theirs.luckBonus = math.max(0, theirs.luckBonus - 1) end
            if holds(battle, side, unit.bloodDragon) then
                theirs.moraleBonus = signedByte(theirs.moraleBonus - 2)
            elseif holds(battle, side, unit.dracolich) then
                theirs.moraleBonus = signedByte(theirs.moraleBonus - 1)
            end
        end
    end
end

local innate: {[number]: number} = {
    [unit.lordOfThunder] = spell.airShield,
    [unit.arcticSharpshooter] = spell.airShield,
    [unit.fireMessenger] = spell.protectFire,
    [unit.earthMessenger] = spell.protectEarth,
    [unit.airMessenger] = spell.protectAir,
    [unit.waterMessenger] = spell.protectWater,
    [unit.warZealot] = spell.magicMirror,
    [unit.sylvanCentaur] = spell.mirth,
}

local function ward(out: E.TalentWard, id: number, rank: number, turns: number)
    out.spell = id
    out.rank = rank
    out.turns = turns
end

local function refresh(stack: E.StackPowers): boolean
    if stack.banner == 8 then return true end
    for i = 0, #stack.rows - 1 do
        if stack.rows[i].kind == string.byte("R") then return true end
    end
    return false
end

local function renew(e: E.StackTrigger, r: E.StackTriggerResult)
    local id = e.stack.unit
    if e.step == "turn" and refresh(e.stack) then r.rearm = true end
    if id == unit.ghostBehemoth then
        r.counters = 2
    elseif id >= unit.emissaryOfWar and id <= unit.emissaryOfLore then
        r.counters = 0
    end

    local enchantment = innate[id]
    local used = 0
    if enchantment then
        ward(r.wards[0], enchantment, 3, 1000)
        used = 1
    elseif id == unit.sacredPhoenix or id == unit.hellSteed or id == unit.lavaSharpshooter then
        ward(r.wards[0], spell.fireShield, 1, 1000)
        used = 1
        if id == unit.sacredPhoenix then
            ward(r.wards[1], spell.slayer, 3, 1000)
            used = 2
        end
    end
    if e.prayer then ward(r.wards[used], spell.prayer, 3, 1000) end
end

-- An earned promotion grants only newly unlocked enchantments. The
-- highest tier applies to the bearer before the allies check resistance.
local function enchant(e: E.StackTrigger, r: E.StackTriggerResult)
    if e.stack.rank < 0 then return end
    local rows = e.stack.rows
    for i = e.cursor, #rows - 1 do
        local row = rows[i]
        local level = row.level
        local kind = string.char(row.kind)
        if kind == "s" then
            if level == 0 or row.detail > spell.acidBreath or (e.earlier >= 0 and row.previous >= level) then
                continue
            end
            local out = r.wards[0]
            ward(out, row.detail, math.min(level, 3), 999)
            if level >= 4 then
                out.scope = if level == 6 then "both" else "allies"
                out.resisted = level > 4
            end
        elseif e.earlier < 0 and e.round >= 1 and (kind == "u" or kind == "U" or kind == "l") then
            if kind == "u" and e.round ~= 1 or kind == "U" and e.round % 4 ~= 1 then continue end
            local count = Rows.whole(e.stack.count * level / 100 + 0.5)
            if count < 1 or row.detail > unit.dracolich then continue end
            r.unit = row.detail
            r.count = count
            r.clone = kind == "l"
            r.redraw = e.round > 1
        else
            continue
        end
        if i + 1 < #rows then r.resume = i + 1 end
        return
    end
end

local function guards(e: E.StackTrigger, r: E.StackTriggerResult)
    if e.stack.unit ~= unit.santaGremlin then return end
    local id = unit.gremlin
    local count = Rows.single(e.stack.initial)
    if e.profession >= 0 then
        id = e.profession // 2 * 14
        if id == unit.centaur then
            id = unit.dwarf
            count = math.max(1, e.stack.initial // 2)
        elseif id == unit.airElemental then
            id = unit.pixie
        end
    end
    for i = 0, #e.stack.rows - 1 do
        local row = e.stack.rows[i]
        if row.kind ~= string.byte("G") then continue end
        if row.detail == string.byte("=") then
            if row.level == 1 then id += 1 end
        else
            count = Rows.modify(count, row)
        end
    end
    if count < 1 or id > unit.dracolich then return end
    r.unit = id
    r.count = N.bounded(Rows.whole(count))
    r.copies = 6
    r.stationary = true
    r.multiplier = e.multiplier
end

return table.freeze({auras = auras, renew = renew, enchant = enchant, guards = guards})
