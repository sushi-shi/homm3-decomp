--!strict
local E = require("../api/events")
local Combat = require("../api/combat")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")

-- Tactics adds speed. The definition switches the phase before a battle off.
local function formation(e: E.HeroNumber, r: E.HeroNumberResult)
    local rank = if e.hero then e.hero:skill(C.skill.tactics) else 0
    if rank > 0 then r.value += G.measure("power", 0, {rank = rank, high = 3}) end
end

local function shortcut(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage == "route" and e.attacker >= 0 and e.armies and (not e.leftTroops or not e.rightTroops) then
        r.shortcut = true
    end
end

local function quick(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage == "route" and e.show and not e.shortcut and (e.leftHuman or e.rightHuman) then
        r.mode = "confirm"
        r.prompt = T.battle_choice.quickCombat()
    end
end

local function fortification(e: E.HeroNumber, r: E.HeroNumberResult)
    if e.hero then r.value = G.measure("power", r.value, {rank = e.hero:skill(C.skill.ballistics)}) end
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
local function firstAid(hero: W.Hero): number
    local rank = hero:skill(C.skill.firstAid)
    return if rank > 0 and hero.specialty == 0 and hero.specialtySubject == C.skill.firstAid then rank + 1 else rank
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

local healingSpells = table.freeze({37, 38, 39}) -- Cure, Resurrection, Animate Dead
local function tents(e: E.FieldHospital, r: E.FieldHospitalResult)
    if e.bank then return end
    local rank = e.skills[C.skill.firstAid]
    local specialist = e.specialty == C.skill.firstAid
    if specialist then
        r.spells = math.max(rank, 1)
        for i = 1, r.spells do r.lessons[i - 1] = healingSpells[i] end
    end
    if rank == 0 then return end
    r.tents += G.measure("growth", if specialist then 2 else 1, {
        rank = rank, level = if e.upgraded then 0 else e.level, high = 1000 - r.tents,
    })
    if e.deployed > 0 then
        r.spell = healingSpells[1]
        r.mastery = rank
        r.power = e.deployed
    end
end

local function rescue(e: E.FieldRescue, r: E.FieldRescueResult)
    local leader = e.leader
    if not leader.worn[C.item.firstAidTent] then return end
    local rank = leader.skills[C.skill.firstAid]
    if leader.worn[C.item.ammoCart] then rank += 1 end
    local budget = G.measure("power", G.roll(1, 50), {rank = rank, level = leader.level})
    -- Each affordable group has an equal chance, including groups after empty slots.
    local tickets: {number} = {}
    for i = 0, #e.losses - 1 do
        if e.losses[i] > 0 and e.health[i] > 0 and e.health[i] <= budget then
            table.insert(tickets, i)
        end
    end
    if #tickets == 0 then return end
    local slot = tickets[G.roll(0, #tickets - 1) + 1]
    r.slot = slot
    r.count = math.min(1000000, e.losses[slot], budget // e.health[slot])
    r.notice = if r.count == 1 then T.first_aid.rescueOne({hero = e.hero})
        else T.first_aid.rescueMany({count = r.count, hero = e.hero})
end

local function ownLosses(e: E.BattleResult, r: E.BattleResultResult)
    if e.stage == "casualties" then r.raiseFrom = "own" end
end

local function raising(e: E.HeroNumber, r: E.HeroNumberResult)
    local rank = if e.hero then e.hero:skill(C.skill.necromancy) else 0
    if rank > 0 then r.value = G.measure("power", 0, {rank = rank, high = 100}) end
end

local function taper(e: E.SkeletonGain, r: E.SkeletonGainResult)
    local start, finish = 0, 0
    for i = 0, #e.start - 1 do
        start += e.start[i]
        finish += e.finish[i]
    end
    local allowance = G.measure("limit", math.min(start, 2147483647))
    local excess = finish - start - allowance
    -- Only newly raised skeletons can be removed.
    for i = 0, #e.start - 1 do
        if excess <= 0 then break end
        local remove = math.min(excess, math.max(0, e.finish[i] - e.start[i]))
        r.remove[i] = remove
        excess -= remove
    end
end

local function helpers(e: E.Retinue, r: E.RetinueResult)
    if e.leader ~= C.creature.santaGremlin or e.originalSlot ~= -1 or e.hp <= 0 or e.hp >= 75 then return end
    r.hp = G.measure("health", e.hp, {low = 1, high = e.hp})
    r.shots = math.min(e.shots, 1)
end

local function snow(hit: E.DamageContext, damage: number): number
    local group = hit.impact.source.stack
    if hit.step == "magic" and hit.spell == C.spell.iceBolt and hit.selection == -1 and damage > 0
        and group.unit == C.creature.santaGremlin and group.count > 0 then
        return math.min(damage, G.measure("power", 0) * group.count)
    end
    return damage
end

local winter = Combat.damage(snow)

local function duration(e: E.ElementalWard, r: E.ElementalWardResult)
    if not e.harmful or not e.enchantment or e.rounds <= 0 or e.spell <= 14 or e.spell >= 66 then return end
    local rank = -1
    for school = 0, #e.wards - 1 do
        if bit32.btest(e.school, bit32.lshift(1, school)) then
            rank = math.max(rank, e.wards[school])
        end
    end
    if rank >= 0 then
        r.rounds = G.measure("duration", e.rounds, {rank = rank, low = 1, high = e.rounds})
    end
end

return table.freeze({
    formation = formation, shortcut = shortcut, quick = quick, fortification = fortification,
    health = health, medicine = medicine, healing = healing, tents = tents, rescue = rescue,
    ownLosses = ownLosses, raising = raising, taper = taper, helpers = helpers,
    winter = winter.apply, estimate = winter.estimate, duration = duration,
})
