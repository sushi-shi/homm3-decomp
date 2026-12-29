--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local State = require("../api/state")
local Rates = require("./drill_rates")
local game = W.game
local c = C.creature
local trainingBanner = 5

-- The experience of a stack, how many Warlord's Banners it carries and the
-- order of those banners from 1, 0 without one. An upgrade costs a quarter
-- of the experience.
local experience = State.troop("ranks.experience", "average", {upgrade = 75})
local banners = State.troop("ranks.banners", "total", {limit = 4})
local banner = State.troop("ranks.banner", "first")

local function rates(_: E.TrainingRates, r: E.TrainingRatesResult)
    local now = Rates.current()
    r.rates.army, r.rates.garrison, r.rates.base, r.rates.human = now.army, now.garrison, now.base, now.human
end

-- Some imported stacks have the high bit set in their unsigned XP word.
local function points(experience: number): number
    return if experience < 0 then experience + 4294967296 else experience
end

local function position(profile: E.StackProfileResult, xp: number): number
    if xp == profile.steps[11] then return 11 end
    local rank = 0
    while rank < 10 and xp >= profile.steps[rank + 1] do rank += 1 end
    return rank
end

local function advanced(unit: number): boolean
    return (unit >= c.azureDragon and unit <= c.rustDragon)
        or (unit >= c.supremeArchangel and unit <= c.sacredPhoenix)
        or (unit >= c.emissaryOfWar and unit <= c.emissaryOfLore)
        or unit == c.dracolich
end

local function tierOf(level: number): number
    return if level >= 0 and level < 7 then level + 1 else 7
end

local steps = table.freeze({0, 1000, 2000, 3200, 4600, 6200, 8000, 10000, 12200, 14700, 17500})
local reserve = table.freeze({12250, 21000, 26250, 28000, 26250, 21000, 12250, 14700})
local portion = table.freeze({50, 45, 40, 35, 30, 25, 20, 20})

-- What a creature needs and can gain: the limit for rank ten, the most it
-- can hold, the most from one lesson and its percentage of a lesson. `level`
-- counts from zero. A Metamorph keeps its original limits in every form. The
-- extra reserve at rank ten absorbs recruits without granting new abilities.
type Schedule = {read limit: number, read most: number, read single: number, read share: number}

