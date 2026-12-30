--!strict
-- What the hermits, pools and altars of the Adventure Cave give a hero in battle.
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")
local journal = require("./cave_journal")
local words = require("../api/text").adventure_cave

local spell, trait = C.spell, C.trait
-- What the altars give, a bit for each.
export type Favor = number
local favor = table.freeze({venom = 1, fork = 2, vitality = 4, growth = 8})

-- The second spell of the first round has been given away.
local recast = State.side("adventure_cave.recast") :: State.Saved<C.Side, C.Flag>

local function begin(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle, round = e.battle, e.battle.round
    if round == 1 then
        recast:mark(C.side.attacker, false)
        recast:mark(C.side.defender, false)
    end
    if round > 21 then return end
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        if not hero then continue end
        local altars = journal.active(hero, journal.altars)
        local pools = if round == 1 then journal.active(hero, journal.pools) else C.saved.none
        local grown = round > 1 and bit32.btest(altars, favor.growth)
        local vital = round == 1 and bit32.btest(altars, favor.vitality)
        if pools == C.saved.none and not grown and not vital then continue end
        for _, stack in ipairs(battle:stacks(side)) do
            if not stack.alive or stack:is(trait.catapult) then continue end
            for i, blessing in ipairs(journal.spells) do
                if bit32.extract(pools, i - 1) ~= 0 then stack:affect(blessing, 255, C.mastery.expert) end
            end
            if vital and stack.tier == 1 and stack.health <= 1000000 then stack.health *= 2 end
            if grown then
                stack.attack += 2
                stack.defense += 2
                stack.speed += 2
            end
        end
    end
end

-- A master of Magic casts a second spell in the first round.
local function ordered(e: E.Ordered, _: E.OrderedResult)
    local battle = e.battle
    if e.order ~= "spell" or battle.round ~= 1 then return end
    local side = battle.control
    if recast:get(side) == C.flag.no and journal.mastered(battle:hero(side), journal.discipline.magic) then
        recast:mark(side, true)
        battle:recast(side)
    end
end

local function aiming(e: E.Aiming, _: E.AimingResult)
    local battle = e.battle
    if battle.placement then return end
    local side, target = battle.control, e.target
    local hero = battle:hero(side)
    if not hero then return end
    local altars = journal.active(hero, journal.altars)
    if e.order == "spell" and e.spell == spell.magicBolt and bit32.btest(altars, favor.fork) then
        for _, other in ipairs(battle:stacks(1 - side)) do
            if other.alive and not (target and target.id == other.id) then
                battle:castAsHero(side, spell.magicBolt, other.hex)
            end
        end
    elseif (e.order == "melee" or e.order == "shoot") and target and target:is(trait.alive)
        and bit32.btest(altars, favor.venom) then
        target:affect(spell.poison, 3, C.mastery.basic)
    end
end

-- A master of Voodoo takes flight and shooting from whom the troops strike
-- on their turn. The troops of a master of Combat never tire of answering.
local function attacked(e: E.Attacked, _: E.AttackedResult)
    local battle, source, target = e.battle, e.source, e.target
    if e.ranged or not target.alive then return end
    local actor = battle.active
    if not actor or actor.id ~= source.id then return end
    if journal.mastered(battle:hero(source.side), journal.discipline.voodoo)
        and (target:is(trait.flyingArmy) or target:is(trait.shootingArmy)) then
        target:mark(trait.flyingArmy, false)
        target:mark(trait.shootingArmy, false)
        if not battle.quick then
            W.ui:log(words.voodoo({target = target.name}))
            W.ui:sound("SACRIF1.wav")
            target:show(C.effect.sacrificeSlay)
        end
    end
    if target.replies < 5000 and not target:is(trait.catapult) and target.creature ~= C.creature.notUsed2
        and journal.mastered(battle:hero(target.side), journal.discipline.combat) then
        target.replies += 1
    end
end

return table.freeze({begin = begin, ordered = ordered, aiming = aiming, attacked = attacked})
