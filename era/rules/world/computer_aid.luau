--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Aid = require("./aid_plan")
local game, ui = W.game, W.ui

local maxStock = 2147483647
local spell, resource = C.spell, C.resource

-- The rows of the list from which a person chooses the rank of the aid.
type Offer = number
local offer = table.freeze({none = 1, easy = 2, normal = 3, hard = 4, extreme = 5, insane = 6})

-- What a person can mark in the window with the options.
type Mark = number
local mark = table.freeze({recovery = 1, lessons = 2, doors = 3, opening = 4})

-- Starting troops and dwelling stock are separate from daily growth.
local allowances = {
    {name = "None", gold = 0, supplies = 0, opening = 0, dwelling = {0, 0, 0}, attack = 0},
    {name = "Easy", gold = 2000, supplies = 1, opening = 30, dwelling = {45, 35, 26}, attack = 8},
    {name = "Normal", gold = 3000, supplies = 2, opening = 40, dwelling = {60, 40, 30}, attack = 9},
    {name = "Hard", gold = 4000, supplies = 3, opening = 60, dwelling = {80, 50, 35}, attack = 10},
    {name = "Extreme", gold = 5000, supplies = 5, opening = 70, dwelling = {90, 60, 40}, attack = 14},
    {name = "Insane", gold = 7000, supplies = 6, opening = 90, dwelling = {120, 100, 50}, attack = 18},
}

-- More troops for the hero's stacks, on the first day only for the lowest.
local function reinforce(hero: W.Hero, plan: Aid.Plan, daily: boolean)
    local army = hero.army
    for _, troop in ipairs(if army then army.troops else {}) do
        local unit = game:creature(troop.creature)
        if not unit or unit.tier > 7 then continue end
        local count, extra = troop.count, 0
        if game.day == 1 and plan.opening and unit.tier <= 2 and count < 100 then
            extra = allowances[plan.level + 1].opening
        end
        if daily and (plan.level == Aid.rank.insane or game.day % 2 == 0) then
            extra += G.measure("growth", 0, {rank = plan.level, level = unit.tier, high = math.max(0, maxStock - count - extra)})
        end
        if extra > 0 then troop.count = math.min(maxStock, count + extra) end
    end
end

-- The experience comes first, for Knowledge and Intelligence may then hold
-- more spell points.
local function teach(hero: W.Hero, plan: Aid.Plan)
    local limit = if game.rules.levelCap > 0 then math.min(game.rules.levelCap, 74) else 74
    if hero.level < limit then
        hero:addExperience(G.measure("reward", 0, {rank = plan.level, level = hero.level, high = hero.experienceRoom}), false)
    end
    local room = math.clamp(hero.maxMana - hero.mana, 0, 32767)
    hero.mana += G.measure("power", 0, {rank = plan.level, level = hero.level, high = room})
    if not plan.lessons then return end
    if not hero.book then hero:equip(C.item.spellbook) end
    for _, id in ipairs({spell.muckAndMire, spell.cure, spell.curse, spell.tailWind}) do
        if Aid.allowed(id) then hero:teach(id) end
    end
end

local basic, upgraded = C.building.dwelling0, C.building.dwelling0Upg
local function stock(town: W.Town, plan: Aid.Plan)
    for i, count in ipairs(allowances[plan.level + 1].dwelling) do
        local slot: C.Id = if town:has(upgraded + i - 1) then i + 6 elseif town:has(basic + i - 1) then i - 1 else -1
        if slot >= 0 then town:setRecruits(slot, math.min(32767, town:recruits(slot) + count)) end
    end
end

-- Dimension Door gives way to Fly.
local function ground(hero: W.Hero)
    if hero:knows(spell.dimensionWalk) then
        hero:forget(spell.dimensionWalk)
        if Aid.allowed(spell.flight) then hero:teach(spell.flight) end
    end
end

local function computers(player: W.Player?): boolean
    return player ~= nil and player.alive and not player.human
end

-- Once a day, for all computer players together.
local function deliver(plan: Aid.Plan)
    if plan.level > 0 and plan.level < Aid.rank.insane and plan.rise == game.day
        and plan.rise >= plan.first then plan.level += 1 end
    Aid.choose(plan)
    local daily, opening = plan.level > 0 and game.day >= plan.first, game.day == 1 and plan.level > 0 and plan.opening
    if daily or opening then
        for _, hero in ipairs(game.heroes) do
            if not computers(hero.owner) then continue end
            reinforce(hero, plan, daily)
            if daily then teach(hero, plan) end
        end
    end
    for _, town in ipairs(if opening then game.towns else {}) do
        if computers(town.owner) then stock(town, plan) end
    end
    for _, hero in ipairs(if plan.doors then game.heroes else {}) do
        if computers(hero.owner) then ground(hero) end
    end
end

local delivered, told = State.game("rival_aid.delivered"), State.game("rival_aid.told")
local paid = State.player("rival_aid.paid")
local function aid(e: E.TurnStarted, _: E.TurnStartedResult)
    local player, plan, today = e.player, Aid.current(), game.day
    if not player or not plan then return end
    game.rules.rivalDoors = not plan.doors
    if delivered:get() ~= today then
        delivered:set(today)
        deliver(plan)
    end
    if Aid.paid() == 0 then return end
    local bonus = allowances[plan.level + 1]
    if player.human then
        if player.present and told:get() ~= today and (today == plan.first or today == plan.rise) then
            told:set(today)
            ui:chat(T.rival_difficulty.aidChanged({level = bonus.name}))
        end
        return
    end
    if not player.alive or paid:get(player) == today then return end
    paid:set(player, today)
    for _, hero in ipairs(player.heroes) do
        hero.movement += G.measure("duration", 0, {rank = plan.level, level = hero.level, high = maxStock - math.max(0, hero.movement)})
    end
    for id = resource.wood, resource.gold do player:give(id, if id == resource.gold then bonus.gold else bonus.supplies) end