local function schedule(creature: number, level: number, originalLevel: number?): Schedule
    local current = if advanced(creature) then 8 else tierOf(level)
    local tier = if originalLevel then tierOf(originalLevel) else current
    local limit = if tier == 8 then 147000 else tier * steps[11]
    local share = 100
    if creature == c.skeleton or creature == c.skeletonWarrior then
        share = 50
    elseif current >= 7 and G.enabled("elite_training") then
        share = G.measure("reward", 100, {of = "elite_training", rank = current, high = 100})
    end
    return {limit = limit, most = limit + reserve[tier], single = limit * portion[tier] // 100, share = share}
end

local function profile(e: E.StackProfile, r: E.StackProfileResult)
    local plan = schedule(e.creature, e.level, if e.original >= 0 and e.originalLevel >= 0 then e.originalLevel else nil)
    for i, threshold in ipairs(steps) do
        r.steps[i - 1] = threshold * plan.limit // steps[11]
    end
    r.steps[11] = plan.most
    r.rank = position(r, points(e.experience))
    r.single = plan.single
    r.share = plan.share
end

-- Every stack of an army learns the same lesson, `rate` is a percentage. The
-- banner of training adds a half after the limit of one lesson.
local function teach(army: W.Army, amount: number, rate: number)
    for _, troop in ipairs(army.troops) do
        local creature = game:creature(troop.creature)
        if not creature then continue end
        local plan = schedule(creature.id, creature.tier - 1)
        local gain = math.min(plan.single, (math.modf(amount * rate * plan.share / 10000)))
        if banner:get(troop) == trainingBanner + 1 then gain += math.modf(gain / 2) end
        experience:set(troop, math.clamp(experience:get(troop) + gain, 0, plan.most))
    end
end

-- The troops of a computer player learn when the next player begins, so
-- that whatever their heroes learned on the way counts too. The saved game
-- knows whose turn it was. DaylyAIExperience of WoG, crexpo.cpp 4543.
local trained = State.game("ranks.trainedPlayer")
local before = State.hero("ranks.heroExperience")

local function finishTurn(player: W.Player)
    local rate, total = Rates.current(), 0
    for _, hero in ipairs(player.allHeroes) do
        local gain = math.max(0, (hero.experience - before:get(hero) + rate.base) * rate.army // 100)
        if gain > 0 then teach(hero.army, math.min(N.maximum, gain), 100) end
        total += gain
    end
    local lesson = math.min(N.maximum, total * rate.garrison // 100)
    if lesson <= 0 then return end
    for _, town in ipairs(player.towns) do
        if not town.garrison and town.army then teach(town.army, lesson, 100) end
    end
end

-- The troops of a person learn from everything their hero earns in a
-- battle, also when the hero has reached the last level. With Battle
-- Training they learn from their own deeds instead.
local function follow(e: E.ExperienceEarned, _: E.ExperienceEarnedResult)
    local owner = e.hero.owner
    if not e.battle or not owner or not owner.human or G.enabled("battle_training") then return end
    teach(e.hero.army, e.amount, Rates.current().human)
end

-- A stack that falls leaves its banners to its hero before anything else
-- can take its place. One that was only raised for this battle falls too.
local function fallen(e: E.BattleEnded, _: E.BattleEndedResult)
    for side = 0, 1 do
        for _, stack in ipairs(e.battle:stacks(side)) do
            local troop = stack.troop
            local hero = if troop then troop.hero else nil
            if not troop or not hero or (stack.alive and stack.count > stack.borrowed) then continue end
            for _ = 1, banners:get(troop) do
                if not hero:equip(C.item.warlordsBanner) then break end
            end
        end
    end
end

local function daily(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player then return end
    local last = if trained:get() > 0 then game:player(trained:get() - 1) else nil
    if last and not last.human then finishTurn(last) end
    -- Heroes in the taverns count as well. One who is hired during the turn
    -- brings no old experience into the lesson.
    if not player.human then
        for _, hero in ipairs(game.heroes) do before:set(hero, hero.experience) end
    end
    trained:set(player.color + 1)
end

local function train(e: E.StackTraining, r: E.StackTrainingResult)
    local p, amount = e.profile, e.value
    local limit = p.steps[11]
    local xp = points(e.experience)
    if e.mode == "share" then
        -- Mixed formations copy the leader's progress, even beyond the
        -- receiving creature's reserve. Preserve the entire unsigned word.
        r.experience = amount
        return
    elseif e.mode == "set" then
        xp = amount
    elseif e.mode == "add" then
        xp += amount
    elseif e.mode == "rank" or e.mode == "offset" or e.mode == "guard" then
        local rank = math.clamp(amount + (if e.mode == "offset" then p.rank else 0), 0, 11)
        r.changedRank = rank ~= p.rank
        xp = p.steps[rank]
    elseif e.mode == "shift" then
        -- Keep the progress earned within the old rank up to the new rank's end.
        local old = math.min(p.rank, 10)
        local rank = old + amount
        if rank < 0 then
            xp = 0
        elseif rank > 10 then
            xp = limit
        else
            local ceiling = if rank == 10 then limit else p.steps[rank + 1] - 1
            xp = math.min(ceiling, p.steps[rank] + xp - p.steps[old])
        end
    elseif e.mode == "grant" then
        xp += math.max(0, amount)
    elseif e.mode == "settle" then
        -- Recruits joined after the battle. Include the remainder left
        -- by their first division so the full stack rounds only once.
        if e.count > e.survivors then
            local _, rest = N.divideProduct(e.survivors, points(e.initial), e.count, 0)
            amount = N.divideProduct(e.survivors, amount, e.count, rest)
        end
        if amount <= 0 then return end
        xp += amount
    end
    r.experience = math.clamp(xp, 0, limit)
end

local function lesson(e: E.BattleAction, r: E.BattleActionResult)
    if e.stage == "measure" and e.training and not e.battle.placement
        and e.actor.generation ~= 0 and e.actor.life == "alive" then
        r.measure = e.order == "melee" or e.order == "shoot" or e.order == "cast"
    end
end

local function award(e: E.BattleExperience, r: E.BattleExperienceResult)
    if e.stage == "loss" then
        if e.victim >= 0 and e.killed > 0 then r.value = math.max(0, e.fight[e.victim]) end
        return
    end
    if e.troops < 1 then return end
    local p = e.profile
    local threshold = e.fight[c.bloodDragon]
    local tier = if threshold > 0 and e.fight[e.creature] >= threshold then 8 else tierOf(e.level)
    local percent = if e.human then e.rates.human elseif e.garrison then e.rates.garrison else e.rates.army
    local rate = G.measure("reward", percent * p.share, {of = "battle_training", rank = tier, high = 100000000})
    -- The host supplies the quotient and remainder of fight value per
    -- survivor. Apply tier and banner fractions before rounding the gain.
    local factor = (if e.banner == trainingBanner then 3 else 2) * rate
    local remainder = N.divideProduct(e.defeated, factor, e.troops, 0)
    local gain = (e.defeatedShares * factor + remainder) // (20000 * tier)
    r.experience = math.clamp(e.experience + gain, 0, p.steps[11])
    r.rank = position(p, r.experience)
    r.promoted = math.min(10, r.rank) > math.min(10, p.rank)
    if r.promoted then r.notice = T.stack_experience.promoted() end
end

local function settlement(e: E.BattleReward, r: E.BattleRewardResult)
    if e.stage == "final" and e.training then
        r.ranks = if e.surrendered then "both" else "survivors"
    end
end

return table.freeze({
    experience = experience,
    banners = banners,
    banner = banner,
    rates = rates,
    daily = daily,
    follow = follow,
    fallen = fallen,
    points = points,
    tierOf = tierOf,
    profile = profile,
    train = train,
    lesson = lesson,
    award = award,
    settlement = settlement,
})
