--!strict
-- What the officers and the equipment of the advanced classes do with an order:
--
--     Aiming          luck is drawn, more blows, charm, the tent's medicine
--     Attacked        what a blow leaves: stuns, fire, stolen life, weakness
--     Ordered         skeletons, fear, poison, another turn
--     RoundStarted    an officer reloads, returns or gets new helpers
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local Hex = require("../api/hex")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Blows = require("./class_blows")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Field = require("./class_field")
local Growth = require("./officer_growth")
local Magic = require("./class_magic")
local Officers = require("./career_officers")
local Reaction = require("./class_reaction")
local Records = require("./class_records")
local text, trait, spell, kept, mark = T.advanced_classes.battle, C.trait, C.spell, Field.kept, Field.mark
local role, passive = Records.role, Records.passive
local game, cue = W.game, Field.cue

local kinds: {[string]: Field.Order} = {
    move = "move", defend = "defend", melee = "attack", shoot = "shoot", creatureSpell = "cast", spell = "hero",
    wall = "other", heal = "other",
}

-- Both sides draw their luck before a stack walks up or shoots, also one
-- without any if the other has some. The game's own roll finds none
-- afterwards.
local lame = {C.creature.catapult, C.creature.ammoCart, C.creature.firstAidTent, C.creature.arrowTower}
local function tryLuck(battle: W.Battle, stack: W.Stack): number
    local own, luck = Field.team(battle, stack.side), stack.rawLuck
    local odds = if own then Magic.fortune(luck, own.leader.career.skills[C.skill.luck], own.leader.specialty == C.skill.luck,
            own.leader.level, A.count(A.sets.Fortune, own.leader.worn) == 4)
        else Magic.fortune(luck, C.mastery.none, false, 0, false)
    local roll = G.roll(0, 99)
    if luck == 0 then return 0 end
    stack.luck = 0
    if roll >= odds.chance then return 0 end
    return if luck > 0 then math.min(1000, odds.power) else Field.fortune.bad
end

local function draw(battle: W.Battle, stack: W.Stack, target: W.Stack, ranged: boolean)
    if A.oneOf(stack.creature, lame) or (stack.rawLuck == 0 and target.rawLuck == 0) then return end
    local first, second = tryLuck(battle, stack), tryLuck(battle, target)
    mark.fortune:set(stack, first)
    mark.fortune:set(target, second)
    -- A shot shows its luck at once, a blow when it falls.
    if ranged and first ~= 0 then Reaction.showFortune(stack, first) end
end

-- How often a stack strikes beyond what its kind does.
local function train(battle: W.Battle, stack: W.Stack, own: Field.Team, order: Field.Order): number
    local o, more, chief = own.officer, 0, Magic.officer(stack.creature)
    if chief then
        if (Blows.mastery(o, if order == "attack" then role.fighter else role.ranger) or o.inherited == role.scout)
            and G.roll(0, 2) == 1 then more += 1 end
        if (o.path == role.dragonslayer or o.path == role.paladin) and A.chance(25) then more += 1 end
        if o.path == role.prospector then more += 1 end
        if o.master and A.oneOf(o.path, {role.scout, role.prospector, role.lancer}) then more += 1 end
    end
    if (stack.creature == C.creature.ballista or not Field.engine(stack.creature))
        and A.count(A.sets.Devil, own.leader.worn) == 5 and A.chance(25) then
        more += 1
    end
    if stack.creature == C.creature.ballista and order == "shoot" then
        -- The game already grants a second shot at Advanced Artillery.
        local usual = if own.hero:skill(C.skill.battlefieldBallistics) >= C.mastery.advanced then 2 else 1
        more += math.max(0, kept.shots:get(own.side) - usual)
    end
    return math.min(20, more)
end

