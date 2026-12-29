--!strict
local E = require("../api/events")
local Combat = require("../api/combat")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local H = require("../api/hex")
local State = require("../api/state")
local c = C.creature

-- The hover text, AI and committed order use the same casualty forecast.
local function stare(e: E.StackAction, r: E.StackActionResult)
    if not e.living or e.machine or not Combat.soldier(e.target) then return end
    if e.tier < 0 or e.tier > 6 or e.count <= 0 or e.remaining <= 0 or e.targetHp <= 0 then return end
    local threshold = e.baseFight[c.bloodDragon]
    if e.tier == 6 and threshold > 0 and e.fight >= threshold then return end
    if e.distance > G.measure("limit", e.speed) then return end

    local damage = G.measure("power", e.targetHp, {
        level = e.tier + 1, high = e.remaining, creature = e.creature, quantity = e.count,
    })
    if damage == 0 then return end
    local left = e.remaining - damage
    local deaths = e.number - (left + e.targetHp - 1) // e.targetHp
    local value = N.divideProduct(damage, math.max(1, e.fight), e.targetHp, 0)
    r.action = "damage"
    r.damage = damage
    r.rank = N.maximum - math.max(1, N.bounded(value))
    local forecast = T.death_stare.forecast({damage = damage, killed = deaths, target = e.targetName})
    r.hover = forecast
    r.cue.effect = C.effect.deathStare
    r.cue.delay = 100
    r.cue.sound = "deathstr.wav"
end

local gaze = Combat.order({
    units = {c.mightyGorgon},
    target = "enemy",
    alternate = true,
    use = stare,
    hint = function(_unit: number): string
        return T.death_stare.hint({range = G.measure("limit", 0)})
    end,
})

local function charges(unit: number): number
    if unit ~= c.archDevil and unit ~= c.hellBaron then return 0 end
    return G.measure("limit", if unit == c.hellBaron then 1 else 0)
end

local function devilCasts(e: E.Creature, r: E.CreatureResult)
    local extra = charges(e.id)
    if extra > 0 then r.casts = math.min(1000, r.casts + extra) end
end

local function sacrifice(e: E.StackAction, r: E.StackActionResult)
    if charges(e.creature) == 0 or e.casts <= 0 then return end
    if not e.living or e.summoned or e.machine or not Combat.soldier(e.target) then return end
    if e.initial <= 0 or e.hp <= 0 or e.remaining <= 0 or e.targetHp <= 0 or e.health <= 0
        or e.count > e.initial then return end

    -- Casualties and the wound on the surviving Devil are separate losses.
    local fallen = e.initial - e.count
    local wound = N.bounded(e.count * e.hp - e.health)
    local restored = if fallen == 0 then 0 else G.measure("health", e.hp, {
        high = N.bounded(fallen * e.hp), creature = e.creature, quantity = fallen,
    })
    local missing = N.bounded(restored + wound)
    if missing == 0 then return end
    local recovered = math.min(missing, e.remaining)
    if e.computer then
        -- Preserve elite troops and prefer a cheap donor whose health is useful.
        if e.count * 10 > e.initial * 7 or recovered < e.hp or e.tier >= 6
            or e.remaining > G.measure("cost", missing) then return end
        local cost, rest = N.divideProduct(e.number, math.max(1, e.fight), recovered, 0)
        r.rank = math.min(N.maximum - 1, cost * 1000 + rest * 1000 // recovered)
    end
    local total = e.health + recovered
    r.action = "sacrifice"
    r.count = (total + e.hp - 1) // e.hp
    r.lost = r.count * e.hp - total
    local forecast = T.devils_sacrifice.forecast({donor = e.targetName, health = recovered, recipient = e.name})
    r.hover = forecast
    r.cue.effect = C.effect.resurrection
    r.cue.delay = 100
    r.cue.sound = "RESURECT.wav"
end

local offering = Combat.order({
    units = {c.archDevil, c.hellBaron},
    target = "ally",
    use = sacrifice,
    hint = function(id: number): string?
        local uses = charges(id)
        return if uses > 0 then T.devils_sacrifice.hint({charges = uses}) else nil
    end,
})

local function crossbow(e: E.Creature, r: E.CreatureResult)
    if e.id == c.marksman then
        r.maxDamage = G.measure("power", r.maxDamage, {low = r.minDamage, high = 1000})
    end
end

local function bolt(e: E.StackNumber, r: E.StackNumberResult)
    if e.number ~= "defense" or not e.ranged or not e.other or r.value <= 0 then return end
    local unit = e.other.creature
    if unit == c.archer then
        r.value -= r.value // 10
    elseif unit == c.marksman then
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
    if not e.ranged or archer.creature ~= c.marksman then return end
    behind:set(archer, 0)
    local side = archer.control
    if target:effect(C.spell.airShield) > 0 or side == target.side or side == target.control then return end
    local direction = H.toward(archer.hex, e.hex, archer.side == 0)
    local next = H.neighbor(e.hex, direction)
    if next and battle:at(next) == target then next = H.neighbor(next, direction) end
    local rear = if next then battle:at(next) else nil
    if rear and rear.alive and rear ~= target and rear.side ~= side and rear.control ~= side then
        behind:set(archer, rear.id)
    end
end

local function pierce(e: E.Attacked, _: E.AttackedResult)
    local archer = e.source
    if not e.ranged or archer.creature ~= c.marksman or not e.landed then return end
    local rear = e.battle:stack(behind:get(archer))
    if rear and rear.alive then archer:splash(rear, math.max(1, e.base // 2), true) end
end

local function boltHint(e: E.Description, r: E.DescriptionResult)
    local text = T.piercing_shot
    if e.id == c.archer then
        if e.kind == "singular" then
            r.text = text.singular()
        elseif e.kind == "plural" then
            r.text = text.plural()
        elseif e.kind == "creature" then
            r.text = text.crossbow()
        end
    elseif e.id == c.marksman and e.kind == "creature" then
        r.text = text.marksman()
    end
end

return table.freeze({
    stare = gaze.use, stareHint = gaze.describe, stareBattle = gaze.simulate,
    devilCasts = devilCasts,
    sacrifice = offering.use, sacrificeHint = offering.describe, sacrificeBattle = offering.simulate,
    crossbow = crossbow,
    bolt = bolt, sight = sight, pierce = pierce,
    boltHint = boltHint,
})
