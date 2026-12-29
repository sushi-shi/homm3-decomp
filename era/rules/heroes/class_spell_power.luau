--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local A = require("./class_traits")
local M = require("./class_machines")
local Magic = require("./class_magic")
local Book = require("./class_spell_table")
local thresholds = Magic.thresholds

local function reduction(id: number): boolean
    return id == 27 or id == 28 or (id >= 30 and id <= 33) or id == 54
end

-- Some spells gain a point at each breakpoint before switching to a
-- continuous scale. Apply each relevant orb to the strength of this spell.
local fireShieldRates = {0, 2, 5, 8, 10, 12, 15, 17, 20}
local function scaling(h: E.Adventurer, id: number, strength: number): number
    if id < 0 or id >= 70 then return 0 end
    for _, mask in ipairs({1, 2, 4, 8}) do
        if h.worn[Magic.orb(mask)] and bit32.btest(Book.spells[id].schools, mask) then
            strength += 5
        end
    end
    if id >= 30 and id <= 33 then return math.min(99, strength // 4 + 7) end
    if id == 36 then return math.min(100, strength // 4 + 7) end
    if id == 27 or id == 28 then
        if strength >= 30 then return math.min(99, strength // 5 + 5) end
        return M.gradeValue(thresholds(strength, {15, 20, 25}), 3, 5, 8)
    end
    if id == 54 then
        if strength >= 40 then return math.min(95, strength // 5 + 4) end
        return 2 * thresholds(strength, {15, 20, 25, 30, 35})
    end
    if id == 29 then
        if strength >= 110 then return strength * 3 // 10 - 10 end
        return fireShieldRates[1 + thresholds(strength, {20, 25, 30, 40, 50, 65, 85, 100})]
    end
    if (id >= 43 and id <= 47) or id == 55 then
        return thresholds(strength, {25, 30, 35, 45, 55, 70, 90, 105, 130, 160, 200, 250})
    end
    if id == 41 or id == 42 then return thresholds(strength, {25, 65, 105, 160, 250}) end
    if (id >= 49 and id <= 52) or id == 58 then return thresholds(strength, {40, 70, 120, 180, 250}) end
    if id == 53 then
        return if strength >= 150 then strength // 30 else thresholds(strength, {35, 45, 75, 110})
    end
    if id == 48 then
        return if strength >= 175 then strength // 30 else thresholds(strength, {35, 55, 95, 135})
    end
    if id >= 66 then
        return if strength >= 50 then strength // 25 elseif strength >= 30 then 1 else 0
    end
    return 0
end

local function statBonus(h: E.Adventurer, id: number, strength: number): number
    local bonus = scaling(h, id, strength)
    if reduction(id) then bonus = -bonus end
    if (id == 48 and A.count(A.sets.Angels, h.worn) >= 5) or (id == 53 and h.worn[151]) then bonus += 2 end
    if id == 43 and A.count(A.sets.Battle, h.worn) >= 4 then bonus += 4 end
    if (id == 27 and h.worn[41]) or (id == 54 and h.worn[56]) then bonus -= 5 end
    return bonus
end

local function lessonEffect(id: number): number
    if id == 11 or id == 13 or Book.target(id, 0) == 0 then return 0 end
    if reduction(id) then return -1 end
    if id == 38 then return 80 end
    if id == 39 then return 100 end
    if id == 37 or id == 56 then return 5 end
    return 1
end

local function revivePower(h: E.Adventurer, id: number, power: number): number
    if (id == 38 and A.count(A.sets.Light, h.worn) >= 5) or (id == 39 and A.count(A.sets.Dark, h.worn) >= 5) then
        return A.percent(power, 150)
    end
    return power
end

local factors = {150, 200, 100, 50}
local function spiritHealth(h: E.Adventurer, id: number, strength: number, upgrade: number): number
    local mask = Magic.school(id)
    local rank = h.career.skills[Magic.schoolSkill(mask)]
    local base = G.measure("health", 20 * strength, {rank = rank, low = 1, high = 10000000})
    local health = A.percent(base, factors[id - 65])
    if h.worn[Magic.orb(mask)] then health = A.percent(health, 125) end
    if h.hero == C.hero.alamar or h.hero == C.hero.thunar then health = A.percent(health, 122 + 3 * h.level) end
    health = A.percent(health, 100 + 4 * upgrade)
    if h.worn[143] then health = A.amount(health + 1000) end
    return math.max(1, health)
end

-- Messengers can replace elementals on the adventure map. Only a
-- Grandmaster casting at Expert mastery calls upgraded troops in combat.
local function summon(cast: E.CastContext, h: E.Adventurer, order: E.CastOrder,
    r: E.BattleCastResult | E.BattleEstimateResult, adventure: boolean)
    local id = cast.spell
    if G.enabled("remagic") or id < 66 or id > 69 or cast.elementalHp <= 0 then return end
    local strength = Magic.strength(h, order.officer, cast.mana, order.maximum, order.week, order.area, order.boosted)
    local health = spiritHealth(h, id, strength, if A.enabled(A.SpellTrainer) then order.upgrade[Book.trainingTrack(id)] else 0)
    local hp, unit = cast.elementalHp, cast.elemental
    if adventure and r.creature == cast.messenger and cast.messengerHp > 0 then
        hp, unit = cast.messengerHp, cast.messenger
    elseif not adventure and cast.mastery == 3 and cast.greaterHp > 0
        and h.career.skills[Magic.schoolSkill(Magic.school(id))] == 5 then
        hp, unit = cast.greaterHp, cast.greater
    end
    r.creature = unit
    r.quantity = 1 + (health - 1) // hp
end

return table.freeze({
    reduction = reduction, scaling = scaling, statBonus = statBonus, lessonEffect = lessonEffect,
    revivePower = revivePower, spiritHealth = spiritHealth, summon = summon,
})
