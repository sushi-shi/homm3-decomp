--!strict
-- What a specialty does in battle: more or less mana, wings for low tiers,
-- an opening spell, and a signature spell that is cast for free now and then.
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local Spells = require("./hero_spells")
local spell = Spells.id
local unit, skill = C.creature, C.skill

export type Bonus = {kind: "commander", mask: number}
    | {kind: "opening", spell: C.Spell, hostile: boolean}
    | {kind: "mana", amount: number}
    | {kind: "drain", amount: number}
    | {kind: "flight"}

-- The talents of a Commander that a specialty teaches, by their bits in
-- `Commanders.talent`: shooting, stare and flight. That module requires this
-- one, so the bits are numbers here.
local gifts = table.freeze({shoot = 2 ^ 4, stare = 2 ^ 12, fly = 2 ^ 14})

-- The battle and the hero sheet use the same bonus of a specialty.
local function benefit(kind: C.Specialty, subject: number, level: number): Bonus?
    if kind == C.specialty.creature and subject == unit.ballista then
        return {kind = "commander", mask = gifts.shoot}
    end
    if kind ~= C.specialty.secondarySkill then return nil end
    if subject == skill.navigation then
        return {kind = "commander", mask = gifts.fly}
    elseif subject == skill.intelligence then
        return {kind = "commander", mask = gifts.stare}
    elseif subject == skill.mysticism or subject == skill.magicResistance then
        local amount = G.measure("reward", 0, {level = level, high = 1000})
        if subject == skill.mysticism then return {kind = "mana", amount = amount} end
        return {kind = "drain", amount = amount}
    elseif subject == skill.eagleEye then
        return {kind = "flight"}
    elseif subject == skill.archery then
        return {kind = "opening", spell = spell.precision, hostile = false}
    elseif subject == skill.firstAid then
        return {kind = "opening", spell = spell.toughSkin, hostile = false}
    elseif subject == skill.sorcery then
        return {kind = "opening", spell = spell.misfortune, hostile = true}
    elseif subject == skill.schoolOfFireMagic then
        return {kind = "opening", spell = spell.curse, hostile = true}
    end
    return nil
end

-- Sacrifice and Teleport ask for a second choice, and those from Remove
-- Obstacle on have no enemy or friend to work on.
local function needsAim(id: C.Spell): boolean
    return id == spell.sacrifice or id == spell.teleport or id >= spell.removeObstacle
end

-- Walls, resurrection and area spells can lack a single safe target.
-- Each has a paired effect for automatic casts.
local function signature(id: C.Spell): C.Spell
    if id == spell.fireWall then return spell.shield end
    if id == spell.spontaneousCombustion or id == spell.fireblast then return spell.fireShield end
    if id == spell.precision then return spell.airShield end
    if id == spell.resurrection or id == spell.animateDead then return spell.muckAndMire end
    if id == spell.deathRipple then return spell.magicBolt end
    if not Spells.combat(id) then return spell.none end
    local one = W.game:spell(id)
    if not one then return spell.none end
    if one.damaging and (one.level > 2 or one.area) then return spell.magicBolt end
    if one.area or needsAim(id) then
        return spell.muckAndMire
    end
    return id
end

-- The first chance is one in this many turns of the hero's stacks.
local function interval(subject: C.Spell, id: C.Spell): number
    local one = assert(W.game:spell(id))
    local turns = 5 * one.level
    if id == spell.magicBolt then
        turns = if subject == id then 9 else 14
    elseif one.damaging then
        turns += 3
    elseif one.level > 1 then
        turns -= one.level
    end
    return 2 * math.clamp(turns, 7, 25)
end

-- For the battle under way: the next chance is one in so many, the mana
-- before the battle and how much the specialties changed it.
local remaining = State.hero("specialization.next")
local before = State.hero("specialization.mana")
local change = State.hero("specialization.change")

