--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Hex = require("../api/hex")
local State = require("../api/state")
local Spells = require("../heroes/hero_spells")

-- Tactics adds speed. The definition switches the phase before a battle off.
local function formation(e: E.HeroNumber, r: E.HeroNumberResult)
    local rank = if e.hero then e.hero:skill(C.skill.battleTactics) else 0
    if rank > 0 then r.value += G.measure("power", 0, {rank = rank, high = 3}) end
end

local function shortcut(e: E.Engaging, r: E.EngagingResult)
    if e.attacker and e.empty then r.decided = true end
end

local muted = State.player("messages.combat")
local function quick(e: E.Engaging, r: E.EngagingResult)
    local player = if e.attackingPlayer and e.attackingPlayer.human then e.attackingPlayer else e.defendingPlayer
    if e.people == 0 or r.decided or not player or muted:on(player) then return end
    r.quick = if player:ask(T.battle_choice.quickCombat()) then "yes" else "no"
end

local function fortification(e: E.HeroNumber, r: E.HeroNumberResult)
    if e.hero then r.value = G.measure("power", r.value, {rank = e.hero:skill(C.skill.siegeBallistics)}) end
end

-- The rings and the vial count as ranks. The Elixir stands for five.
local function health(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero, creature = e.hero, W.game:creature(e.id)
    if not hero then return end
    local rank = (if hero:wears(C.item.ringOfVitality) then 1 else 0) + (if hero:wears(C.item.ringOfLife) then 1 else 0)
        + (if hero:wears(C.item.vialOfLifeblood) then 2 else 0)
    if hero:wears(C.item.elixirOfLife) then rank = 5 end
    r.value = if creature and creature.living and rank > 0
        then e.base * G.measure("health", 0, {rank = rank, high = 100}) // 100 else 0
end

-- A specialist counts one rank higher.
local function firstAid(hero: W.Hero): C.Mastery
    local rank = hero:skill(C.skill.firstAid)
    return if rank > 0 and hero.specialty == C.specialty.secondarySkill
        and hero.specialtySubject == C.skill.firstAid then rank + 1 else rank
end

local function medicine(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero, creature = e.hero, W.game:creature(e.id)
    local rank = if hero then firstAid(hero) else 0
    if rank > 0 and creature and creature.living then
        r.value += G.measure("health", 0, {rank = rank, high = 100})
    end
end

local function healing(e: E.HeroNumber, r: E.HeroNumberResult)
    if not e.hero then return end
    local bonus = G.measure("power", 0, {rank = firstAid(e.hero), high = 10000})
    r.value = math.min(1000000, (bonus + (if e.what == "tentLow" then 1 else 25)) * e.amount)
end

local healingSpells = table.freeze({C.spell.cure, C.spell.resurrection, C.spell.animateDead})
local function healer(hero: W.Hero): boolean
    return hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == C.skill.firstAid
end

local function tents(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = e.hero
    local rank = if hero then hero:skill(C.skill.firstAid) else 0
    if not hero or rank == 0 then return end
    r.value += G.measure("growth", if healer(hero) then 2 else 1, {
        rank = rank, level = if G.enabled("machine_stock") then 0 else hero.level, high = 1000 - r.value,
    })
end

-- A specialist casts healing spells in a battle and never loses the tent.
local keepsTent = State.hero("hospital.tent") :: State.Saved<W.Hero, C.Flag>
local function lessons(e: E.HeroFights, _r: E.HeroFightsResult)
    local hero = e.hero
    if hero.guest or not healer(hero) then return end
    for i = 1, math.clamp(hero:skill(C.skill.firstAid), 1, #healingSpells) do hero:lend(healingSpells[i]) end
    keepsTent:set(hero, if hero:wears(C.item.firstAidTent) then 1 else 0)
end

local function packing(e: E.HeroFought, _r: E.HeroFoughtResult)
    local hero = e.hero
    if keepsTent:get(hero) == 0 then return end
    keepsTent:set(hero, 0)
    if hero.owner and not hero:wears(C.item.firstAidTent) then hero:equip(C.item.firstAidTent) end
end

-- The tents cast Cure on whom they are about to heal.
local function cure(e: E.Ordering, _r: E.OrderingResult)
    local tent, target = e.stack, e.target
    local hero = if tent then tent.owner else nil
    local rank = if hero then math.min(hero:skill(C.skill.firstAid), C.mastery.expert) else 0
    if tent and target and rank > 0 then tent:cast(C.spell.cure, target.hex, rank, tent.count) end
end

local function rescue(e: E.HeroFought, _r: E.HeroFoughtResult)
    local hero, army = e.hero, e.hero.army
    if not army or not hero:wears(C.item.firstAidTent) then return end
    local rank = hero:skill(C.skill.firstAid)
    if hero:wears(C.item.ammoCart) then rank += 1 end
    local budget = G.measure("power", G.roll(1, 50), {rank = rank, level = hero.level})
    -- Each affordable group has an equal chance, including groups after empty slots.
    local tickets: {{troop: W.Troop, lost: number, health: number}} = {}
    for _, troop in ipairs(army.troops) do
        local before, creature = e.army[troop.slot - 1], W.game:creature(troop.creature)
        local lost = before.count - troop.count
        if creature and before.unit == troop.creature and lost > 0
            and creature.health > 0 and creature.health <= budget then
            table.insert(tickets, {troop = troop, lost = lost, health = creature.health})
        end
    end
    if #tickets == 0 then return end
    local saved = tickets[G.roll(0, #tickets - 1) + 1]
    local count = math.min(1000000, saved.lost, budget // saved.health)
    saved.troop.count += count
    W.ui:message(if count == 1 then T.first_aid.rescueOne({hero = hero.name})
        else T.first_aid.rescueMany({count = count, hero = hero.name}), {C.picture.monster, saved.troop.creature})
    W.ui:refresh()
end

local function ownLosses(e: E.HeroNumber, r: E.HeroNumberResult)
    r.value = e.id
end

local function raising(e: E.HeroNumber, r: E.HeroNumberResult)
    local rank = if e.hero then e.hero:skill(C.skill.necromancy) else 0
    if rank > 0 then r.value = G.measure("power", 0, {rank = rank, high = 100}) end
end

local function skeleton(creature: C.Creature): boolean
    return creature == C.creature.skeleton or creature == C.creature.skeletonWarrior
end

local function taper(e: E.HeroFought, _r: E.HeroFoughtResult)
    local army = e.hero.army
    if not army or e.hero:skill(C.skill.necromancy) == 0 then return end
    local start, finish = 0, 0
    for i = 0, #e.army - 1 do
        if skeleton(e.army[i].unit) then start += e.army[i].count end
    end
    for _, troop in ipairs(army.troops) do
        if skeleton(troop.creature) then finish += troop.count end
    end
    local excess = finish - start - G.measure("limit", math.min(start, 2147483647))
    -- Only newly raised skeletons can be removed.
    for _, troop in ipairs(army.troops) do
        if excess <= 0 then break end
        if not skeleton(troop.creature) then continue end
        local before = e.army[troop.slot - 1]
        local remove = math.min(excess, math.max(0, troop.count - (if skeleton(before.unit) then before.count else 0)))
        troop.count -= remove
        excess -= remove
    end
end

-- The guards who joined the battle beside a Santa Gremlin.
local function helpers(e: E.BattleStarted, _r: E.BattleStartedResult)
    for side = 0, 1 do
        for _, gremlin in ipairs(e.battle:stacks(side)) do
            if gremlin.creature ~= C.creature.santaGremlin or not gremlin.alive then continue end
            for _, hex in ipairs(Hex.neighbors(gremlin.hex)) do
                local guard = e.battle:at(hex)
                if not guard or guard.id == gremlin.id or guard.side ~= side or guard.slot ~= 0 or guard.health >= 75 then continue end
                guard.health = G.measure("health", guard.health, {low = 1, high = guard.health})
                guard.shots = math.min(guard.shots, 1)
            end
        end
    end
end

-- The Ice Bolt of a Santa Gremlin itself.
local function winter(e: E.Damaging, r: E.DamagingResult)
    local gremlin = e.source
    if gremlin and gremlin.creature == C.creature.santaGremlin and gremlin.alive then
        r.amount = math.min(r.amount, G.measure("power", 0) * gremlin.count)
    end
end

local wards = {
    {school = C.school.air, spell = C.spell.protectionFromAir}, {school = C.school.fire, spell = C.spell.protectionFromFire},
    {school = C.school.water, spell = C.spell.protectionFromWater}, {school = C.school.earth, spell = C.spell.protectionFromEarth},
}
local function duration(e: E.StackNumber, r: E.StackNumberResult)
    local spell = W.game:spell(e.spell)
    if not spell or not spell.hostile or not spell.enchants or r.value <= 0 or not Spells.atTroops(e.spell) then return end
    local rank: C.Mastery = -1
    for _, ward in ipairs(wards) do
        if bit32.btest(spell.schools, ward.school) and e.stack:effect(ward.spell) > 0 then
            rank = math.max(rank, e.stack:effectRank(ward.spell))
        end
    end
    if rank >= 0 then
        r.value = G.measure("duration", r.value, {rank = rank, low = 1, high = r.value})
    end
end

-- A Ballista that a hero commands does not wake a blinded target.
local asleep, sleepRank = State.stack("quiet_shots.rounds"),
    State.stack("quiet_shots.rank") :: State.Saved<W.Stack, C.Mastery>

local function aimQuietly(e: E.Attacking, _: E.AttackingResult)
    local source, target = e.source, e.target
    if source.creature ~= C.creature.ballista or not e.battle:hero(source.side) then return end
    asleep:set(target, target:effect(C.spell.blind))
    sleepRank:set(target, target:effectRank(C.spell.blind))
end

local function sleepOn(e: E.Attacked, _: E.AttackedResult)
    local target = e.target
    local rounds = asleep:get(target)
    if rounds == 0 then return end
    asleep:set(target, 0)
    if target.alive and target:effect(C.spell.blind) == 0 then
        target:affect(C.spell.blind, rounds, sleepRank:get(target), nil)
    end
end

return table.freeze({
    aimQuietly = aimQuietly, sleepOn = sleepOn,
    formation = formation, shortcut = shortcut, quick = quick, fortification = fortification,
    health = health, medicine = medicine, healing = healing, tents = tents, lessons = lessons, packing = packing, cure = cure, rescue = rescue,
    ownLosses = ownLosses, raising = raising, taper = taper, helpers = helpers,
    winter = winter, duration = duration,
})