local resurrection = {85, 82, 80, 78, 75, 65, 45}
local function begin(e: E.Aiming, stack: W.Stack, order: Field.Order)
    local battle, target = e.battle, e.target
    local own = Field.team(battle, stack.side)
    if not own then return end
    local o = own.officer
    if not battle.quick and (order == "attack" or order == "shoot") then
        mark.strikes:set(stack, train(battle, stack, own, order :: Field.Order))
    end
    if not Magic.officer(stack.creature) then return end
    if order == "attack" and target and target.alive and Blows.gift(stack.creature, o, passive.charm)
        and not target:is(trait.immuneToMindSpells) and target:effect(spell.antiMagic) == 0 then
        local limit = A.percent(stack.health + 75 * o.level, o.traits[Records.trait.passive])
        Careers.one("charmLimit"):set(own.hero, limit)
        if target.count * target.health < limit then
            target:affect(spell.hypnotize, 2, C.mastery.expert)
            cue(battle, target, {
                text = text.charm({source = stack.name, target = target.name}),
                sound = "hypnotiz.wav", effect = C.effect.hypnotize,
            })
        end
    end
    if order == "cast" and target and Combat.commanderFaction(stack.creature) == C.faction.castle
        and target.count < target.initial and target.tier >= 1 and target.tier <= 7 then
        local chance = resurrection[target.tier] + math.modf((o.traits[Records.trait.spell] - 100) / 4)
        if A.chance(chance) then target.count += math.min(target.initial - target.count, 8 - target.tier) end
    end
    if o.path == role.lancer and e.hex >= 0 and (order == "move" or order == "attack") then
        local way = Hex.distance(stack.hex, e.hex) - (if order == "attack" then 1 else 0)
        Officers.distance:set(stack.side, Officers.distance:get(stack.side) + math.max(0, way))
    end
end

local function aim(e: E.Aiming, _: E.AimingResult)
    local battle, stack, target = e.battle, e.stack, e.target
    local order: Field.Order = kinds[e.order] or "none"
    if battle.placement then
        Field.give(battle, "none", nil, nil)
        return
    end
    Field.give(battle, order, stack, target)
    for side = 0, 1 do
        kept.prey:set(side, 0)
        kept.fresh:set(side, 1)
    end
    if not stack or order == "hero" then return end
    mark.strikes:set(stack, 0)
    mark.fortune:set(stack, 0)
    if target then mark.fortune:set(target, 0) end
    if target and stack.alive and (order == "attack" or order == "shoot") then draw(battle, stack, target, order == "shoot") end
    kept.answers:set(stack.side, if target and target.replies > 0 then 1 else 0)
    begin(e, stack, order)
end

local function blows(e: E.StackNumber, r: E.StackNumberResult)
    r.value += mark.strikes:get(e.stack)
end

local function attacking(e: E.Attacking, _: E.AttackingResult)
    Field.struck:set(e.battle, e.target.id)
    mark.drained:set(e.source, 0)
    mark.dealt:set(e.source, 0)
    mark.reflected:set(e.source, 0)
end

-- Which numbers of a stack a blow lowers.
export type Weakness = number
local weakness = table.freeze({
    attackOnly = 0, defenseOnly = 1, speedOnly = 2, attackAndDefense = 3, attackAndSpeed = 4, defenseAndSpeed = 5, all = 6,
})

-- Lower some of a stack's numbers. How much each has lost.
local function weaken(target: W.Stack, kind: Weakness, cut: number, slow: number, floor: number): (number, number, number)
    local attack = if A.oneOf(kind, {
        weakness.attackOnly, weakness.attackAndDefense, weakness.attackAndSpeed, weakness.all
    }) then math.clamp(target.attack - 1, 0, cut) else 0
    local defense = if A.oneOf(kind, {
        weakness.defenseOnly, weakness.attackAndDefense, weakness.defenseAndSpeed, weakness.all
    }) then math.clamp(target.defense - 1, 0, cut) else 0
    local speed = if A.oneOf(kind, {
        weakness.speedOnly, weakness.attackAndSpeed, weakness.defenseAndSpeed, weakness.all
    }) then math.clamp(target.speed - floor, 0, slow) else 0
    if attack > 0 then target.attack -= attack end
    if defense > 0 then target.defense -= defense end
    if speed > 0 then target.speed -= speed end
    return attack, defense, speed
end

