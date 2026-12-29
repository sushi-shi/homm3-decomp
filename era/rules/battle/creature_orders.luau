--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("./battle_numbers")
local c = C.creature

local function soldier(unit: number): boolean
    if unit < 0 or unit > c.dracolich then return false end
    if unit >= c.notUsed1 and unit <= c.notUsed4 and unit % 2 == 0 then return false end
    if unit >= c.catapult and unit <= c.arrowTowers then return false end
    if unit >= c.emissaryOfWar and unit <= c.emissaryOfLore then return false end
    return unit < c.paladinA or unit > c.astralSpiritD
end

-- The hover text, AI and committed order use the same casualty forecast.
local function stare(e: E.StackAction, r: E.StackActionResult)
    if e.creature ~= c.mightyGorgon or not (e.computer or e.alternate) or e.impaired then return end
    if not e.enemy or not e.living or e.machine or not soldier(e.target) then return end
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
    r.cue.message = forecast
    r.cue.effect = C.effect.deathStare
    r.cue.delay = 100
    r.cue.sound = "deathstr.wav"
end

local function stareHint(e: E.Description, r: E.DescriptionResult)
    if e.kind == "creature" and e.id == c.mightyGorgon then
        r.text ..= " " .. T.death_stare.hint({range = G.measure("limit", 0)})
    end
end

local function charges(unit: number): number
    if unit ~= c.archDevil and unit ~= c.hellBaron then return 0 end
    return G.measure("limit", if unit == c.hellBaron then 1 else 0)
end

local function devilCasts(e: E.Creature, r: E.CreatureResult)
    local extra = charges(e.id)
    if extra > 0 then r.casts = math.min(1000, r.casts + extra) end
end

local function sacrifice(e: E.StackAction, r: E.StackActionResult)
    if charges(e.creature) == 0 or e.casts <= 0 or e.impaired then return end
    if e.enemy or not e.living or e.summoned or e.machine or not soldier(e.target) then return end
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
    r.cue.message = forecast
    r.cue.effect = C.effect.resurrection
    r.cue.delay = 100
    r.cue.sound = "RESURECT.wav"
end

local function sacrificeHint(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "creature" then return end
    local uses = charges(e.id)
    if uses > 0 then r.text ..= " " .. T.devils_sacrifice.hint({charges = uses}) end
end

local function crossbow(e: E.Creature, r: E.CreatureResult)
    if e.id == c.marksman then
        r.maxDamage = G.measure("power", r.maxDamage, {low = r.minDamage, high = 1000})
    end
end

local function bolt(e: E.Bolt, r: E.BoltResult)
    if e.unit == c.marksman and not e.shielded then r.pierce = 50 end
    if e.defense <= 0 then return end
    if e.unit == c.archer then
        r.defense = e.defense - e.defense // 10
    elseif e.unit == c.marksman then
        r.defense = math.max(0, e.defense - e.defense // 5 - 3)
    end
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
    soldier = soldier,
    stare = stare,
    stareHint = stareHint,
    devilCasts = devilCasts,
    sacrifice = sacrifice,
    sacrificeHint = sacrificeHint,
    crossbow = crossbow,
    bolt = bolt,
    boltHint = boltHint,
})
