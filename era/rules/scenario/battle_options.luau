--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

local function formation(e: E.FieldTactics, r: E.FieldTacticsResult)
    r.replace = true
    local rank = e.ranks[C.skill.tactics]
    if rank > 0 then r.speed = G.measure("power", 0, {rank = rank, high = 3}) end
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

local function fortification(e: E.FortificationDamage, r: E.FortificationDamageResult)
    r.damage = G.measure("power", r.damage, {rank = e.ballistics})
end

local function health(e: E.Health, r: E.HealthResult)
    local rank = (if e.vitality then 1 else 0) + (if e.life then 1 else 0) + (if e.lifeblood then 2 else 0)
    if e.elixir then rank = 5 end
    r.extra = 0
    r.percent = if e.living and rank > 0 then G.measure("health", 0, {rank = rank, high = 100}) else 0
end

local function effectiveRank(rank: number, specialist: boolean): number
    return if rank > 0 and specialist then rank + 1 else rank
end

local function medicine(e: E.Health, r: E.HealthResult)
    if e.living and e.firstAid > 0 then
        local rank = effectiveRank(e.firstAid, e.specialist)
        r.medicine = math.min(1000, r.medicine + G.measure("health", 0, {rank = rank, high = 100}))
    end
end

local function healing(e: E.FirstAid, r: E.FirstAidResult)
    if not e.led then return end
    local bonus = G.measure("power", 0, {rank = effectiveRank(e.mastery, e.specialist), high = 10000})
    local count = math.max(0, e.tents)
    r.minHeal = math.min(1000000, (bonus + 1) * count)
    r.maxHeal = math.min(1000000, (bonus + 25) * count)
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

local function raising(e: E.Necromancy, r: E.NecromancyResult)
    if e.mastery > 0 then
        r.percent = G.measure("power", 0, {rank = e.mastery, high = 100})
    end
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
    local iceBolt = 16
    if hit.step == "magic" and hit.spell == iceBolt and hit.selection == -1 and damage > 0
        and group.unit == C.creature.santaGremlin and group.count > 0 then
        return math.min(damage, G.measure("power", 0) * group.count)
    end
    return damage
end

local function winter(e: E.BattleDamage, r: E.BattleDamageResult)
    r.damage = snow(e.hit, r.damage)
end

local function estimate(e: E.BattleEstimate, r: E.BattleEstimateResult)
    r.damage = snow(e.hit, r.damage)
end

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
    winter = winter, estimate = estimate, duration = duration,
})
