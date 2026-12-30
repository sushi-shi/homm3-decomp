--!strict
-- What the achievements of the two heroes do in a battle, and the battles
-- that count for them.
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local Merits = require("./merits")
local Origins = require("../heroes/hero_origins")

local trait, spell, effect = C.trait, C.spell, C.effect

-- The wandering band that a hero is about to fight: its creature, counted
-- from 1, and its size.
local prey = State.hero("achievements.prey") :: State.Saved<W.Hero, C.Saved>
local herd = State.hero("achievements.herd")
-- The round in which the Catapult has fired twice.
local volley = State.battle("achievements.volley")

-- Three factions each have their enemy: the good, the evil and the neutral.
local function enemy(unit: C.Creature): Merits.Kind?
    local creature = W.game:creature(unit)
    local faction: C.Faction = if creature then creature.faction else C.faction.neutral
    if faction < 0 or faction > C.faction.last then return nil end
    local side = Origins.alignment(faction)
    return if side == "good" then "punisher" elseif side == "evil" then "inquisitor" else "ruffian"
end

local function begin(e: E.BattleStarted, _: E.BattleStartedResult)
    local battle = e.battle
    local shown, place = not battle.quick, battle.place
    volley:set(battle, 0)

    -- Living dragons fear a hero who has emptied Dragon Utopias.
    local dragons: {number} = {}
    for side = 0, 1 do
        local fear = Merits.effect(battle:hero(Combat.enemy(side)), "dragonbane")
        if fear == 0 then continue end
        for _, stack in ipairs(battle:stacks(side)) do
            if not stack.alive or not stack:is(trait.dragon) or not stack:is(trait.alive) then continue end
            stack.speed = math.max(1, stack.speed - fear)
            stack.defense = math.max(0, stack.defense - fear)
            table.insert(dragons, stack.id)
        end
    end
    if #dragons > 0 and shown then
        W.ui:sound("WEAKNESS.82M")
        battle:show(effect.muckAndMire, dragons)
        W.ui:log(Merits.notice("dragonbane"))
    end

    -- A wandering band rages against the enemy of its kind.
    local kind = if place and place.site == C.object.monster then enemy(place.variant) else nil
    local rage = if kind then Merits.effect(battle:hero(C.side.attacker), kind) else 0
    if kind and rage > 0 then
        local furious: {number} = {}
        for _, stack in ipairs(if battle:human(C.side.attacker) then battle:stacks(C.side.defender) else {}) do
            if not stack.alive then continue end
            stack.attack += rage
            stack.defense = math.max(0, stack.defense - rage)
            table.insert(furious, stack.id)
        end
        if shown then
            W.ui:sound("FRENZY.82M")
            battle:show(effect.slayer, furious)
            W.ui:log(Merits.notice(kind))
        end
    end

    -- A raider's troops are faster in creature banks, except in the four camps
    -- of Emissaries.
    if place and place.site == C.object.creatureBank
        and (place.variant < C.bank.martialSpirit or place.variant > C.bank.legends) then
        local haste = Merits.effect(battle:hero(C.side.attacker), "raider")
        for _, stack in ipairs(if haste > 0 then battle:stacks(C.side.attacker) else {}) do
            if stack.alive then stack.speed += haste end
        end
    end
end

-- Each side rolls against the other hero's Witcher rank.
local function curse(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    for side = 0, 1 do
        if not Merits.strikes(battle:hero(Combat.enemy(side)), "witcher") then continue end
        local able: {W.Stack} = {}
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.alive then table.insert(able, stack) end
        end
        local target = able[G.roll(1, math.max(1, #able))]
        if not target then continue end
        target:affect(spell.disease, 3, C.mastery.expert)
        if not battle.quick then
            W.ui:log(Merits.notice("witcher"))
            W.ui:sound("Disease.wav")
            target:show(effect.disease)
        end
    end
end

-- An invader's Catapult can fire twice, once in a round.
local function reload(e: E.Ordered, _: E.OrderedResult)
    local battle, stack = e.battle, e.stack
    if e.order ~= "wall" or not stack or stack.side ~= C.side.attacker
        or volley:get(battle) == battle.round then return end
    if not Merits.strikes(battle:hero(C.side.attacker), "invader") then return end
    volley:set(battle, battle.round)
    stack:mark(trait.done, false)
    W.ui:log(Merits.notice("invader"))
end

-- A tower's shaft poisons whoever breathes.
local function poison(e: E.TowerShot, _: E.TowerShotResult)
    local battle, target = e.battle, e.target
    if target:is(trait.catapult) or not Merits.strikes(battle:hero(C.side.defender), "defender") then return end
    W.ui:log(Merits.notice("defender"))
    target:affect(spell.poison, target:effect(spell.poison) + 1, C.mastery.none)
    if not battle.quick then
        W.ui:sound("POISON.wav")
        target:show(effect.poison)
    end
end

-- Living troops can falter before a slayer. They go where they were sent
-- and strike nobody.
local function falter(e: E.Aiming, r: E.AimingResult)
    local battle, stack = e.battle, e.stack
    if (e.order ~= "melee" and e.order ~= "shoot") or not stack or battle.placement then return end
    local hero, rival = battle:hero(stack.control), battle:hero(Combat.enemy(stack.control))
    local creature = W.game:creature(stack.creature)
    local dragon = W.game:creature(C.creature.bloodDragon)
    if not hero or not rival or not creature or not stack:is(trait.alive) or stack:is(trait.done) then return end
    if creature.fightValue >= (if dragon then dragon.fightValue else 12000) or not Merits.strikes(rival, "slayer") then
        return
    end
    r.miss = true
    W.ui:log(Merits.notice("slayer"))
    if not battle.quick then
        W.ui:sound("FEAR.wav")
        stack:show(effect.fear)
    end
end

local function depart(e: E.HeroFights, _: E.HeroFightsResult)
    local band = e.object
    local wild = band ~= nil and band.site == C.object.monster
    prey:set(e.hero, if band and wild then band.variant + 1 else 0)
    herd:set(e.hero, if band and wild then band.amount else 0)
end

local function settle(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero, rival, place = e.hero, e.opponent, e.object
    local unit, count = prey:get(hero) - 1, herd:get(hero)
    prey:set(hero, 0)
    if not e.won then
        -- Whoever got away does not count. The victor is still there.
        if rival and not hero.owner and not e.escaped then Merits.credit(rival, "slayer", 1, e.human) end
        return
    end
    local town = if place then place.town else nil
    if town and e.side == C.side.attacker then Merits.credit(hero, "invader", 1, e.human)
    elseif town and town.fort > 0 then Merits.credit(hero, "defender", 1, e.human) end
    local kind, creature = enemy(unit), W.game:creature(unit)
    if e.side == C.side.attacker and kind and creature and count > 0 and creature.fightValue > 0 then
        Merits.credit(hero, kind, math.min(1000000000, count * creature.fightValue), e.human)
    end
end

return table.freeze({
    begin = begin, curse = curse, reload = reload, poison = poison, falter = falter,
    depart = depart, settle = settle,
})
