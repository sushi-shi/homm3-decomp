--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local State = require("../api/state")
local Rates = require("./drill_rates")
local game = W.game
local c = C.creature

-- The ranks of troops by the names that the player reads. There is none where
-- nobody has ranks.
export type Grade = number
local grade = table.freeze({
    none = -1, basic = 0, novice = 1, trained = 2, skilled = 3, proven = 4, veteran = 5, adept = 6, expert = 7, elite = 8,
    master = 9, ace = 10,
})

-- What the Warlord's Banners of a stack are good for. Under the order of
-- training troops learn half as much again.
export type Order = number
local order = table.freeze({
    none = 0, health = 1, attack = 2, defense = 3, damage = 4, speed = 5, training = 6, piercing = 7, guard = 8, response = 9,
})

-- The experience of a stack, how many Warlord's Banners it carries and the
-- order of those banners. An upgrade costs a quarter of the experience.
local experience = State.troop("ranks.experience", "average", {upgrade = 75})
local banners = State.troop("ranks.banners", "total", {limit = 4})
local banner = State.troop("ranks.banner", "first") :: State.Saved<W.Troop, Order>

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
export type Schedule = {read limit: number, read most: number, read single: number, read share: number}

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

-- The rank that experience gives a creature of a schedule.
local function rankAt(plan: Schedule, xp: number): Grade
    local rank: Grade = grade.basic
    while rank < grade.ace and xp >= steps[rank + 2] * plan.limit // steps[11] do rank += 1 end
    return rank
end

-- What a rank needs.
local function pointsFor(plan: Schedule, rank: Grade): number
    return steps[rank + 1] * plan.limit // steps[11]
end

-- Every stack of an army learns the same lesson, `rate` is a percentage. The
-- banner of training adds a half after the limit of one lesson.
local function teach(army: W.Army, amount: number, rate: number)
    for _, troop in ipairs(army.troops) do
        local creature = game:creature(troop.creature)
        if not creature then continue end
        local plan = schedule(creature.id, creature.tier - 1)
        local gain = math.min(plan.single, (math.modf(amount * rate * plan.share / 10000)))
        if banner:get(troop) == order.training then gain += math.modf(gain / 2) end
        experience:set(troop, math.clamp(experience:get(troop) + gain, 0, plan.most))
    end
end

-- The troops of a computer player learn when the next player begins, so
-- that whatever their heroes learned on the way counts too. The saved game
-- knows whose turn it was. DaylyAIExperience of WoG, crexpo.cpp 4543.
local trained = State.game("ranks.trainedPlayer") :: State.Global<C.Saved>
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
    for side = C.side.attacker, C.side.defender do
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
    local last = if trained:get() > C.saved.none then game:player(trained:get() - 1) else nil
    if last and not last.human then finishTurn(last) end
    -- Heroes in the taverns count as well. One who is hired during the turn
    -- brings no old experience into the lesson.
    if not player.human then
        for _, hero in ipairs(game.heroes) do before:set(hero, hero.experience) end
    end
    trained:set(player.color + 1)
end

return table.freeze({
    grade = grade,
    order = order,
    experience = experience,
    banners = banners,
    banner = banner,
    daily = daily,
    follow = follow,
    fallen = fallen,
    tierOf = tierOf,
    schedule = schedule,
    rankAt = rankAt,
    pointsFor = pointsFor,
})
