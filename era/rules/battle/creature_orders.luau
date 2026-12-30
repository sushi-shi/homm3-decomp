--!strict
local E = require("../api/events")
local Combat = require("../api/combat")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local H = require("../api/hex")
local State = require("../api/state")
local W = require("../api/world")
local c = C.creature

local function stare(stack: W.Stack, target: W.Stack, _computer: boolean): Combat.Offer?
    local tier, unit = target.tier, W.game:creature(target.creature)
    if not unit or tier < 1 or tier > 7 or not target:is(C.trait.alive) or target:is(C.trait.undead) then return nil end
    local strongest = W.game:creature(c.bloodDragon)
    if tier == 7 and strongest and strongest.fightValue > 0 and unit.fightValue >= strongest.fightValue then return nil end
    if H.gap(stack, target) > G.measure("limit", stack.pace) then return nil end

    local health, life = target.health, target.life
    local damage = G.measure("power", health, {
        level = tier, high = life, creature = stack.creature, quantity = stack.count,
    })
    if damage == 0 then return nil end
    local deaths = target.count - (life - damage + health - 1) // health
    local value = N.divideProduct(damage, math.max(1, unit.fightValue), health, 0)
    return {
        hover = T.death_stare.forecast({damage = damage, killed = deaths, target = target.name}),
        value = math.max(1, N.bounded(value)),
        act = function(battle: W.Battle)
            W.ui:sound("deathstr.wav")
            target:show(C.effect.deathStare)
            target:lose(damage, C.effect.none)
        end,
    }
end

local gaze = Combat.order({
    units = {c.bronzeGorgon},
    target = "enemy",
    alternate = true,
    weigh = stare,
    hint = function(_unit: C.Creature): string
        return T.death_stare.hint({range = G.measure("limit", 0)})
    end,
})

local function charges(unit: C.Creature): number
    if unit ~= c.archDevil and unit ~= c.hellBaron then return 0 end
    return G.measure("limit", if unit == c.hellBaron then 1 else 0)
end

local function devilCasts(_: E.Configuring, _r: E.ConfiguringResult)
    for _, id in ipairs({c.archDevil, c.hellBaron}) do
        local devil = W.game:creature(id)
        if devil then devil.casts = math.min(1000, devil.casts + charges(id)) end
    end
end

