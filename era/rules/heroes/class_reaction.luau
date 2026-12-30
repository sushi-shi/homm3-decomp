--!strict
-- What the spells of a Master or Grandmaster do when two stacks exchange a
-- blow. A stack can carry an enchantment from a creature, so most of them
-- ask whether a hero has cast it with mastery in this battle.
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local Hex = require("../api/hex")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Careers = require("./careers")
local Field = require("./class_field")
local Magic = require("./class_magic")
local Records = require("./class_records")
local spell, skill, trait = C.spell, C.skill, C.trait
local text, mark, rank = T.advanced_classes.battle, Field.mark, Field.rank
local ui = W.ui

export type Kind = "melee" | "around" | "behind" | "shot" | "fireball" | "cloud"
export type Blow = {
    read battle: W.Battle, read event: E.Damaging, read source: W.Stack, read target: W.Stack, read kind: Kind,
    -- The heroes of the striker and of the stack that is struck, the one who
    -- gives the order, the one who commands the striker and its enemy.
    read own: Field.Team?, read foe: Field.Team?, read acting: Field.Team?, read holder: Field.Team?,
    read rival: Field.Team?,
    -- Neither fire nor a cloud. Part of an order. Not a blow or shot by order.
    -- A blow in answer to another one.
    read usual: boolean, read fought: boolean, read reply: boolean, read answer: boolean,
    amount: number, blocked: boolean,
}

local function castOnce(side: C.Side, id: C.Spell): boolean
    return Field.inBattle[id]:on(side)
end

-- The stacks around a hex, each of them once however wide it is.
local function beside(battle: W.Battle, target: W.Stack, side: C.Side): {W.Stack}
    local found: {W.Stack} = {}
    for _, hex in ipairs(Hex.neighbors(target.front)) do
        local stack = battle:at(hex)
        if stack and stack ~= target and stack.side == side and stack.alive and not table.find(found, stack) then
            table.insert(found, stack)
        end
    end
    return found
end

-- Fire that eats into a stack at the beginning of the next round. The first
-- place of the attacker is counted down once more than the others.
local function ignite(battle: W.Battle, stack: W.Stack, damage: number)
    mark.burn:set(stack, A.amount(mark.burn:get(stack) + damage))
    stack:affect(spell.spontaneousCombustion, if battle:stacks(C.side.attacker)[1] == stack then 2 else 1,
        C.mastery.expert)
end

local function showFortune(stack: W.Stack, luck: number)
    local kind = W.game:creature(stack.creature)
    local name = if kind then kind.plural else stack.name
    ui:sound(if luck > 0 then "goodluck.82m" else "misfort.82m")
    stack:show(if luck > 0 then C.effect.fortune else C.effect.misfortune)
    ui:log(if luck > 0 then text.goodLuck({unit = name}) else text.badLuck({unit = name}))
end

-- What a Shield holds off once.
local function capacity(mastery: C.Mastery, power: number, doubled: boolean): number
    local points = if mastery == C.mastery.grandmaster then power * 15 + 150 else power * 10 + 100
    return if doubled then points * 2 else points
end

local function steal(source: W.Stack, target: W.Stack)
    local kind: Field.Theft = G.roll(Field.theft.attack, Field.theft.damage)
    if kind == Field.theft.attack then
        local loss = math.clamp(target.attack - 1, 0, 4)
        if loss == 0 then return end
        target.attack -= loss
        source.attack += loss
        ui:log(text.stealAttack({attack = loss}))
    elseif kind == Field.theft.defense then
        local loss = math.clamp(target.defense - 1, 0, 4)
        if loss == 0 then return end
        target.defense -= loss
        source.defense += loss
        ui:log(text.stealDefense({defense = loss}))
    elseif kind == Field.theft.speed then
        if target.speed <= 3 then return end
        target.speed -= 1
        source.speed += 1
        ui:log(text.stealSpeed({speed = 1}))
    else
        if target.minDamage <= 1 then return end
        target.minDamage -= 1
        target.maxDamage -= 1
        source.maxDamage += 1
        source.minDamage += 1
        ui:log(text.stealDamage({damage = 1}))
    end
    ui:sound("MAGCHDRN.wav")
end

