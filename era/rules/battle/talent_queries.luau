--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local Rows = require("./talent_rows")
local unit, spell = C.creature, C.spell

-- Claws have already reduced the supplied defense. Compare their result
-- with the earned reduction applied to the full value, including Frenzy.
local function armor(e: E.StackTalent, r: E.StackTalentResult)
    local stack = e.stack
    if stack.commander or e.base <= 0 then return end
    if stack.unit == unit.ghostBehemoth then
        r.value = 0
        return
    end
    local whole = e.base
    if stack.unit == unit.behemoth then
        whole = Rows.whole(whole + e.original * 0.4)
    elseif stack.unit == unit.ancientBehemoth then
        whole = Rows.whole(whole + e.original * 0.8)
    end
    local banner = if stack.banner == 6 then 25 else 0
    local percent = banner
    for i = 0, #stack.rows - 1 do
        local row = stack.rows[i]
        if row.kind == string.byte("b") then
            percent = math.min(100, banner + math.max(0, Rows.modify(0, row)))
            break
        end
    end
    r.value = math.min(r.value, Rows.whole(whole * (100 - percent) / 100))
end

local function angels(id: number): boolean
    return id == unit.angel or id == unit.archangel or id == unit.supremeArchangel
end

local function devils(id: number): boolean
    return id == unit.devil or id == unit.archDevil or id == unit.hellBaron
end

local function rivals(attacker: number, enemy: number): boolean
    if angels(attacker) then return devils(enemy) end
    if devils(attacker) then return angels(enemy) end
    if attacker == unit.blackDragon or attacker == unit.darknessDragon then
        return enemy == unit.titan or enemy == unit.lordOfThunder
    elseif attacker == unit.titan or attacker == unit.lordOfThunder then
        return enemy == unit.blackDragon or enemy == unit.darknessDragon
    end
    return false
end

local function hatred(e: E.StackTalent, r: E.StackTalentResult)
    if rivals(e.stack.unit, e.enemy) then r.value = 50 end
    for i = 0, #e.stack.rows - 1 do
        local row = e.stack.rows[i]
        if row.kind == string.byte("h") and row.detail == e.enemy then
            -- An explicit matchup overrides even natural hatred.
            local scale = if row.level > 200 then 200 - row.level else row.level
            r.value = scale * 10
        end
    end
end

local function discount(e: E.StackTalent, r: E.StackTalentResult)
    local mage = e.stack.unit == unit.mage or e.stack.unit == unit.archMage
    local value = if mage then e.original else 0
    for i = 0, #e.stack.rows - 1 do
        local row = e.stack.rows[i]
        if row.kind == string.byte("C") then
            value = Rows.modify(value, row)
            r.value = math.max(r.value, Rows.whole(value))
        end
    end
end

-- Lowercase school wards also stop helpful magic. The digit ranges
-- give maximum spell levels, separately for hostile and all casters.
local schools: {[string]: number} = {a = 1, f = 2, w = 4, e = 8}
local wards: {[string]: {number}} = {
    C = {spell.iceBolt, spell.frostRing},
    L = {spell.lightningBolt, spell.chainLightning, spell.titanBolt},
    R = {spell.armageddon},
    M = {spell.meteorShower},
    I = {spell.implosion},
    B = {spell.blind},
    K = {spell.berserk},
    H = {spell.hypnotize},
    S = {spell.slow},
    O = {spell.fireWall, spell.fireball, spell.landMine, spell.armageddon, spell.fireShield, spell.inferno},
    m = {spell.blind, spell.berserk, spell.sorrow, spell.hypnotize, spell.forgetfulness},
}

local function protected(e: E.StackTalent, code: number): boolean
    if code >= string.byte("6") and code <= string.byte(":") then
        return e.level <= code - string.byte("5")
    end
    local key = string.char(code)
    local lower = string.lower(key)
    local school = schools[lower]
    if school then
        return (key == lower or not e.friendly) and bit32.band(e.schools, school) ~= 0
    end
    if e.friendly then return false end
    if code >= string.byte("1") and code <= string.byte("5") then
        return e.level <= code - string.byte("0")
    end
    if key == "D" then
        return (e.spell >= spell.magicArrow and e.spell <= spell.meteorShower) or e.spell == spell.armageddon
    end
    local group = wards[key]
    return group ~= nil and table.find(group, e.spell) ~= nil
