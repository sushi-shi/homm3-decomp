--!strict
-- What the combat spells of a Master or Grandmaster do beside their usual
-- effect. A round and an order pass through these steps:
--
--     RoundStarted   last round's gifts end, elementals grow, stacks burn
--     Aiming         mirrors, new mines, the spells that wait for a moment
--     SpellTook      a stack is under the hero's spell
--     Ordered        the gifts of the spell, walls that shelter, rage
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local Hex = require("../api/hex")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Field = require("./class_field")
local spell, skill, unit, trait = C.spell, C.skill, C.creature, C.trait
local kept, mark, rank, cue = Field.kept, Field.mark, Field.rank, Field.cue
local ui = W.ui
type Team = Field.Team

local fields, tally = Field.ledger()
-- The present spell of a hero: whether it earns the gifts below, the round
-- in which this hero has called elementals by it, and what the donor of a
-- Sacrifice was.
local tracked = tally("tracked") :: Field.Flag
local summoned, animated, sacrificed = tally("summoned") :: Field.Flag, tally("animated") :: Field.Flag,
    tally("sacrificed") :: Field.Flag
local lastCall: {[C.Spell]: State.Saved<C.Side, C.Amount>} = {}
for id = spell.summonFireElemental, spell.summonAirElemental do lastCall[id] = tally("lastCall." .. tostring(id)) end
local berserk, spread = tally("berserk") :: Field.Flag, tally("spread") :: Field.Flag
-- The number of the last stack of elementals that a spell has called.
local arrived = tally("arrived") :: State.Saved<C.Side, C.Id>

-- A stack under the present spell, its Berserk before the order, the rank of
-- a Blind that the order took away, and what a wall or a spell lends to it.
type Count = State.Saved<W.Stack, C.Amount>
local function own(name: string): Count return State.stack("classes." .. name) end
local touched, raging, sighted, standing = own("touched") :: State.Saved<W.Stack, C.Spell>, own("raging"),
    own("sighted"), own("standing")
local lent = {
    attack = own("lentAttack"), defense = own("lentDefense"), speed = own("lentSpeed"),
    health = own("wallHealth"), damage = own("wallDamage"),
}
-- An expert's Blind in `sighted`, which keeps one more than the rank.
local expertBlind = 4
local enraged = own("enraged") :: Field.Mark

local function school(mask: C.School): C.Skill
    if bit32.btest(mask, C.school.fire) then return skill.schoolOfFireMagic end
    if bit32.btest(mask, C.school.air) then return skill.schoolOfAirMagic end
    if bit32.btest(mask, C.school.water) then return skill.schoolOfWaterMagic end
    return skill.schoolOfEarthMagic
end

local function every(battle: W.Battle, act: (W.Stack) -> ())
    for side = 0, 1 do
        for _, stack in ipairs(battle:stacks(side)) do act(stack) end
    end
end