-- A Master's Fire Shield calls the elementals to the stack it protects.
local function kindle(battle: W.Battle, aim: W.Stack, own: Field.Team?)
    local fire = rank(own, skill.schoolOfFireMagic)
    if not own or fire < C.mastery.master or own.power <= 0 then return end
    local rate = math.min(if fire == C.mastery.grandmaster then 65 else 50,
        own.power // 2 + (if fire == C.mastery.grandmaster then 20 else 10))
    if not A.chance(rate) then return end
    for _, hex in ipairs(Hex.neighbors(aim.hex)) do
        if battle:free(hex) then
            if battle:summon(aim.side, C.creature.fireElemental, math.min(own.power, 1000), hex) then ui:sound("SUMNELM.wav") end
            return
        end
    end
end

local ailments = {spell.weakness, spell.disruptiveRay, spell.sorrow, spell.misfortune, spell.muckAndMire, spell.forgetfulness, spell.blind}

-- What spells on either stack change in a plain blow or shot.
local function exchange(b: Blow)
    local battle, a, d, own, foe = b.battle, b.source, b.target, b.own, b.foe
    local side, other = a.side, Combat.enemy(a.side)
    local air, water = rank(own, skill.schoolOfAirMagic), rank(own, skill.schoolOfWaterMagic)
    local fireGuard, earthGuard = rank(foe, skill.schoolOfFireMagic), rank(foe, skill.schoolOfEarthMagic)
    local kind = Field.current(battle)
    local order = kind == "attack" or kind == "shoot"
    if order and castOnce(other, spell.sorrow) and a:effect(spell.sorrow) ~= 0 and earthGuard >= C.mastery.master
        and d.tier > a.tier then
        local after = A.percent(b.amount, 100 - 5 * (d.tier - a.tier))
        if after > 0 then b.amount = after end
    end
    if d:effect(spell.disruptiveRay) ~= 0 and air >= C.mastery.master then
        b.amount = A.amount(b.amount + a.count * mark.ray:get(d) * (if air == C.mastery.grandmaster then 2 else 1))
    end
    if castOnce(d.side, spell.toughSkin) and d:effect(spell.toughSkin) ~= 0 and earthGuard >= C.mastery.master then
        -- Every second hit makes the skin a little harder.
        if mark.stoneHit:on(d) then
            d.defense += 1
            ui:sound("SHIELD.wav")
            d:show(C.effect.toughSkin)
        end
        mark.stoneHit:mark(d, not mark.stoneHit:on(d))
    end
    if order and own and castOnce(side, spell.prayer) and a:effect(spell.prayer) ~= 0 and water >= C.mastery.master
        and d:is(trait.undead) then
        b.amount = A.percent(b.amount,
            math.min(125, own.power * 2 // 5 + (if water == C.mastery.grandmaster then 105 else 100)))
    end
    local weakRounds = mark.weakness:get(a) - 1
    if weakRounds > 0 and a:effect(spell.weakness) ~= 0
        and rank(foe, skill.schoolOfWaterMagic) >= C.mastery.master and b.amount > 0 then
        b.amount = math.max(1, A.percent(b.amount, 100 - 4 * weakRounds))
    end
    if foe and castOnce(other, spell.shield) and d:effect(spell.shield) ~= 0 and not mark.wardedBlow:on(d)
        and not d:is(trait.summoned) and earthGuard >= C.mastery.master then
        local held = math.min(b.amount, capacity(earthGuard, foe.power, foe.leader.worn[C.item.dragonScaleShield]))
        b.amount -= held
        if b.amount == 0 then b.blocked = true end
        ui:log(text.shield({damage = held}))
        ui:sound("CRUSDFND.wav")
        mark.wardedBlow:set(d, 1)
    end
    if castOnce(other, spell.curse) and a:effect(spell.curse) ~= 0 and fireGuard >= C.mastery.master then
        local count = 1
        for _, id in ipairs(ailments) do
            if a:effect(id) ~= 0 then count += 1 end
        end
        b.amount = A.percent(b.amount, 100 - 5 * count)
    end
    if foe and castOnce(other, spell.misfortune) and a:effect(spell.misfortune) ~= 0
        and fireGuard >= C.mastery.master and A.chance(25) then
        local grand = fireGuard == C.mastery.grandmaster
        b.amount -= A.percent(b.amount, math.min(if grand then 60 else 50, foe.power // 2 + (if grand then 25 else 20)))
        ui:sound("MISFORT.wav")
        a:show(C.effect.misfortune)
    end
    if order and own and castOnce(side, spell.fortune) and a:effect(spell.fortune) ~= 0 and air >= C.mastery.master
        and not C.creatures.siege(a.creature) and not C.creatures.siege(d.creature) and d:accepts(spell.fortune, d.side)
        and A.chance(own.power // 2 + (if air == C.mastery.grandmaster then 30 else 20)) then
        steal(a, d)
    end
end

-- A raised stack drinks the life it takes, once.
local function leech(b: Blow)
    local a, d, own = b.source, b.target, b.own
    local pool = d.life
    if not own or not mark.leech:on(a) or b.battle.active ~= a or Field.commander:get(b.battle) ~= a.side
        or Field.current(b.battle) ~= "attack" or not d:is(trait.alive) or pool <= 0 or b.kind ~= "melee"
        or Field.goal:get(b.battle) ~= d.id then return end
    mark.leech:set(a, 0)
    local rate = own.power
        + (if b.amount >= pool and rank(own, skill.schoolOfEarthMagic) == C.mastery.grandmaster then 15 else 0)
    local missing = math.max(0, a.initial * a.health - a.life)
    local healing = math.min(missing, pool, A.percent(b.amount, rate))
    if healing <= 0 then return end
    ui:log(text.animateDrain({health = healing}))
    ui:sound("ANIMDEAD.wav")
    a:mend(healing)
    a:show(C.effect.drainLife)
end

local function react(b: Blow)
    local battle, a, d, own, foe = b.battle, b.source, b.target, b.own, b.foe
    local side, kind = a.side, b.kind
    local air, water = rank(own, skill.schoolOfAirMagic), rank(own, skill.schoolOfWaterMagic)
    local airGuard, fireGuard = rank(foe, skill.schoolOfAirMagic), rank(foe, skill.schoolOfFireMagic)
    -- Whoever strikes back acts for that moment.
    local direct = not b.event.beside and (battle.active == a or b.answer)
    local melee = kind == "melee" or kind == "around"
    local plain, shot, visible = melee or kind == "shot", not melee, not battle.quick
    local order = Field.current(battle)
    local acting = order == "attack" or order == "shoot"

    local function avoid()
        b.amount = 0
        b.blocked = true
        ui:sound("AIRSHELD.wav")
        ui:log(text.airShield())
    end

    if visible and plain then exchange(b) end

    -- Blind from Hypnotize uses the controlling side's Air skill.
    local controller = Field.commander:get(battle)
    if visible and direct and not b.reply and a.control == controller and side ~= controller and a:effect(spell.hypnotize) > 0
        and ((order == "attack" and melee) or (order == "shoot" and shot)) then
        local master = b.holder
        local mastery = rank(master, skill.schoolOfAirMagic)
        if master and mastery >= C.mastery.master
            and A.chance(master.power + (if mastery == C.mastery.grandmaster then 40 else 20)) then
            mark.blinds:set(a, 1)
        end
    end
    leech(b)
    if visible then
        if plain and acting and own and castOnce(side, spell.mirth) and a:effect(spell.mirth) ~= 0
            and water >= C.mastery.master
            and mark.mirth:get(a) == battle.round + 1 then
            b.amount = A.percent(b.amount, own.power // 2 + (if water == C.mastery.grandmaster then 110 else 100))
            mark.mirth:set(a, 0)
        end
        local aim = battle:stack(Field.struck:get(battle))
        if melee and aim and aim.alive and mark.fireShield:on(aim) and aim:effect(spell.fireShield) > 0
            and aim.creature ~= C.creature.fireElemental then
            kindle(battle, aim, if aim.side == d.side then foe else own)
        end
        if shot and order == "shoot" and foe and castOnce(d.side, spell.airShield) and d:effect(spell.airShield) ~= 0
            and airGuard >= C.mastery.master
            and A.chance(foe.power // 10 + (if airGuard == C.mastery.grandmaster then 8 else 5)) then
            avoid()
        end
    end
    if plain and own and Field.inRound[spell.bless]:on(side) and mark.bless:on(a) and a:effect(spell.bless) ~= 0
        and own.hero.mana > 0 then
        b.amount = A.amount(b.amount + own.hero.mana)
        mark.bless:set(a, 0)
    end
    if shot and own and order == "shoot" and air >= C.mastery.master and a:effect(spell.precision) ~= 0
        and mark.precision:on(a) then
        d:show(C.effect.spontaneousCombustion)
        mark.precision:set(a, 0)
        local splash = A.percent(b.amount, own.power // 5 + 20)
        for _, stack in ipairs(beside(battle, d, d.side)) do
            if splash > 0 then stack:lose(math.min(splash, stack.life), C.effect.none) end
        end
    end
    if b.answer and direct and melee then
        if order == "attack" and foe and d:effect(spell.frenzy) ~= 0 and fireGuard >= C.mastery.master
            and A.chance(foe.power // 5 + (if fireGuard == C.mastery.grandmaster then 30 else 20)) then
            avoid()
        end
        if own and castOnce(side, spell.counterstroke) and air >= C.mastery.master
            and a:effect(spell.counterstroke) ~= 0
            and a:effectRank(spell.counterstroke) >= C.mastery.expert then
            b.amount = A.percent(b.amount, own.power // 3 + (if air == C.mastery.grandmaster then 120 else 110))
        end
    end
    -- What a Fire Shield will throw back.
    if melee then mark.dealt:set(a, math.min(b.amount, d.life)) end
    -- Earth Elementals weaken blows against their side while they stand, and
    -- Water Elementals strengthen those of it.
    if plain and acting then
        if Field.inBattle[spell.summonEarthElemental]:on(d.side) then b.amount = A.percent(b.amount, 95) end
        if Field.inBattle[spell.summonWaterElemental]:on(side) then b.amount = A.percent(b.amount, 105) end
    end
end

-- The Fire Shield of a hero who knows fire.
local function flames(own: Field.Team, upgrade: number): number
    local skills = own.leader.career.skills
    local fire = skills[skill.schoolOfFireMagic]
    local rate = if fire == C.mastery.grandmaster then 125 elseif fire == C.mastery.master then 115 else 100
    local n = A.percent(own.power * 15 + 50 * (1 + math.min(C.mastery.expert, fire)), rate) + 50 * upgrade
    n = A.percent(n, 100 + 10 * skills[skill.sorcery])
    return if own.leader.worn[C.item.orbOfTempestuousFire] then A.percent(n, 125) else n
end

local function protected(damage: number, h: Records.Adventurer): number
    if h.worn[C.item.quietEyeOfTheDragon] then damage -= 50 end
    if h.worn[C.item.dragonScaleShield] then damage -= 50 end
    if h.worn[C.item.necklaceOfDragonteeth] then damage -= 50 end
    return math.max(0, damage)
end

-- The damage that comes back to the striker is drawn when the blow is over,
-- because it depends on what the blow has done.
local function reflect(battle: W.Battle, burned: W.Stack, shield: W.Stack)
    mark.reflected:set(burned, 0)
    if shield:effect(spell.fireShield) == 0 and shield.creature ~= C.creature.efreetSultan then return end
    local own, foe = Field.team(battle, shield.side), Field.team(battle, burned.control)
    local damage = mark.dealt:get(burned) // 5
    if own and mark.fireShield:on(shield) then
        damage += flames(own, if A.enabled(A.choice.spellTrainer) then Careers.mastery(spell.fireShield):get(own.hero) else 0)
    end
    if foe then
        local h, officer = foe.leader, Magic.officer(burned.creature)
        local resist = A.rankValue(skill.magicResistance, h.career.skills[skill.magicResistance])
        if not officer then damage = A.percent(damage, 100 - resist) end
        local chance = resist
        if h.worn[C.item.garnitureOfInterference] then chance += 10 end
        if h.worn[C.item.surcoatOfCounterpoise] then chance += 15 end
        if h.worn[C.item.bootsOfPolarity] then chance += 20 end
        if A.chance(chance) then damage = 0 end
        damage = protected(damage, h)
        if officer then
            damage = A.percent(damage, 100 - A.officerProtection(foe.officer, h.career.skills[skill.magicResistance]))
        end
    end
    if burned:effect(spell.protectionFromFire) > 0 then damage = damage // 2 end
    mark.reflected:set(burned, math.max(1, A.amount(damage)))
end

local function reflected(e: E.StackNumber, r: E.StackNumberResult)
    local damage = mark.reflected:get(e.stack)
    if damage > 0 then r.value = damage end
end

return table.freeze({
    castOnce = castOnce, beside = beside, ignite = ignite, showFortune = showFortune, capacity = capacity,
    protected = protected, react = react, reflect = reflect, reflected = reflected,
})
