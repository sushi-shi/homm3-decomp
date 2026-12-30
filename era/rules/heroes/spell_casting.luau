--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Spells = require("./hero_spells")
local spell = Spells.id
local specialty = require("./hero_armies").specialty

-- A portal takes a share of the whole day's movement.
local function movement(e: E.SpellNumber, r: E.SpellNumberResult)
    local caster, cast = assert(e.hero), assert(e.spell)
    if e.what == "movement" and cast.id == spell.townPortal then
        r.value = math.modf(caster.dailyMovement * cast:effect(caster:mastery(cast.id)) / 100)
    end
end

-- The estimate and the cast share the same terrain, effective mastery,
-- Orb and creature health. Quicksand supplies the number of pits by rank.
local function quantity(c: E.CastContext, count: number, unit: number): (number, number)
    if c.mastery < 0 or c.mastery > 3 then return count, unit end
    local effect = c.effect[c.mastery]
    if c.spell == spell.quicksand and c.hero >= 0 then
        local extra = if bit32.btest(c.terrain, 8) then 3 elseif c.schools[3] > 0 then 2 else 0
        count += c.effect[extra]
    elseif c.spell == spell.forceField and effect > 0 then
        count = math.clamp(c.factor + math.modf(c.power / effect), 1, 127)
    elseif Spells.elemental(c.spell) and c.messenger >= 0 and c.messengerHp > 0 then
        local hp = c.power * c.factor + effect
        if c.orb then hp = G.measure("health", math.clamp(hp, 0, 2147483647)) end
        count = math.clamp((hp + c.messengerHp - 1) // c.messengerHp, 1, 2147483647)
        unit = c.messenger
    end
    return count, unit
end

-- The original roll includes every slot, even empty ones. Check for at
-- least one legal destination before drawing from the whole side.
local function reflect(e: E.BattleCast, r: E.BattleCastResult)
    if e.cast.spell == spell.dispel then return end
    local offset = e.order.side * 21
    for i = 0, 20 do
        if e.targets[offset + i].active then
            if G.roll(1, 100) > e.mirrorEffect then return end
            repeat
                r.target = G.roll(0, 20)
            until e.targets[offset + r.target].active
            return
        end
    end
end

local function cast(e: E.BattleCast, r: E.BattleCastResult)
    if e.step == "quantity" then
        r.quantity, r.creature = quantity(e.cast, r.quantity, r.creature)
    elseif e.step == "reflect" then
        reflect(e, r)
    end
end

local function slayerLimit(base: number): number
    return G.measure("limit", base, {high = 100})
end

-- Use the lowest Slayer band for every stack, including the AI's forecasts.
local function slayerTargets(_e: E.Creature, r: E.CreatureResult)
    r.combat.slayer = "basic"
end

local function cloneArmor(e: E.StackNumber, r: E.StackNumberResult)
    if e.other and e.other:is(C.trait.clone) then r.value = 0 end
end

local function finishingBlow(hit: E.DamageContext, damage: number): number
    local target = hit.impact.target
    local hp = target.stack.health
    local kind = hit.impact.kind
    if hit.stopped or hit.slayer <= 0 or (kind ~= "melee" and kind ~= "shot")
        or hp <= 0 or damage <= 0 or damage >= target.hp then return 0 end
    local remaining = (target.hp - damage) % hp
    local threshold = if hit.caster.spellSpecialty == spell.slayer then slayerLimit(hit.slayer) else hit.slayer
    return if remaining * 100 <= threshold * hp then remaining else 0
end

local function estimate(e: E.BattleEstimate, r: E.BattleEstimateResult)
    if e.hit.step == "quantity" then
        r.quantity, r.creature = quantity(e.cast, r.quantity, r.creature)
    elseif e.hit.step == "adjust" then
        r.damage += finishingBlow(e.hit, r.damage)
    end
end

local function slayer(e: E.BattleDamage, r: E.BattleDamageResult)
    if e.hit.step ~= "impact" then return end
    local extra = finishingBlow(e.hit, r.damage)
    if extra <= 0 then return end
    r.damage += extra
    local attacker = e.hit.impact.source
    r.cue.message = if attacker.stack.count == 1
        then T.remagic.singleAttacker({attacker = attacker.name})
        else T.remagic.multipleAttackers({attackers = attacker.name})
    r.cue.sound = "SLAYER.wav"
    r.cue.effect = 28
    r.cue.delay = 100
end

local function slayerText(e: E.Description, r: E.DescriptionResult)
    if e.kind == "specialty" and e.ability == specialty.spell and e.subject == spell.slayer then
        r.text = T.remagic.slayerSpecialty({bonus = slayerLimit(0)})
    end
end

local function manaArrow(e: E.BattleCast, r: E.BattleCastResult)
    local c = e.cast
    if e.step ~= "prepare" or c.spell ~= spell.magicArrow or c.hero < 0
        or c.mana <= 0 or c.mastery < 0 or c.mastery > 3 then return end

    -- The reserve is measured before payment. Magic terrain affects the
    -- normal spell, while the alternative uses only learned schools.
    local learned = math.max(c.schools[0], c.schools[1], c.schools[2], c.schools[3])
    local normal = c.power * c.factor + c.effect[c.mastery]
    local hit = G.measure("power", c.mana, {rank = learned, level = c.power})
    if c.spellSpecialty == spell.magicArrow then
        normal += math.modf(normal / 2)
        hit += math.modf(hit * c.level / 20)
    end
    if hit <= normal then return end
    r.charge = math.min(2147483647, hit)
    r.effect = 64
    r.flashes = 2
    r.prompt = T.mana_arrow.spendReserve({damage = r.charge, mana = c.mana})
end

return table.freeze({
    movement = movement, cast = cast, estimate = estimate,
    slayer = slayer, slayerText = slayerText, manaArrow = manaArrow,
    slayerTargets = slayerTargets, cloneArmor = cloneArmor,
})