-- An enemy's curse on a side whose Master holds up mirrors falls back.
local reflected = {spell.curse, spell.weakness, spell.sorrow, spell.misfortune, spell.muckAndMire, spell.berserk, spell.forgetfulness}
local function reflect(battle: W.Battle, side: C.Side, id: C.Spell)
    local foe = Field.team(battle, Combat.enemy(side))
    if not foe or not A.oneOf(id, reflected) or not Field.inBattle[spell.backlash]:on(foe.side)
        or rank(foe, skill.schoolOfAirMagic) < C.mastery.master then return end
    local choices: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.alive and not Field.engine(stack.creature) then table.insert(choices, stack) end
    end
    if #choices == 0 then return end
    for _, stack in ipairs(battle:stacks(foe.side)) do
        if stack.alive and stack:effect(spell.backlash) > 0 then
            choices[G.roll(1, #choices)]:affect(id, math.clamp(foe.power, 1, 1000), C.mastery.expert)
        end
    end
end

local remembered = {
    spell.mirth, spell.protectionFromAir, spell.protectionFromFire, spell.protectionFromWater, spell.protectionFromEarth,
    spell.prayer, spell.sorrow, spell.weakness, spell.curse, spell.shield, spell.misfortune, spell.fortune,
}
local function prepare(battle: W.Battle, caster: Team, id: C.Spell)
    local side, book = caster.side, W.game:spell(id)
    if not book or id == spell.magicBolt or not caster.leader.human
        or rank(caster, school(book.schools)) < C.mastery.master then return end
    if not A.oneOf(id, {spell.dispel, spell.frenzy, spell.antiMagic})
        and (id ~= spell.sacrifice or not sacrificed:on(side)) then
        tracked:set(side, 1)
    end
    if A.oneOf(id, remembered) then
        Field.inBattle[id]:set(side, 1)
    elseif id >= spell.summonFireElemental and id <= spell.summonAirElemental then
        summoned:set(side, 1)
    elseif id == spell.landMine
        or (id == spell.teleport and rank(caster, skill.schoolOfFireMagic) >= C.mastery.master) then
        kept.mines:set(C.side.attacker, kept.mines:get(C.side.attacker) + 1)
    elseif id == spell.firestorm then
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.alive then stack:affect(spell.protectionFromFire, 1, C.mastery.expert) end
        end
    elseif id == spell.berserk then
        berserk:set(C.side.attacker, 1)
    end
end

local function order(e: E.Aiming, _: E.AimingResult)
    local battle, stack = e.battle, e.stack
    if battle.placement then return end
    local side, id = battle.control, if e.order == "spell" then e.spell else spell.none
    local caster = Field.team(battle, side)
    tracked:set(side, 0)
    every(battle, function(one)
        touched:set(one, 0)
        sighted:set(one, 0)
        standing:set(one, if one.alive then one.hex + 1 else 0)
        raging:set(one, one:effect(spell.berserk))
        enraged:set(one, 0)
    end)
    if id == spell.fireShield and e.target then mark.fireShield:set(e.target, 1) end
    if battle.quick then return end
    if caster and id >= spell.firstCombatSpell and id < spell.stoneGaze then prepare(battle, caster, id) end
    if stack and stack.side == side then
        if e.order == "melee" and e.target and Field.inRound[spell.bloodLust]:on(side) and stack:effect(spell.bloodLust) ~= 0
            and rank(caster, skill.schoolOfFireMagic) >= C.mastery.master then
            enraged:set(stack, 1)
        end
        if stack:effect(spell.mirth) ~= 0 and rank(caster, skill.schoolOfWaterMagic) >= C.mastery.master
            and stack:is(trait.morale) then
            every(battle, function(one) mark.mirth:set(one, 0) end)
            mark.mirth:set(stack, battle.round + 1)
        end
    end
    if id >= spell.firstCombatSpell then reflect(battle, side, id) end
end

-- A spell of the present order has taken hold of a stack.
local function took(e: E.SpellTook, _: E.SpellTookResult)
    if e.hero and e.hero == e.battle:hero(e.battle.control) then touched:set(e.stack, e.spell) end
end

-- What a spell lends ends with it.
local function giveBack(stack: W.Stack, id: C.Spell?)
    if (not id or id == spell.toughSkin) and lent.defense:on(stack) then
        stack.defense = math.max(0, stack.defense - lent.defense:get(stack))
        lent.defense:set(stack, 0)
    end
    if (not id or id == spell.bloodLust) and lent.attack:on(stack) then
        stack.attack = math.max(0, stack.attack - lent.attack:get(stack))
        lent.attack:set(stack, 0)
    end
    if (not id or id == spell.tailWind or id == spell.muckAndMire) and lent.speed:on(stack) then
        stack.speed = math.max(1, stack.speed - lent.speed:get(stack))
        lent.speed:set(stack, 0)
    end
end

local function left(e: E.SpellLeft, _: E.SpellLeftResult)
    local stack = e.stack
    giveBack(stack, e.spell)
    if e.spell == spell.weakness then mark.weakness:set(stack, 0) end
    if touched:get(stack) == e.spell then touched:set(stack, 0) end
    if e.spell == spell.blind then sighted:set(stack, e.rank + 1) end
end

local function lend(stack: W.Stack, id: C.Spell, strength: number)
    if id == spell.toughSkin then
        stack.defense += 5
        lent.defense:set(stack, 5)
    elseif id == spell.bloodLust then
        stack.attack += strength
        lent.attack:set(stack, strength)
    elseif id == spell.tailWind then
        stack.speed += 1
        lent.speed:set(stack, 1)
    elseif stack.speed > 1 then
        stack.speed -= 1
        lent.speed:set(stack, -1)
    end
end

-- The first such spell of a round is stronger until the next one.
local function pulse(battle: W.Battle, caster: Team, id: C.Spell)
    local side = caster.side
    if id == spell.toughSkin then Field.inBattle[id]:set(side, 1) end
    local round = Field.inRound[id]
    if not round:on(side) then
        if id == spell.deathRipple then
            kept.gloom:set(Combat.enemy(side), 1)
            round:set(side, 1)
        elseif id == spell.sacredBreath then
            kept.cheer:set(side, 1)
            round:set(side, 1)
        else
            local strength = if id == spell.bloodLust then kept.strength:get(side) else 1
            every(battle, function(stack)
                if strength == 0 or touched:get(stack) ~= id or not stack.alive or stack:effect(id) == 0 then return end
                round:set(side, 1)
                if (id == spell.tailWind or id == spell.muckAndMire) and stack:is(trait.siegeWeapon) then return end
                lend(stack, id, strength)
            end)
        end
    end
    if id == spell.tailWind then Field.inRound[spell.muckAndMire]:set(Combat.enemy(side), 0) end
    if id == spell.muckAndMire then Field.inRound[spell.tailWind]:set(Combat.enemy(side), 0) end
end

-- A Teleport leaves mines around the stack that has moved, and Quicksand
-- also protects every own shooter:
--
--      m m         the shooter o and the trap t
--     m o m             o o t
--      m m
local function lay(by: W.Stack, id: C.Spell, hex: C.Hex?)
    if hex and by.alive then by:trap(id, hex) end
end

local function guard(battle: W.Battle, side: C.Side)
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.alive and stack:is(trait.shootingArmy) then
            lay(stack, spell.quicksand,
                Hex.neighbor(stack.front, if side == C.side.defender then Hex.west else Hex.east))
        end
    end
end

local function minefield(battle: W.Battle, side: C.Side)
    local by = battle.active
    if not by then return end
    for i, stack in ipairs(battle:stacks(side)) do
        -- On the attacking side the original looks at eleven stacks only.
        if side == C.side.attacker and i > 11 then break end
        local before = standing:get(stack)
        if before == 0 or stack.hex == before - 1 then continue end
        for _, hex in ipairs(Hex.neighbors(stack.hex)) do lay(by, spell.landMine, hex) end
        if stack:is(trait.doubleWide) then
            for _, hex in ipairs(Hex.neighbors(stack.hex + (if side == C.side.defender then -1 else 1))) do
                lay(by, spell.landMine, hex)
            end
        end
    end
end

-- A creature of the donor returns for the rest of the battle.
local function martyr(battle: W.Battle, side: C.Side)
    for _, donor in ipairs(battle:stacks(side)) do
        if donor.alive or not standing:on(donor) then continue end
        local initial = math.max(1, donor.initial)
        local one = if battle:free(donor.hex) then battle:summon(side, donor.creature, 1, donor.hex) else nil
        if not one then return end
        one.health = math.clamp(one.health * initial // 3, 1, 2147483647)
        one.maxDamage = math.min(2147483647, one.maxDamage * initial)
        one:affect(spell.sacrifice, 10, C.mastery.expert)
        one:affect(spell.tailWind, 3, C.mastery.expert)
        sacrificed:set(side, 1)
        return
    end
end

local gifts = {
    spell.shield, spell.airShield, spell.fireShield, spell.protectionFromAir, spell.protectionFromFire,
    spell.protectionFromWater, spell.protectionFromEarth, spell.backlash, spell.bless, spell.bloodLust,
    spell.precision, spell.toughSkin, spell.prayer, spell.mirth, spell.fortune, spell.tailWind,
    spell.slayer, spell.counterstroke,
}
type Wall = State.Saved<W.Battle, C.Flag>
local walls: {Wall} = {}
for hex = 0, Hex.cells - 1 do walls[hex] = State.battle("classes.wall." .. tostring(hex)) :: Wall end

local function improve(battle: W.Battle, caster: Team, id: C.Spell, hex: C.Hex, target: W.Stack?)
    local side, water = caster.side, rank(caster, skill.schoolOfWaterMagic)
    if A.oneOf(id, {spell.toughSkin, spell.bloodLust, spell.tailWind, spell.muckAndMire, spell.deathRipple, spell.sacredBreath}) then
        pulse(battle, caster, id)
    elseif id == spell.stoneWall then
        if hex >= 0 and battle:wall(hex) == hex then walls[hex]:set(battle, 1) end
    elseif id == spell.weakness then
        every(battle, function(stack)
            if touched:get(stack) == id then mark.weakness:set(stack, 1) end
        end)
    elseif id == spell.cure then
        Field.inRound[spell.muckAndMire]:set(Combat.enemy(side), 0)
    elseif id == spell.curse then
        Field.inRound[spell.bless]:set(Combat.enemy(side), 0)
    elseif id == spell.bless or id == spell.precision then
        if id == spell.bless then Field.inRound[id]:set(side, 1) end
        for _, stack in ipairs(battle:stacks(side)) do
            if id == spell.bless then mark.bless:set(stack, 1) else mark.precision:set(stack, 1) end
        end
    elseif A.oneOf(id, {spell.airShield, spell.backlash, spell.counterstroke, spell.slayer}) then
        Field.inBattle[id]:set(side, 1)
    elseif id >= spell.summonFireElemental and id <= spell.summonAirElemental then
        lastCall[id]:set(side, battle.round)
    elseif id == spell.clone then
        every(battle, function(stack)
            if not stack.alive or not stack:is(trait.clone) then return end
            local count = A.amount((stack.count * (if water == C.mastery.grandmaster then 135 else 125) + 99) // 100)
            stack.initial = math.max(stack.initial, count)
            stack.count = count
        end)
    elseif id == spell.resurrection then
        local gift = gifts[G.roll(1, #gifts)]
        if target and target.alive then target:affect(gift, 2, C.mastery.expert) end
    elseif id == spell.disruptiveRay and target and target.alive then
        mark.ray:set(target, math.min(1000, mark.ray:get(target) + 1))
        if target:effect(spell.toughSkin) ~= 0 then target:dispel(spell.toughSkin) end
    elseif id == spell.forgetfulness and water >= C.mastery.master then
        every(battle, function(stack)
            if stack.alive and stack:effect(id) ~= 0
                and G.roll(0, 99) < caster.power // 5 + (if water == C.mastery.grandmaster then 10 else 5) then
                stack:affect(spell.berserk, 1, C.mastery.expert)
            end
        end)
    elseif id == spell.sacrifice then
        martyr(battle, side)
    elseif id == spell.quicksand then
        guard(battle, side)
    elseif id == spell.teleport then
        minefield(battle, side)
    elseif id == spell.earthquake then
        for _, stack in ipairs(battle:stacks(Combat.enemy(side))) do
            if not stack.alive then continue end
            if G.roll(0, 99) < math.min(30, caster.power * 3 // 10 + 15) then
                stack:affect(spell.paralyze, 1, C.mastery.none)
            end
            if stack.shots > 0 and G.roll(0, 1) == 1 then
                stack.shots = math.max(0, stack.shots - 3)
                stack:show(C.effect.misfortune)
            end
        end
    elseif id == spell.animateDead and target and target.alive and target.side == side and target:is(trait.undead)
        and not animated:on(side) and target.life > kept.lifeBefore:get(side) then
        mark.leech:set(target, 1)
        animated:set(side, 1)
    end
end

local function cure(battle: W.Battle, caster: Team)
    local book = W.game:spell(spell.cure)
    if not book then return end
    local h = caster.leader
    local heal = caster.power * book.force + book:effect(C.mastery.expert)
    if rank(caster, skill.schoolOfWaterMagic) == C.mastery.grandmaster then heal += 100 end
    if h.spellSpecialty == spell.cure then heal *= if h.level >= 50 then 4 else 2 end
    for _, stack in ipairs(battle:stacks(caster.side)) do
        if stack.alive and not stack:is(trait.clone) and not stack:is(trait.summoned)
            and (stack.count ~= stack.initial or stack.wound > 0) and heal > 0 then stack:mend(A.amount(heal)) end
    end
end

-- A stack beside the wall of a Master is harder to beat and hits harder:
--
--       # # # #
--      s s
local function entrench(battle: W.Battle)
    local function beside(hex: C.Hex): boolean
        for _, other in ipairs(Hex.neighbors(hex)) do
            local wall = battle:wall(other)
            if wall and walls[wall]:on(battle) then return true end
        end
        return false
    end
    every(battle, function(stack)
        local near, sheltered = stack.alive and (beside(stack.hex) or beside(stack.front)), lent.health:on(stack)
        if near and not sheltered then
            local health, damage = math.max(1, stack.health // 2 + stack.health % 2), stack.tier + 1
            stack.health += health
            stack.maxDamage += damage
            stack.minDamage += damage
            lent.health:set(stack, health)
            lent.damage:set(stack, damage)
            cue(battle, stack, {sound = "MAGCHDRN.wav", effect = C.effect.magicDrain})
        elseif sheltered and not near then
            stack.health = math.max(1, stack.health - lent.health:get(stack))
            stack.minDamage = math.max(0, stack.minDamage - lent.damage:get(stack))
            stack.maxDamage = math.max(0, stack.maxDamage - lent.damage:get(stack))
            lent.health:set(stack, 0)
            lent.damage:set(stack, 0)
        end
    end)
end

-- A stack that comes back to its senses is tired, and may pass the rage on.
local function exhaust(battle: W.Battle, target: W.Stack?)
    for side = 0, 1 do
        for i, stack in ipairs(battle:stacks(side)) do
            if i > (if side == C.side.attacker then 10 else 9) or not stack.alive or not raging:on(stack)
                or stack:effect(spell.berserk) ~= 0 then
                continue
            end
            stack:affect(spell.muckAndMire, 2, C.mastery.expert)
            stack:show(C.effect.muckAndMire)
            if target and target.alive and not spread:on(C.side.attacker) and not Field.engine(target.creature)
                and target:effect(spell.berserk) == 0 and G.roll(0, 5) == 1 then
                target:affect(spell.berserk, 2, C.mastery.expert)
                target:show(C.effect.berserk)
                spread:set(C.side.attacker, 1)
            end
        end
    end
end

local function resolve(e: E.Ordered, _: E.OrderedResult)
    local battle, stack, target = e.battle, e.stack, e.target
    if battle.placement then return end
    local side = Field.commander:get(battle)
    local caster = Field.team(battle, side)
    if not battle.quick then
        local id = if e.order == "spell" then e.spell else spell.none
        if caster and tracked:on(side) and id >= spell.firstCombatSpell then
            improve(battle, caster, id, e.hex, target)
            if id == spell.cure then cure(battle, caster) end
        end
        -- Who loses an expert's Blind to an enemy who masters fire stays
        -- blind for one more round.
        if (id == spell.cure or id == spell.dispel)
            and rank(Field.team(battle, Combat.enemy(side)), skill.schoolOfFireMagic) >= C.mastery.master then
            every(battle, function(one)
                if sighted:get(one) == expertBlind and one.alive and one:effect(spell.blind) == 0 then
                    one:affect(spell.blind, 1, C.mastery.advanced)
                end
            end)
        end
        if stack and stack.alive and enraged:on(stack) and target and not target.alive and not target:is(trait.sacrificed) then
            stack.attack += 3
            cue(battle, nil, {sound = "BLOODLUS.wav"})
        end
        entrench(battle)
        if berserk:on(C.side.attacker) then exhaust(battle, target) end
    end
    tracked:set(side, 0)
end

-- Elementals that a Master has called change the blows of both armies while
-- they stand.
local function called(e: E.SpellCast, _: E.SpellCastResult)
    if e.spell < spell.summonFireElemental or e.spell > spell.summonAirElemental then return end
    local newest: W.Stack? = nil
    for _, stack in ipairs(e.battle:stacks(e.side)) do
        if stack.alive and stack:is(trait.summoned) and (not newest or stack.id > newest.id) then newest = stack end
    end
    -- Without room on the field the spell has called nobody.
    if not newest or newest.id <= arrived:get(e.side) then return end
    arrived:set(e.side, newest.id)
    if e.spell == spell.summonFireElemental then newest:affect(spell.fireShield, 99, C.mastery.expert)
    elseif e.spell == spell.summonAirElemental then newest.speed += 1
    else Field.inBattle[e.spell]:set(e.side, 1) end
end

local function turn(e: E.StackReady, _: E.StackReadyResult)
    local battle, water, earth = e.battle, Field.inBattle[spell.summonWaterElemental], Field.inBattle[spell.summonEarthElemental]
    if battle.quick or not e.stack.hero then return end
    if not (water:on(0) or water:on(1) or earth:on(0) or earth:on(1)) then return end
    for side = 0, 1 do
        local wet: C.Flag, stony: C.Flag = 0, 0
        for _, stack in ipairs(battle:stacks(side)) do
            if not stack.alive or not stack:is(trait.summoned) then continue end
            if stack.creature == unit.earthElemental or stack.creature == unit.magmaElemental then stony = 1 end
            if stack.creature == unit.waterElemental or stack.creature == unit.iceElemental then wet = 1 end
        end
        water:set(side, wet)
        earth:set(side, stony)
    end
end

local elements = {
    {spell = spell.summonFireElemental, school = skill.schoolOfFireMagic, normal = unit.fireElemental, greater = unit.energyElemental},
    {spell = spell.summonEarthElemental, school = skill.schoolOfEarthMagic, normal = unit.earthElemental, greater = unit.magmaElemental},
    {spell = spell.summonWaterElemental, school = skill.schoolOfWaterMagic, normal = unit.waterElemental, greater = unit.iceElemental},
    {spell = spell.summonAirElemental, school = skill.schoolOfAirMagic, normal = unit.airElemental, greater = unit.stormElemental},
}
local function settle(battle: W.Battle)
    for side = 0, 1 do
        local caster = Field.team(battle, side)
        for _, stack in ipairs(battle:stacks(side)) do
            giveBack(stack, nil)
            local weak = mark.weakness:get(stack)
            if weak > 0 then mark.weakness:set(stack, math.min(26, weak + 1)) end
            if not caster or not stack.alive or not stack:is(trait.summoned) or not summoned:on(side) then continue end
            for _, kind in ipairs(elements) do
                local last = lastCall[kind.spell]:get(side)
                if last == 0 and not lastCall[kind.spell]:on(Combat.enemy(side)) then continue end
                -- The call of the last round, or a first one of either side.
                if battle.round > math.max(1, last) + 1 then continue end
                local grand = rank(caster, kind.school) == C.mastery.grandmaster
                if stack.creature == (if grand then kind.greater else kind.normal) then
                    local count = A.percent(stack.count, caster.power // 2 + (if grand then 120 else 110))
                    if count > 0 then
                        stack.initial = math.max(stack.count, count)
                        stack.count = count
                        stack.initial = count
                    end
                end
            end
        end
    end
end

-- Protection spells of a Master also shake off the curses of their school.
local guards = {
    {id = spell.protectionFromAir, school = skill.schoolOfAirMagic, harmful = {spell.hypnotize}},
    {id = spell.protectionFromFire, school = skill.schoolOfFireMagic, harmful = {spell.curse, spell.misfortune, spell.berserk, spell.blind}},
    {id = spell.protectionFromWater, school = skill.schoolOfWaterMagic, harmful = {spell.weakness, spell.forgetfulness}},
    {id = spell.protectionFromEarth, school = skill.schoolOfEarthMagic, harmful = {spell.sorrow, spell.muckAndMire}},
}
local function cleanse(battle: W.Battle)
    for side = 0, 1 do
        local caster = Field.team(battle, side)
        if not caster then continue end
        for _, ward in ipairs(guards) do
            local grade = rank(caster, ward.school)
            if not Field.inBattle[ward.id]:on(side) or grade < C.mastery.master then continue end
            local chance = math.min(75, caster.power // 2 + (if grade == C.mastery.grandmaster then 30 else 10))
            for _, stack in ipairs(battle:stacks(side)) do
                if not stack.alive or stack:effect(ward.id) <= 0
                    or stack:effectRank(ward.id) ~= C.mastery.expert then continue end
                for _, id in ipairs(ward.harmful) do
                    if stack:effect(id) <= 0 or G.roll(0, 99) >= chance then continue end
                    -- It lasts for this round alone.
                    local held = stack:effectRank(id)
                    if stack:effect(id) > 1 and stack:dispel(id) then stack:affect(id, 1, held) end
                    cue(battle, nil, {sound = "CURE.wav"})
                end
            end
        end
    end
end

local function burning(battle: W.Battle)
    local fire, burned = Field.fire:get(battle), {} :: {number}
    Field.fire:set(battle, 0)
    if battle.quick then return end
    every(battle, function(stack)
        if not stack.alive or stack.creature == unit.arrowTower or stack:effect(spell.spontaneousCombustion) <= 0 then return end
        local damage = A.amount(fire + mark.burn:get(stack))
        if damage == 0 then return end
        table.insert(burned, stack.id)
        ui:log(T.advanced_classes.magic.burningDamage({damage = damage}))
        -- Nothing is left of a stack that burns to death.
        if damage >= stack.life then stack:fade() end
        stack:lose(math.min(damage, stack.life), C.effect.none)
    end)
    if #burned == 0 then return end
    ui:sound("Fireblst.wav")
    battle:show(C.effect.deathRipple, burned)
end

local once = {spell.muckAndMire, spell.tailWind, spell.bless, spell.toughSkin, spell.bloodLust, spell.deathRipple, spell.sacredBreath}
local function round(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    for side = 0, 1 do
        kept.cheer:set(side, 0)
        kept.gloom:set(side, 0)
    end
    if not battle.quick then
        if battle.round > 1 then settle(battle) end
        spread:set(C.side.attacker, 0)
        for side = 0, 1 do
            for _, id in ipairs(once) do Field.inRound[id]:set(side, 0) end
        end
    end
    if battle.round == 1 then return end
    for hex = 0, Hex.cells - 1 do
        if walls[hex]:on(battle) and battle:wall(hex) ~= hex then walls[hex]:set(battle, 0) end
    end
    cleanse(battle)
    burning(battle)
    if not battle.quick then entrench(battle) end
end

local function begin(e: E.BattleSetup, _: E.BattleSetupResult)
    Field.begin(fields)
    for _, wall in ipairs(walls) do
        if wall:on(e.battle) then wall:set(e.battle, 0) end
    end
    Field.fire:set(e.battle, 0)
end

local function morale(e: E.StackNumber, r: E.StackNumberResult)
    local stack = e.stack
    local change = if stack:is(trait.alive) then kept.cheer:get(stack.side) - kept.gloom:get(stack.side) else 0
    if change == 0 then return end
    local brave = r.value >= 1 and (stack:is(trait.cheerful) or stack.creature == unit.minotaur or stack.creature == unit.minotaurKing)
    r.value += change
    if brave then r.value = math.max(1, r.value) end
end

-- A Master's first Shield also holds off a spell.
local function shelter(e: E.Damaging, r: E.DamagingResult)
    local battle, target = e.battle, e.target
    local side = target.side
    if battle.quick or r.amount <= 0 or Field.current(battle) ~= "hero" or target:effect(spell.shield) == 0
        or not Field.inBattle[spell.shield]:on(1 - Field.commander:get(battle)) or target:is(trait.summoned)
        or mark.wardedSpell:on(target) then return end
    local caster = Field.team(battle, side)
    local grade = rank(caster, skill.schoolOfEarthMagic)
    if not caster or grade < C.mastery.master then return end
    local points = if grade == C.mastery.grandmaster then caster.power * 15 + 150 else caster.power * 10 + 100
    if caster.leader.worn[C.item.dragonScaleShield] then points *= 2 end
    local taken = math.min(r.amount, points)
    if taken <= 0 then return end
    mark.wardedSpell:set(target, 1)
    r.amount -= taken
    cue(battle, nil, {text = T.advanced_classes.magic.spellWard({damage = taken}), sound = "CRUSDFND.wav"})
end

-- A Berserk of a Master takes in fewer hexes and more rage.
local function reach(e: E.SpellNumber, r: E.SpellNumberResult)
    if assert(e.spell).id == spell.berserk then r.value = if e.rank == C.mastery.expert then 1 else 0 end
end

return table.freeze({
    begin = begin, order = order, took = took, left = left, resolve = resolve, called = called, turn = turn,
    round = round, morale = morale, shelter = shelter, reach = reach,
})