end

local function resistance(e: E.StackTalent, r: E.StackTalentResult)
    if e.stack.rank < 0 then return end
    if not e.friendly then r.value = Rows.whole(Rows.rate(e.stack, "W", r.value)) end
    for i = 0, #e.stack.rows - 1 do
        local row = e.stack.rows[i]
        if row.kind ~= string.byte("w") or row.level ~= 1 then continue end
        if e.friendly and row.detail == string.byte("0") then
            r.value = 0
        elseif protected(e, row.detail) then
            r.value = 100
        end
    end
end

local function preserve(e: E.StackTalent, r: E.StackTalentResult)
    for i = 0, #e.stack.rows - 1 do
        local row = e.stack.rows[i]
        if row.kind ~= string.byte("w") or row.level ~= 1 then continue end
        local key = string.char(row.detail)
        if e.spell == spell.dispel and (key == "P" or (key == "p" and not e.friendly))
            or e.spell == spell.dispelHelpful and key == "N" then
            r.active = true
            return
        end
    end
end

local function shield(e: E.StackTalent, r: E.StackTalentResult)
    local absorb: number? = nil
    for i = 0, #e.stack.rows - 1 do
        local row = e.stack.rows[i]
        if e.spell == spell.fireShield and row.kind == string.byte("w") and row.level == 1
            and string.find("9:45ODFf", string.char(row.detail), 1, true) then
            r.value = 0
            return
        end
        if row.kind == string.byte("g") and absorb == nil then absorb = row.level end
    end
    if absorb ~= nil then
        r.value = math.max(0, Rows.whole(e.original * (1 - absorb / 100)))
    end
end

local function evaluate(e: E.StackTalent, r: E.StackTalentResult)
    local stack = e.stack
    local id = stack.unit
    if e.test == "armor" then
        armor(e, r)
    elseif e.test == "brave" then
        r.active = (id >= unit.supremeArchangel and id <= unit.astralSpiritD) or Rows.flag(stack, "f") == 1
    elseif e.test == "fear" then
        -- A commander type always uses the officer record, including
        -- summoned copies that could otherwise have a fear line.
        local learned = if stack.commander then e.fear else Rows.whole(Rows.rate(stack, "F", 0)) ~= 0
        r.active = r.active or id == unit.hellBaron or id == unit.darknessDragon or learned
    elseif e.test == "rebirth" then
        r.active = Rows.flag(stack, "r") == 1
    elseif e.test == "stare" then
        local percent = Rows.whole(Rows.rate(stack, "E", 0))
        if percent ~= 0 then r.value = percent end
    elseif e.test == "blow" then
        r.value = math.clamp(Rows.whole(Rows.rate(stack, "e", r.value)), 0, 100)
    elseif e.test == "hatred" then
        hatred(e, r)
    elseif e.test == "defense" then
        r.value = Rows.whole(Rows.rate(stack, "d", r.value))
    elseif e.test == "farShot" then
        r.active = Rows.rate(stack, "i", 0) > 0.5
    elseif e.test == "pastWalls" then
        r.active = Rows.whole(Rows.rate(stack, "o", 0)) ~= 0
    elseif e.test == "closeShot" then
        r.active = Rows.flag(stack, "s") == 1
    elseif e.test == "charge" then
        r.active = Rows.flag(stack, "c") == 1
    elseif e.test == "cheerful" then
        r.active = Rows.flag(stack, "m") == 1
    elseif e.test == "shelter" then
        r.active = Rows.flag(stack, "u") == 1
    elseif e.test == "returnAttack" then
        r.active = Rows.flag(stack, "b") ~= 0
    elseif e.test == "discount" then
        discount(e, r)
    elseif e.test == "resist" then
        resistance(e, r)
    elseif e.test == "preserve" then
        preserve(e, r)
    elseif e.test == "shield" then
        shield(e, r)
    end
end

return table.freeze({evaluate = evaluate})
