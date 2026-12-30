--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local A = require("./class_traits")
local M = require("./class_machines")
local Magic = require("./class_magic")
local Book = require("./class_spell_table")
local Records = require("./class_records")
local Spells = require("./hero_spells")
local thresholds = Magic.thresholds

-- These let a share of something through: of a blow, a spell or the speed.
local function reduction(id: C.Spell): boolean
    return id == C.spell.shield or id == C.spell.airShield
        or Spells.protection(id) or id == C.spell.muckAndMire
end

-- These add points to the numbers of a stack or take them away, from Bless to
-- Haste, and Slayer.
local function points(id: C.Spell): boolean
    return (id >= C.spell.bless and id <= C.spell.tailWind) or id == C.spell.slayer
end
-- Those of them that change nothing but attack or defense.
local function attackOrDefense(id: C.Spell): boolean
    return (id >= C.spell.bloodLust and id <= C.spell.disruptiveRay) or id == C.spell.slayer
end
-- And those that change morale or luck: Mirth, Sorrow, Fortune and Misfortune.
local function moraleOrLuck(id: C.Spell): boolean
    return id >= C.spell.mirth and id <= C.spell.misfortune
end

-- Some spells gain a point at each breakpoint before switching to a
-- continuous scale. Apply each relevant orb to the strength of this spell.
local fireShieldRates: {C.Amount} = {0, 2, 5, 8, 10, 12, 15, 17, 20}
local function scaling(h: Records.Adventurer, id: C.Spell, strength: number): number
    if not Spells.ofHeroes(id) then return 0 end
    for _, mask in ipairs({C.school.air, C.school.fire, C.school.water, C.school.earth}) do
        if h.worn[Magic.orb(mask)] and bit32.btest(Book.spells[id].schools, mask) then
            strength += 5
        end
    end
    if Spells.protection(id) then
        return math.min(99, strength // 4 + 7)
    end
    if id == C.spell.backlash then return math.min(100, strength // 4 + 7) end
    if id == C.spell.shield or id == C.spell.airShield then
        if strength >= 30 then return math.min(99, strength // 5 + 5) end
        return M.gradeValue(thresholds(strength, {15, 20, 25}), 3, 5, 8)
    end
    if id == C.spell.muckAndMire then
        if strength >= 40 then return math.min(95, strength // 5 + 4) end
        return 2 * thresholds(strength, {15, 20, 25, 30, 35})
    end
    if id == C.spell.fireShield then
        if strength >= 110 then return strength * 3 // 10 - 10 end
        return fireShieldRates[1 + thresholds(strength, {20, 25, 30, 40, 50, 65, 85, 100})]
    end
    if attackOrDefense(id) then
        return thresholds(strength, {25, 30, 35, 45, 55, 70, 90, 105, 130, 160, 200, 250})
    end
    if id == C.spell.bless or id == C.spell.curse then return thresholds(strength, {25, 65, 105, 160, 250}) end
    if moraleOrLuck(id) or id == C.spell.counterstroke then
        return thresholds(strength, {40, 70, 120, 180, 250})
    end
    if id == C.spell.tailWind then
        return if strength >= 150 then strength // 30 else thresholds(strength, {35, 45, 75, 110})
    end
    if id == C.spell.prayer then
        return if strength >= 175 then strength // 30 else thresholds(strength, {35, 55, 95, 135})
    end
    if Spells.elemental(id) then
        return if strength >= 50 then strength // 25 elseif strength >= 30 then 1 else 0
    end
    return 0
end

local function statBonus(h: Records.Adventurer, id: C.Spell, strength: number): number
    local bonus = scaling(h, id, strength)
    if reduction(id) then bonus = -bonus end
    if (id == C.spell.prayer and A.count(A.sets.Angels, h.worn) >= 5)
        or (id == C.spell.tailWind and h.worn[C.item.bootsOfHaste]) then bonus += 2 end
    if id == C.spell.bloodLust and A.count(A.sets.Battle, h.worn) >= 4 then bonus += 4 end
    if (id == C.spell.shield and h.worn[C.item.dragonboneGreaves])
        or (id == C.spell.muckAndMire and h.worn[C.item.deadMansBoots]) then bonus -= 5 end
    return bonus
end

local function lessonEffect(id: C.Spell): number
    if id == C.spell.landMine or id == C.spell.fireWall or Book.target(id, 0) == 0 then return 0 end
    if reduction(id) then return -1 end
    if id == C.spell.resurrection then return 80 end
    if id == C.spell.animateDead then return 100 end
    if id == C.spell.cure or id == C.spell.frenzy then return 5 end
    return 1
end

local function revivePower(h: Records.Adventurer, id: C.Spell, power: number): number
    if (id == C.spell.resurrection and A.count(A.sets.Light, h.worn) >= 5)
        or (id == C.spell.animateDead and A.count(A.sets.Dark, h.worn) >= 5) then
        return A.percent(power, 150)
    end
    return power
end

local factors: {[C.Spell]: C.Amount} = {
    [C.spell.summonFireElemental] = 150, [C.spell.summonEarthElemental] = 200, [C.spell.summonWaterElemental] = 100,
    [C.spell.summonAirElemental] = 50,
}
local function spiritHealth(h: Records.Adventurer, id: C.Spell, strength: number, upgrade: number): number
    local mask = Magic.school(id)
    local rank = h.career.skills[Magic.schoolSkill(mask)]
    local base = G.measure("health", 20 * strength, {rank = rank, low = 1, high = 10000000})
    local health = A.percent(base, factors[id])
    if h.worn[Magic.orb(mask)] then health = A.percent(health, 125) end
    if h.hero == C.hero.alamar or h.hero == C.hero.thunar then health = A.percent(health, 122 + 3 * h.level) end
    health = A.percent(health, 100 + 4 * upgrade)
    if h.worn[C.item.ironfistOfTheOgre] then health = A.amount(health + 1000) end
    return math.max(1, health)
end

return table.freeze({
    reduction = reduction, points = points, scaling = scaling, statBonus = statBonus, lessonEffect = lessonEffect,
    revivePower = revivePower, spiritHealth = spiritHealth,
})