local function cripple(battle: W.Battle, target: W.Stack, kind: Weakness, cut: number, slow: number, floor: number)
    local attack, defense, speed = weaken(target, kind, cut, slow, floor)
    if attack + defense + speed == 0 then return end
    cue(battle, target, {
        text = text.weaken({target = target.name, attack = attack, defense = defense, speed = speed}),
        sound = "DWRFDFND.wav", effect = C.effect.disruptiveRayBurst,
    })
end

-- The wide ones among the undead and the machines that come to help: the
-- Knights and Dragons of the Necropolis, the Ballista and the Tent.
local function fillsTwo(unit: C.Creature): boolean
    return (unit >= C.creature.blackKnight and unit <= C.creature.ghostDragon) or unit == C.creature.ballista or unit == C.creature.firstAidTent
end

-- Choose among the six neighbors. Mounted reinforcements, the Ballista and
-- the Tent also need the next hex toward the middle of their own side.
local function reinforce(battle: W.Battle, by: W.Stack, unit: C.Creature, power: number): boolean
    local wide = fillsTwo(unit)
    local choices: {C.Hex} = {}
    for _, hex in ipairs(Hex.neighbors(by.hex)) do
        local second = Hex.neighbor(hex, if by.side == C.side.defender then Hex.west else Hex.east)
        if battle:free(hex) and (not wide or (second and battle:free(second))) then table.insert(choices, hex) end
    end
    if #choices == 0 then return false end
    local helper = battle:summon(by.side, unit, 1, choices[G.roll(1, #choices)])
    if not helper then return false end
    if power <= 0 then return true end
    local engine = Field.machine(unit)
    helper.health = math.max(1, A.percent(helper.health, power))
    helper.attack = if engine then A.percent(helper.attack, power) else A.amount(helper.attack * power // 200)
    helper.defense = if engine then A.percent(helper.defense, power) else A.amount(helper.defense * power // 200)
    if not engine then helper.maxDamage = math.max(helper.minDamage, A.amount(helper.maxDamage * power // 50 + 20)) end
    return true
end

-- A Fire Mage's blow bursts into a Fireball, or an Inferno at mastery.
local function burst(battle: W.Battle, a: W.Stack, d: W.Stack, own: Field.Team)
    local id = if own.officer.master then spell.fireblast else spell.spontaneousCombustion
    local fire = game:spell(id)
    if not fire or not a.alive or not d.alive then return end
    local upgrade = if A.enabled(A.choice.spellTrainer) then Careers.mastery(id):get(own.hero) else 0
    local rate = Magic.share(own.leader, id, Field.power(own.side, own.hero), upgrade)
    if own.hero:equipped(C.item.orbOfTempestuousFire) == 1 then rate += 25 end
    local extra = A.percent(A.percent(5 * own.power, rate), own.officer.traits[Records.trait.spell])
        - (if own.officer.master then 90 else 60)
    local damage = A.amount(fire.force * 3 + math.max(0, extra))
    if damage == 0 or not a:blast(id, d.hex, damage, true) then return end
    local o = own.officer
    -- A capped Fire Mage may still have an unclaimed promotion.
    if (o.kills < o.maximum or (o.path == role.fireMage and o.kills >= 30)) and G.roll(0, 2) == 0 then
        Growth.burst(battle, own.side)
    end
end

-- Slayer with Fire mastery can weaken a seventh-tier target after a strike.
local function crush(battle: W.Battle, target: W.Stack, own: Field.Team)
    local rank = Field.rank(own, C.skill.schoolOfFireMagic)
    if rank < C.mastery.master or target.tier < 7 or not target.alive
        or not A.chance(own.power // 2 + (if rank == C.mastery.grandmaster then 30 else 20)) then return end
    local attack, defense, speed = weaken(target, G.roll(weakness.attackOnly, weakness.all), 5, 3, 1)
    if attack + defense + speed == 0 then return end
    cue(battle, target, {
        text = text.crushingBlow({target = target.name}), sound = "DWRFDFND.wav", effect = C.effect.disruptiveRayBurst,
    })
end

local function raiseDead(battle: W.Battle, a: W.Stack, d: W.Stack, own: Field.Team)
    local side, o = own.side, own.officer
    if battle.quick or o.path ~= role.necromant or not kept.summons:on(side) then return end
    local standing = 0
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.alive then standing += 1 end
    end
    if standing >= 19 then return end
    local tier = 2 + Magic.thresholds(o.kills, {21, 31, 41, 51})
    local unit = Combat.native(C.faction.necropolis, if o.master then G.roll(0, 13) else 2 * G.roll(0, tier))
    local level = own.leader.level
    local power = 20 * (d.tier - 1) + (if level >= 50 then 2 * level else level) + 2 * o.kills + a.maxDamage // 10
        + 10 * o.magic + o.traits[Records.trait.spell]
    if reinforce(battle, a, unit, power) then kept.summons:set(side, kept.summons:get(side) - 1) end
end

-- A Marksman looks for another target.
local function shootOn(battle: W.Battle, a: W.Stack, d: W.Stack)
    kept.follows:set(a.side, kept.follows:get(a.side) - 1)
    local choices: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(d.side)) do
        if stack.alive and stack.creature ~= C.creature.arrowTower and not stack.disabled then table.insert(choices, stack) end
    end
    local target = if #choices > 0 then choices[G.roll(1, #choices)] else nil
    if target and target ~= a then a:shoot(target) end
end

local clouds = {C.creature.magog, C.creature.lich, C.creature.powerLich, C.creature.dracolich}
local function after(e: E.Attacked, _: E.AttackedResult)
    local battle, a, d = e.battle, e.source, e.target
    if mark.blinds:on(a) then
        mark.blinds:set(a, 0)
        if e.landed and d.alive then
            d:affect(spell.blind, 2, C.mastery.expert)
            cue(battle, d, {sound = "BLIND.wav", effect = C.effect.blind})
        end
    end
    -- Neither the fire of a Magog nor the cloud of a Lich gets any further.
    if (e.ranged and A.oneOf(a.creature, clouds)) or kept.opening:on(a.side) then return end
    local own = Field.team(battle, a.side)
    local officer = own ~= nil and Magic.officer(a.creature)
    if own and not e.ranged and (a == battle.active or e.role == "reply") and d.count > 1 and d:is(trait.alive) and not d:is(trait.done)
        and own.leader.worn[C.item.ogresClubOfHavoc]
        and A.chance(if A.count(A.sets.Basilisk, own.leader.worn) == 4 then 12 else 6) then
        d:mark(trait.done, true)
        d.replies = 0
        cue(battle, d, {sound = "wood vs metal01l.wav", effect = C.effect.lightningDust})
    end
    if own and officer and not e.ranged
        and (own.officer.path == role.fireMage or own.officer.inherited == role.fireMage) then
        burst(battle, a, d, own)
    end
    if e.ranged then
        if own and officer and not battle.quick and own.officer.path == role.marksman and kept.follows:on(a.side) then
            shootOn(battle, a, d)
        end
    else
        local drained = mark.drained:get(a)
        mark.drained:set(a, 0)
        local gain = if a.alive then math.min(drained, a.initial * a.health - a.life) else 0
        if gain > 0 then
            cue(battle, nil, {text = text.lifeDrain({source = a.name, health = gain}), sound = "DRAINLIF.wav"})
            a:mend(gain)
            a:show(C.effect.drainLife)
        end
        if own and officer and e.role == "reply" and not battle.quick and own.officer.path == role.retaliator
            and own.officer.master
            and kept.fresh:on(a.side) and A.chance(50) and a.alive and d.alive then
            kept.fresh:set(a.side, 0)
            a:strike(d)
        end
    end
    if own and officer and d.alive and Blows.gift(a.creature, own.officer, passive.attackAndDefense)
        and (d.attack > 1 or d.defense > 1 or d.speed > 3)
        and A.chance(A.percent(own.officer.level // 2 + 40, own.officer.traits[Records.trait.passive])) then
        local level = own.officer.level
        cripple(battle, d, G.roll(weakness.attackOnly, weakness.all), 2 + Magic.thresholds(level, {30, 45, 55}),
            if level >= 25 then 2 else 1, 1)
    end
    local holder = a.hero
    if d.alive and holder and holder:wears(if e.ranged then C.item.bowOfSeeking else C.item.axeOfSmashing) and A.chance(10) then
        cripple(battle, d, weakness.all, 4, 1, 3)
    end
    if own and Reaction.castOnce(a.side, spell.slayer) and a:effect(spell.slayer) ~= 0 then crush(battle, d, own) end
    if own and officer then raiseDead(battle, a, d, own) end
    if not e.ranged and a.alive then Reaction.reflect(battle, a, d) end
end

-- Souls fill a stack of Skeleton Warriors first, then one of Skeletons.
local function gather(battle: W.Battle)
    for side = 0, 1 do
        local prey = if kept.prey:on(side) then battle:stack(kept.prey:get(side)) else nil
        local eater, before = Commanders.stack(battle, side), kept.herd:get(side)
        kept.prey:set(side, 0)
        if not prey or not eater or not eater.alive or prey.count >= before then continue end
        for _, id in ipairs({C.creature.skeletonWarrior, C.creature.skeleton}) do
            local choices: {W.Stack} = {}
            for i, stack in ipairs(battle:stacks(side)) do
                if i <= 8 and stack.creature == id and stack.alive and stack.slot > 0 and not stack:is(trait.clone) then
                    table.insert(choices, stack)
                end
            end
            if #choices == 0 then continue end
            local bones = choices[G.roll(1, #choices)]
            local raised = math.max(1, A.percent((before - prey.count) // (if kept.shooting:on(side) then 10 else 5), kept.souls:get(side)))
            bones.initial = math.max(bones.initial, bones.count) + raised
            bones.count += raised
            cue(battle, bones, {text = text.soulEater({count = raised}), sound = "ANIMDEAD.wav", effect = C.effect.animateDead})
            break
        end
    end
end

local function poisons(stack: W.Stack): boolean
    local c = if Commanders.enhanced() and Commanders.leads(stack) then Commanders.of(stack.owner) else nil
    return c ~= nil and Commanders.has(c.abilities, Commanders.talent.stare)
end

local function general(battle: W.Battle, stack: W.Stack, order: Field.Order, target: W.Stack?, own: Field.Team)
    local o = own.officer
    if (order == "move" or order == "defend" or order == "attack") and A.chance(o.kills // 10 + 20) then
        for _, foe in ipairs(battle:stacks(Combat.enemy(stack.side))) do
            if not foe.alive or Hex.distance(stack.front, foe.front) > 2 then continue end
            cue(battle, foe, {sound = "Fear.wav", effect = C.effect.fear})
            foe:mark(trait.done, true)
            foe.replies = 0
        end
    end
    if not o.master or not stack.alive or not target or target.alive or not Magic.officer(target.creature) then return end
    for _, ally in ipairs(battle:stacks(stack.side)) do
        if not ally.alive or Field.engine(ally.creature) then continue end
        ally.attack += 4
        ally.defense += 4
        ally.speed += 1
    end
    cue(battle, nil, {text = text.generalVictory(), sound = "Heroism.wav"})
end

local function finish(e: E.Ordered, _: E.OrderedResult)
    local battle, stack, target = e.battle, e.stack, e.target
    local order = Field.current(battle)
    if battle.placement or not stack or stack.id ~= Field.actor:get(battle) then return end
    mark.fortune:set(stack, 0)
    mark.strikes:set(stack, 0)
    if target then mark.fortune:set(target, 0) end
    gather(battle)
    local own = Field.team(battle, stack.side)
    if own and Magic.officer(stack.creature) then
        if own.officer.path == role.general then general(battle, stack, order, target, own) end
        if own.officer.path == role.king and own.officer.master and stack.alive and order ~= "none"
            and order ~= "defend" and order ~= "hero" and kept.repeated:get(stack.side) ~= battle.round then
            kept.repeated:set(stack.side, battle.round)
            stack:mark(trait.done, false)
        end
    end
    if not target or (order ~= "attack" and order ~= "shoot") then return end
    -- Both sides draw before either poison takes effect.
    local attack = poisons(stack) and G.roll(0, 99) < 50
    local answer = order == "attack" and poisons(target) and kept.answers:on(stack.side) and target.alive
        and not stack:is(trait.freeAttack) and G.roll(0, 99) < 50
    if attack and target.alive and target:is(trait.alive) then
        stack:cast(spell.poison, target.hex, C.mastery.basic, 3)
    end
    if answer and stack.alive and stack:is(trait.alive) then
        target:cast(spell.poison, stack.hex, C.mastery.basic, 3)
    end
end

-- The order is over, and what happens next belongs to nobody's.
local function rest(e: E.Ordered, _: E.OrderedResult)
    Field.give(e.battle, "none", nil, nil)
end

-- All that a hero's attack costs the enemy counts for the hero, be it a blow,
-- a stare or the hero's own army in a moat.
local weapon = Careers.one("weaponDamage")
local function tally(e: E.Landing, r: E.LandingResult)
    local order, hero = Field.current(e.battle), e.battle:hero(e.battle.control)
    if r.blocked or not hero or (order ~= "attack" and order ~= "shoot") then return end
    weapon:set(hero, math.min(2147483647, weapon:get(hero) + math.min(r.amount, e.stack.life)))
end

-- What an officer gets with each round.
local function regroup(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    for side = 0, 1 do
        kept.volley:set(side, 0)
        local own, chief = Field.team(battle, side), Commanders.stack(battle, side)
        if not own or not chief then continue end
        local o = own.officer
        kept.follows:set(side, if o.path == role.marksman then o.kills // 50 + (if o.master then 2 else 1) else 0)
        kept.called:set(side, 0)
        kept.closedWound:set(side, 0)
        if battle.round == 1 then
            kept.summons:set(side, if o.path == role.necromant then o.kills // 10 + 3 else 0)
            kept.machines:set(side, if o.path == role.constructor then o.kills // 40 + 1 else 0)
        end
        if o.path == role.sniper and chief.alive then chief.shots = 1 end
        if battle.round > 1 and not kept.risen:on(side) and Blows.mastery(o, role.undead)
            and not chief.alive and chief.health >= 4
            and not chief:is(trait.dragon) and chief:raise(chief.health // 4, true) then
            kept.risen:set(side, 1)
            cue(battle, chief, {text = text.commanderRises(), sound = "Resurect.wav"})
        end
    end
end

-- An officer who regenerates closes a part of the wound before the usual one.
local function heal(e: E.Regenerating, _: E.RegeneratingResult)
    local battle, stack = e.battle, e.stack
    local c = if not battle.quick and Commanders.leads(stack) then Commanders.of(stack.owner) else nil
    if not c or kept.closedWound:on(stack.side) or not Commanders.has(c.abilities, Commanders.talent.regenerate) then return end
    local own = assert(stack.owner)
    local amount = if own.id == C.hero.lordHaart then A.percent(stack.health, (c.level + 1) // 2 + 5) + 20
        else A.percent(stack.health, 5) + 50
    kept.closedWound:set(stack.side, 1)
    local healed = stack:heal(amount) or 0
    cue(battle, stack, {text = text.commanderHeals({health = healed}), sound = "Cure.wav", effect = C.effect.cure})
end

-- A Constructor sets up a machine at its side.
local function construct(e: E.StackReady, _: E.StackReadyResult)
    local battle, stack = e.battle, e.stack
    local side = stack.side
    if battle.quick or not stack.alive or not kept.machines:on(side) or kept.called:on(side) or not Commanders.leads(stack) then
        return
    end
    local own = Field.team(battle, side)
    if not own or own.officer.path ~= role.constructor then return end
    local o = own.officer
    if reinforce(battle, stack, G.roll(C.creature.ballista, C.creature.ammoCart), if o.master then 100 + o.kills else 0) then
        kept.machines:set(side, kept.machines:get(side) - 1)
        kept.called:set(side, 1)
    end
end

return table.freeze({
    aim = aim, blows = blows, attacking = attacking, after = after, finish = finish, regroup = regroup, heal = heal,
    construct = construct, rest = rest, tally = tally,
})