local function cast(battle: W.Battle, side: C.Side, bonus: {read spell: C.Spell, read hostile: boolean})
    if not battle:allows(side, bonus.spell) then return end
    for _, stack in ipairs(battle:stacks(if bonus.hostile then Combat.enemy(side) else side)) do
        if stack.alive and stack:accepts(bonus.spell, side) then stack:affect(bonus.spell, 5, C.mastery.expert) end
    end
end

local function open(e: E.BattleStarted, _: E.BattleStartedResult)
    local battle, delta: {[C.Side]: number} = e.battle, {[0] = 0, 0}
    for side: C.Side = 0, 1 do
        local hero = battle:hero(side)
        if not hero then continue end
        remaining:set(hero, 0)
        change:set(hero, 0)
        local bonus = benefit(hero.specialty, hero.specialtySubject, math.max(1, hero.level))
        if bonus and bonus.kind == "mana" then
            delta[side] += bonus.amount
        elseif bonus and bonus.kind == "drain" then
            delta[Combat.enemy(side)] -= bonus.amount
        elseif bonus and bonus.kind == "flight" then
            for _, stack in ipairs(battle:stacks(side)) do
                if stack.alive and stack.pace > 0 and stack.tier <= 2 then stack:mark(C.trait.flyingArmy, true) end
            end
        elseif bonus and bonus.kind == "opening" and battle.magic then
            cast(battle, side, bonus)
        end
        if hero.specialty == C.specialty.spell and battle.magic then
            local id = signature(hero.specialtySubject)
            local one = if id >= 0 then W.game:spell(id) else nil
            if one and not one.banned then remaining:set(hero, interval(hero.specialtySubject, id)) end
        end
    end
    for side: C.Side = 0, 1 do
        local hero = battle:hero(side)
        if not hero or delta[side] == 0 then continue end
        local mana = hero.mana
        hero.mana = math.clamp(mana + delta[side], 0, 32767)
        before:set(hero, mana)
        change:set(hero, hero.mana - mana)
    end
end

-- Only a turn with a legal target counts. Every miss improves the odds. A
-- cast starts the interval over and picks one of the targets at random.
local function turn(e: E.StackTurn, _: E.StackTurnResult)
    local battle, side = e.battle, e.stack.side
    local hero = battle:hero(side)
    if e.stack.control ~= side or not hero then return end
    local left = remaining:get(hero)
    if left <= 0 or not battle.magic or not hero.book then return end
    local id = signature(hero.specialtySubject)
    local one = if id >= 0 then W.game:spell(id) else nil
    if not one or not battle:allows(side, id) then return end
    local enemy = one.damaging or one.hostile
    local targets: {W.Stack} = {}
    for _, stack in ipairs(battle:targets(side, id)) do
        if (stack.side ~= side) == enemy and not (enemy and stack.disabled) then table.insert(targets, stack) end
    end
    if #targets == 0 then return end
    if left > 1 and G.roll(1, left) > 1 then
        remaining:set(hero, left - 1)
        return
    end
    remaining:set(hero, interval(hero.specialtySubject, id))
    local target = if #targets == 1 then targets[1] else targets[G.roll(1, #targets)]
    battle:castAsHero(side, id, target.hex)
end

-- What was gained goes first. What was lost comes back.
local function close(e: E.BattleEnded, _: E.BattleEndedResult)
    for side = 0, 1 do
        local hero = e.battle:hero(side)
        if not hero then continue end
        local gain, start, mana = change:get(hero), before:get(hero), hero.mana
        if gain < 0 then
            hero.mana = math.min(32767, mana - gain)
        elseif gain > 0 and mana > start then
            hero.mana = math.max(start, mana - gain)
        end
        remaining:set(hero, 0)
        change:set(hero, 0)
        before:set(hero, 0)
    end
end

local function nextCast(hero: W.Hero): number
    return remaining:get(hero)
end

return table.freeze({
    gifts = gifts, benefit = benefit, spell = signature, interval = interval, nextCast = nextCast,
    open = open, turn = turn, close = close,
})