local function sacrifice(devil: W.Stack, donor: W.Stack, computer: boolean): Combat.Offer?
    local trait = C.trait
    if charges(devil.creature) == 0 or devil.casts <= 0 or devil:is(trait.summoned) then return nil end
    -- Only a soldier of the same army has a life to give.
    if donor.side ~= devil.side or donor.slot == C.row.none or donor.borrowed > 0 or donor:is(trait.sacrificed)
        or donor:effect(C.spell.hypnotize) > 0 or not donor:is(trait.alive) or donor:is(trait.undead) then return nil end
    local count, initial, health, life = devil.count, devil.initial, devil.health, devil.life
    if count > initial then return nil end

    -- Casualties and the wound on the surviving Devil are separate losses.
    local fallen = initial - count
    local wound = N.bounded(count * health - life)
    local restored = if fallen == 0 then 0 else G.measure("health", health, {
        high = N.bounded(fallen * health), creature = devil.creature, quantity = fallen,
    })
    local missing = N.bounded(restored + wound)
    if missing == 0 then return nil end
    local recovered = math.min(missing, donor.life)
    local value = 0
    if computer then
        -- Preserve elite troops and prefer a cheap donor whose health is useful.
        if count * 10 > initial * 7 or recovered < health or donor.tier >= 7
            or donor.life > G.measure("cost", missing) then return nil end
        local unit = W.game:creature(donor.creature)
        local cost, rest = N.divideProduct(donor.count, math.max(1, if unit then unit.fightValue else 0), recovered, 0)
        value = N.maximum - math.min(N.maximum - 1, cost * 1000 + rest * 1000 // recovered)
    end
    local total = life + recovered
    return {
        hover = T.devils_sacrifice.forecast({donor = donor.name, health = recovered, recipient = devil.name}),
        value = value,
        cursor = "sacrifice",
        act = function(battle: W.Battle)
            donor:mark(trait.sacrificed, true)
            donor:lose(donor.life, C.effect.sacrificeSlay)
            devil.count = (total + health - 1) // health
            devil.wound = devil.count * health - total
            devil.casts -= 1
            W.ui:sound("RESURECT.wav")
            devil:show(C.effect.resurrection)
        end,
    }
end

local offering = Combat.order({
    units = {c.archDevil, c.hellBaron},
    target = "ally",
    weigh = sacrifice,
    hint = function(id: C.Creature): string?
        local uses = charges(id)
        return if uses > 0 then T.devils_sacrifice.hint({charges = uses}) else nil
    end,
})

local function crossbow(_: E.Configuring, _r: E.ConfiguringResult)
    local marksman = W.game:creature(c.heavyCrossbowman)
    if marksman then
        marksman.maxDamage = G.measure("power", marksman.maxDamage, {low = marksman.minDamage, high = 1000})
    end
end

-- One heavy bolt in place of two shots needs a better aim and half the quiver.
local function bow(_: E.Configuring, _r: E.ConfiguringResult)
    local marksman = W.game:creature(c.heavyCrossbowman)
    if not marksman then return end
    marksman.attack = math.min(255, marksman.attack + 2)
    marksman.defense = math.min(255, marksman.defense + 1)
    marksman.shots //= 2
end

local function bolt(e: E.StackNumber, r: E.StackNumberResult)
    if e.number ~= "defense" or not e.ranged or not e.other or r.value <= 0 then return end
    local unit = e.other.creature
    if unit == c.lightCrossbowman then
        r.value -= r.value // 10
    elseif unit == c.heavyCrossbowman then
        r.value = math.max(0, r.value - r.value // 5 - 3)
    end
end

-- The bolt flies on in the direction closest to its line. Find who stands
-- there before the shot, while the front stack and its shield still stand.
--
--      . .             . .  R
--     A . T R         A . T T
--      . .             . .  .
local behind = State.stack("piercing_shot.behind")

local function sight(e: E.Attacking, _: E.AttackingResult)
    local archer, target, battle = e.source, e.target, e.battle
    if not e.ranged or archer.creature ~= c.heavyCrossbowman then return end
    behind:set(archer, 0)
    local side = archer.control
    if target:effect(C.spell.airShield) > 0 or side == target.side or side == target.control then return end
    local direction = H.toward(archer.hex, e.hex, archer.side == C.side.attacker)
    local next = H.neighbor(e.hex, direction)
    if next and battle:at(next) == target then next = H.neighbor(next, direction) end
    local rear = if next then battle:at(next) else nil
    if rear and rear.alive and rear ~= target and rear.side ~= side and rear.control ~= side then
        behind:set(archer, rear.id)
    end
end

local function pierce(e: E.Attacked, _: E.AttackedResult)
    local archer = e.source
    if not e.ranged or archer.creature ~= c.heavyCrossbowman or not e.landed then return end
    local rear = e.battle:stack(behind:get(archer))
    if rear and rear.alive then archer:splash(rear, math.max(1, e.base // 2), true) end
end

local function boltHint(_: E.Configuring, _r: E.ConfiguringResult)
    local text = T.piercing_shot
    local archer, marksman = W.game:creature(c.lightCrossbowman), W.game:creature(c.heavyCrossbowman)
    if archer then
        archer.ability = text.crossbow()
        archer.name = text.singular()
        archer.plural = text.plural()
    end
    if marksman then marksman.ability = text.marksman() end
end

return table.freeze({
    stareOffer = gaze.propose, stare = gaze.perform, stareHint = gaze.describe, stareBattle = gaze.simulate,
    devilCasts = devilCasts,
    sacrificeOffer = offering.propose, sacrifice = offering.perform, sacrificeHint = offering.describe, sacrificeBattle = offering.simulate,
    crossbow = crossbow, bow = bow,
    bolt = bolt, sight = sight, pierce = pierce,
    boltHint = boltHint,
})
