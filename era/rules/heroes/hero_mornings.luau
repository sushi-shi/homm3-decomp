--!strict
-- What heroes bring in as a turn begins: pay, lessons and reinforcements.
-- First come the gifts that go by the troops of the evening before.
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")
local Gifts = require("./gift_ranks")
local Growth = require("./primary_growth")
local item, skill, unit = C.item, C.skill, C.creature
local gold = C.resource.gold
local game = W.game

local function newWeek(): boolean
    return game.weekday == C.weekday.monday and game.day > 1
end

-- Each week two in a hundred of every living kind for a rank of Leadership.
local function followers(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or not newWeek() then return end
    for _, hero in ipairs(player.allHeroes) do
        local rate = 2 * Gifts.rank(hero, skill.leadership)
        if rate == 0 then continue end
        local army, kinds = hero.army, {} :: {C.Creature}
        for _, troop in ipairs(army.troops) do
            if not table.find(kinds, troop.creature) then table.insert(kinds, troop.creature) end
        end
        for _, kind in ipairs(kinds) do
            local creature, count = game:creature(kind), army:count(kind) * rate // 100
            if creature and creature.living and count > 0 then army:add(kind, count) end
        end
    end
end

-- The Emblem of Cognizance pays by the soldier.
local function dividend(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or not newWeek() then return end
    for _, hero in ipairs(player.allHeroes) do
        if hero:equipped(item.emblemOfCognizance) == 0 then continue end
        local soldiers = 0
        for _, troop in ipairs(hero.army.troops) do soldiers += troop.count end
        local pay = math.min(soldiers * 15, 10000)
        if pay > 0 then player:give(gold, pay) end
    end
end

-- A steward adds a twentieth of the gold income for each rank of Estates. A
-- specialist counts as one rank more.
local function stewards(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player then return end
    local income = player:income(gold)
    for _, hero in ipairs(player.allHeroes) do
        if hero:skill(skill.estates) == C.mastery.none then continue end
        local special = hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == skill.estates
        local share = income * (Gifts.rank(hero, skill.estates) + (if special then 1 else 0)) // 20
        if share > 0 then player:give(gold, share) end
    end
end

-- The Pendants of Total Recall and of Dispassion teach their bearer. With the
-- Surcoat of Counterpoise they teach twice as much.
local function pendants(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or not newWeek() then return end
    for _, hero in ipairs(player.allHeroes) do
        local times = if hero:equipped(item.surcoatOfCounterpoise) > 0 then 2 else 1
        if hero:equipped(item.pendantOfDispassion) > 0 then Growth.raise(hero, C.primary.knowledge, times) end
        if hero:equipped(item.pendantOfTotalRecall) > 0 then hero:addExperience(1000 * times) end
    end
end

-- All four pieces of the forest attract a company. Who finds no place in the
-- army stays in the woods.
local pieces = {
    item.centaursAxe, item.shieldOfTheDwarvenLords, item.breastplateOfPetrifiedWood, item.helmOfTheAlabasterUnicorn,
}
type Company = {read creature: C.Creature, read count: number}
local company: {Company} = {
    {creature = unit.eliteCentaur, count = 8}, {creature = unit.battleDwarf, count = 4},
    {creature = unit.briarTreefolk, count = 2}, {creature = unit.warUnicorn, count = 1},
}
local function foresters(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or not newWeek() then return end
    for _, hero in ipairs(player.allHeroes) do
        local dressed = true
        for _, piece in ipairs(pieces) do dressed = dressed and hero:equipped(piece) > 0 end
        if not dressed then continue end
        for _, group in ipairs(company) do hero.army:add(group.creature, group.count) end
    end
end

return table.freeze({
    followers = followers, dividend = dividend, stewards = stewards, pendants = pendants, foresters = foresters,
})