end

local function extraLevels(e: E.LevelGained, _: E.LevelGainedResult)
    local hero, rank = e.hero, Aid.paid()
    if e.setup or not hero.owner or hero.owner.human or not hero.owner.alive or rank == 0 then return end
    for _ = 1, rank // 2 + (if rank % 2 == 1 then G.roll(0, 1) else 0) do
        local stats: {C.Primary} = {}
        for i = C.primary.attack, C.primary.knowledge do
            if hero:primaryRoom(i) > 0 then table.insert(stats, i) end
        end
        if #stats == 0 then return end
        hero:improve(stats[1 + G.roll(0, #stats - 1)], 1)
    end
end

-- The Commanders of the computer, in a battle between two heroes.
local function strengthen(stack: W.Stack, plan: Aid.Plan)
    local rank: Aid.Rank, divisor = plan.level, if Aid.paid() > 0 then 1 else 2
    local function increase(value: number, percent: number): number
        return math.min(maxStock, math.max(0, value) * (100 + percent // divisor) // 100)
    end
    stack.attack = math.min(maxStock, math.max(0, stack.attack) + allowances[rank + 1].attack // divisor)
    stack.defense = math.min(maxStock, math.max(0, stack.defense) + (5 + 5 * rank) // divisor)
    stack.health = math.max(1, increase(stack.health, 50 + 50 * rank))
    stack.maxDamage = increase(stack.maxDamage, 25 + 25 * rank)
    stack.minDamage = increase(stack.minDamage, 25 + 25 * rank)
    stack.casts = 0
end

local function officers(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle, plan = e.battle, Aid.current()
    if not plan or plan.level == 0 or not battle:hero(C.side.defender) then return end
    for side = C.side.defender, C.side.attacker, -1 do
        -- A leader without a player counts for the player taking the turn.
        local player = battle:player(side) or game.current
        if not player or player.human then continue end
        local first = if side == C.side.attacker then C.creature.paladinA else C.creature.paladinD
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.alive and stack.creature >= first and stack.creature < first + 9 then
                strengthen(stack, plan)
                break
            end
        end
    end
end

-- The settings of a new map, and their change from the options button.
local function choose(before: Aid.Plan, opening: boolean): Aid.Plan?
    local text = T.rival_difficulty
    local names: {string} = {}
    for i, row in ipairs(allowances) do names[i] = row.name end
    local row: Offer? = ui:radio(text.chooseLevel(), names, before.level + 1)
    if not row then return nil end
    if row == offer.none then return Aid.none() end
    local rows = {text.recovery(), text.lessons(), text.doors()}
    if opening then table.insert(rows, text.opening()) end
    local marked: {Mark} = {}
    for i, on in ipairs({before.recovery, before.lessons, before.doors, before.opening and opening}) do
        if on then table.insert(marked, i) end
    end
    local options = ui:check(text.options(), rows, marked) or {}
    local function on(i: Mark): boolean return table.find(options, i) ~= nil end
    local plan: Aid.Plan = {
        level = row - 1, first = 0, rise = 0,
        recovery = on(mark.recovery), lessons = on(mark.lessons), doors = on(mark.doors), opening = on(mark.opening),
    }
    local rise: Aid.Day = if not opening and before.rise <= game.day then Aid.day.never else before.rise
    local days = ui:numbers(text.days(), text.columns(), {before.first, rise}, 999)
    if days then plan.first, plan.rise = days[1], days[2] end
    if plan.first < 1 or plan.rise > 0 and (plan.rise < plan.first or not opening and plan.rise <= game.day) then
        ui:message(text.unchanged())
        return nil
    end
    return plan
end

local function summary(plan: Aid.Plan): string
    local text, name = T.rival_difficulty, allowances[plan.level + 1].name
    if plan.level == 0 then return text.aid({level = name}) end
    if plan.rise > game.day and plan.level < Aid.rank.insane then
        return text.increasingAid({first = plan.first, level = name, rise = plan.rise})
    end
    return text.dailyAid({first = plan.first, level = name})
end

local function start(_: E.SetupReady, _r: E.SetupReadyResult)
    local plan: Aid.Plan = {
        level = 1 + math.clamp(game.difficulty, C.difficulty.easy, C.difficulty.impossible),
        first = 1, rise = Aid.day.never,
        recovery = true, opening = true, lessons = true, doors = false,
    }
    plan = choose(plan, true) or plan
    Aid.choose(plan)
    ui:chat(summary(plan))
end

local function settings()
    local plan, text = Aid.current(), T.rival_difficulty
    if not plan then return end
    if game.day == 1 or Aid.changedToday() then
        ui:message(text.locked({summary = summary(plan)}))
    elseif ui:ask(text.changeSettings({summary = summary(plan)})) then
        Aid.change(choose(plan, false) or plan)
    end
end

return table.freeze({
    aid = aid, start = start, extraLevels = extraLevels, officers = officers, settings = settings,
})
