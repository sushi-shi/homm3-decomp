--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Ledger = require("./spell_ledger")
local Spells = require("./hero_spells")
local spell = Spells.id

-- A portal takes a share of the whole day's movement.
local function movement(e: E.SpellNumber, r: E.SpellNumberResult)
    local caster, cast = assert(e.hero), assert(e.spell)
    if e.what == "movement" and cast.id == spell.portal then
        r.value = math.modf(caster.dailyMovement * cast:effect(caster:mastery(cast.id)) / 100)
    end
end

-- Quicksand gains the pits of a second rank: that of an Expert on ground that
-- strengthens Earth, that of an Advanced caster with any Earth Magic.
local pits = table.freeze({4, 4, 6, 8})
-- The places in that list, one more than the rank of `C.mastery`.
local untrained, advanced, expert = 1, 3, 4
local function quicksand(e: E.SpellNumber): number
    local hero, battle = e.hero, W.game.battle
    if not hero then return 0 end
    local ground = if battle then battle.ground else C.ground.invalid
    if ground == C.ground.rocklands or ground == C.ground.magicPlains then return pits[expert] end
    return pits[if hero:skill(C.skill.schoolOfEarthMagic) > C.mastery.none then advanced else untrained]
end

local function quantity(e: E.SpellNumber, r: E.SpellNumberResult)
    local cast = assert(e.spell)
    local effect = cast:effect(e.rank)
    if cast.id == spell.quicksand then
        r.value += quicksand(e)
    elseif cast.id == spell.stoneWall then
        if effect > 0 then r.value = math.clamp(cast.force + e.power // effect, 1, 127) end
    elseif Spells.elemental(cast.id) then
        local unit, kind = W.game:creature(e.base), Ledger.messengers[cast.id]
        if not unit or not kind then return end
        local health = e.power * cast.force + effect
        if e.hero and e.hero:wears(kind.orb) then health = G.measure("health", math.clamp(health, 0, 2147483647)) end
        r.value = math.clamp((health + unit.health - 1) // unit.health, 1, 2147483647)
    end
end

local function summons(e: E.SpellNumber, r: E.SpellNumberResult)
    local kind = Ledger.messengers[assert(e.spell).id]
    if kind then r.value = kind.creature end
end

-- A person sees where a Magic Mirror sends the spell while aiming. For the
-- computer it is decided when the spell arrives.
local function reflect(e: E.SpellReaches, r: E.SpellReachesResult)
    local target, battle = e.target, e.battle
    if r.taker ~= target.id or r.mirror >= 0 or e.spell == spell.dispel or battle:human(e.side)
        or target:effect(spell.backlash) == 0 then return end
    local mirror = W.game:spell(spell.backlash)
    local choices: {number} = {}
    for _, stack in ipairs(battle:stacks(e.side)) do
        if stack.alive and stack.creature ~= C.creature.arrowTower then table.insert(choices, stack.id) end
    end
    if not mirror or #choices == 0 then return end
    if G.roll(1, 100) <= mirror:effect(target:effectRank(spell.backlash)) then
        r.mirror = choices[G.roll(1, #choices)]
    end
end

local function slayerLimit(base: number): number
    return G.measure("limit", base, {high = 100})
end

-- Even the lowest rank of Slayer works against every creature, also in what
-- the computer expects of it.
local function slayerTargets(_e: E.Configuring, _r: E.ConfiguringResult)
    for id = C.creature.first, C.creature.dracolich do
        local kind = W.game:creature(id) or W.game:machine(id)
        if not kind then continue end
        kind:grant(C.trait.king1, true)
        kind:grant(C.trait.king2, false)
        kind:grant(C.trait.king3, false)
    end
end

local function cloneArmor(e: E.StackNumber, r: E.StackNumberResult)
    if e.other and e.other:is(C.trait.clone) then r.value = 0 end
end

-- Slayer kills a creature that a blow at one stack leaves almost dead.
local clouds = table.freeze({C.creature.magog, C.creature.lich, C.creature.powerLich, C.creature.dracolich})
local function finishingBlow(e: E.Damaging, r: E.DamagingResult)
    local attacker, target = e.source, e.target
    local health, life = target.health, target.life
    if not attacker or e.beside or attacker:effect(spell.slayer) == 0 or health <= 0 or r.amount <= 0 or r.amount >= life
        or (if e.ranged then table.find(clouds, attacker.creature) ~= nil else attacker:is(C.trait.multiHeaded)) then return end
    local slayer, owner = W.game:spell(spell.slayer), attacker.owner
    local threshold = if slayer then slayer:effect(attacker:effectRank(spell.slayer)) else 0
    if threshold <= 0 then return end
    if owner and owner.specialty == C.specialty.spell and owner.specialtySubject == spell.slayer then
        threshold = slayerLimit(threshold)
    end
    local remaining = (life - r.amount) % health
    if remaining == 0 or remaining * 100 > threshold * health then return end
    r.amount += remaining
    if e.estimate then return end
    W.ui:log(if attacker.count == 1 then T.remagic.singleAttacker({attacker = attacker.name})
        else T.remagic.multipleAttackers({attackers = attacker.name}))
    W.ui:sound("SLAYER.wav")
    target:show(C.effect.slayer)
end

local function slayerText(_: E.Configuring, _r: E.ConfiguringResult)
    W.game.rules:describeSpecialty(C.specialty.spell, spell.slayer, T.remagic.slayerSpecialty({bonus = slayerLimit(0)}))
end

-- The damage of a Magic Arrow that takes all spell points of the hero of a side.
local charge = State.side("mana_arrow.charge")

local function usualArrow(hero: W.Hero, power: number, rank: C.Mastery): number
    local arrow = assert(W.game:spell(spell.magicBolt))
    local usual = power * arrow.force + arrow:effect(rank)
    if hero.specialty == C.specialty.spell and hero.specialtySubject == spell.magicBolt then usual += usual // 2 end
    return usual
end

-- The reserve is measured before payment. Magic terrain affects the normal
-- spell, while the alternative uses only learned schools.
local function manaArrow(e: E.Aiming, r: E.AimingResult)
    local battle, target = e.battle, e.target
    local side = battle.control
    charge:set(side, 0)
    local hero, player = battle:hero(side), battle:player(side)
    if e.order ~= "spell" or r.spell ~= spell.magicBolt or not hero or not target or hero.mana <= 0
        or W.game.network then return end
    local rank = battle:mastery(side, spell.magicBolt, target)
    if rank < C.mastery.none then return end
    local learned, power = C.mastery.none, math.max(1, hero:primary(C.primary.power))
    for id = C.skill.schoolOfFireMagic, C.skill.schoolOfEarthMagic do learned = math.max(learned, hero:skill(id)) end
    local hit = G.measure("power", hero.mana, {rank = learned, level = power})
    if hero.specialty == C.specialty.spell and hero.specialtySubject == spell.magicBolt then hit += hit * hero.level // 20 end
    hit = math.min(2147483647, hit)
    if hit <= usualArrow(hero, power, rank) then return end
    if battle:human(side) and (battle.quick or not player or not player:ask(
        T.mana_arrow.spendReserve({damage = hit, mana = hero.mana}), {C.picture.spell, spell.magicBolt})) then return end
    charge:set(side, hit)
end

local function charged(hero: W.Hero?): number
    local battle = W.game.battle
    return if battle and hero and battle:hero(battle.control) == hero then charge:get(battle.control) else 0
end

local function arrowPayment(e: E.SpellNumber, r: E.SpellNumberResult)
    if assert(e.spell).id == spell.magicBolt and charged(e.hero) > 0 then r.value = assert(e.hero).mana end
end

-- Sorcery and orbs strengthen the greater damage too. It counts a specialty
-- already.
local function arrowDamage(e: E.SpellNumber, r: E.SpellNumberResult)
    local hit = if assert(e.spell).id == spell.magicBolt then charged(e.hero) else 0
    if hit == 0 then return end
    r.value = if e.what == "strength" then math.max(r.value, hit) else 0
end

local function arrowStrikes(e: E.Damaging, _: E.DamagingResult)
    local side = e.battle.control
    if charge:get(side) == 0 then return end
    charge:set(side, 0)
    for _ = 1, 2 do e.target:show(C.effect.disruptiveRayBurst) end
end

local function arrowSpent(e: E.SpellCast, _: E.SpellCastResult)
    charge:set(e.side, 0)
end

return table.freeze({
    movement = movement, quantity = quantity, summons = summons, reflect = reflect,
    finishingBlow = finishingBlow, slayerText = slayerText,
    manaArrow = manaArrow, arrowPayment = arrowPayment, arrowDamage = arrowDamage,
    arrowStrikes = arrowStrikes, arrowSpent = arrowSpent,
    slayerTargets = slayerTargets, cloneArmor = cloneArmor,
})
