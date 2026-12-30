--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Chance = require("../api/numbers")
local W = require("../api/world")
local spell = require("./hero_spells").id
local skill, item = C.skill, C.item
local nobody = C.creature.none

local function boarding(rank: C.Mastery): number
    return G.measure("duration", 600, {rank = rank, high = 20000})
end

local function navigationRate(): number
    return G.measure("power", 100, {high = 200})
end

-- Advanced Classes uses Navigation's skill slot for Nobility. The specialty
-- adds its own percentage in full.
local function sailing(e: E.HeroNumber, r: E.HeroNumberResult)
    if G.enabled("advanced_classes") then return end
    r.value -= assert(e.hero):skill(skill.navigation) * 50 * (100 - navigationRate()) // 100
end

-- The skill makes up for the time that boarding and landing take. A
-- specialist counts one rank more.
local function board(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    if G.enabled("advanced_classes") then
        -- Original bug: Advanced Classes only takes the bonus of the skill away,
        -- but the fixed price goes with it, and boarding costs the whole day.
        if G.enabled("original_fixes") then r.value = math.max(0, hero.movement - boarding(C.mastery.none)) end
        return
    end
    local rank = hero:skill(skill.navigation)
    if hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == skill.navigation then rank += 1 end
    r.value = math.max(0, hero.movement - boarding(rank))
end

-- Without a route for boats nobody needs Navigation. Rules about offers on
-- the map ask this as well.
local function dry(): boolean
    return G.enabled("land_navigation") and not G.enabled("advanced_classes") and not W.game.sailable
end

local function forbid(_: E.MapRead, _r: E.MapReadResult)
    if not dry() then return end
    local game = W.game
    local navigation = game:skill(skill.navigation)
    if navigation then navigation:ban() end
    for _, id in ipairs({item.necklaceOfOceanGuidance, item.bootsOfLevitation, item.seaCaptainsHat, item.admiralsHat}) do
        local gear = game:artifact(id)
        if gear then gear:ban() end
    end
    for _, id in ipairs({spell.summonBoat, spell.skuttleBoat, spell.waterWalk}) do
        local magic = game:spell(id)
        if magic then magic:ban() end
    end
end

-- What takes the place of Navigation for somebody who does not `know` it yet.
-- Travel skills come first.
local function replacement(knows: (C.Skill) -> boolean): C.Skill?
    local function free(id: C.Skill): boolean
        local topic = W.game:skill(id)
        return topic ~= nil and not topic.banned and not knows(id)
    end
    for _, id in ipairs({skill.logistics, skill.pathfinding, skill.scouting, skill.learning}) do
        if free(id) then return id end
    end
    for id = skill.first, skill.last do
        if id ~= skill.navigation and free(id) then return id end
    end
    return nil
end

local function anything(_: C.Skill): boolean return false end

local function lessons(_: E.MapPrepared, _r: E.MapPreparedResult)
    if not dry() then return end
    local game = W.game
    for _, school in ipairs(game:objects(C.object.university)) do
        local offered: {C.Skill} = {}
        for slot = 0, 3 do table.insert(offered, school:course(slot)) end
        if not table.find(offered, skill.navigation) then continue end
        local other = replacement(function(id: C.Skill): boolean return table.find(offered, id) ~= nil end)
        if not other then continue end
        for i, id in ipairs(offered) do
            if id == skill.navigation then school:setCourse(i - 1, other) end
        end
    end
    local other = replacement(anything)
    if not other then return end
    for _, kind in ipairs({C.object.witchHut, C.object.scholar}) do
        for _, teacher in ipairs(game:objects(kind)) do
            if teacher.lesson == skill.navigation then teacher.lesson = other end
        end
    end
end

-- The specialties are rows of a table that is not saved.
local function specialize()
    local game = W.game
    local other = replacement(anything)
    if not other then return end
    local function master(id: C.Skill): W.Hero?
        for _, hero in ipairs(game.heroes) do
            if hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == id then return hero end
        end
        return nil
    end
    local example = if other == skill.logistics then nil else master(other)
    for _, hero in ipairs(game.heroes) do
        if hero.specialty ~= C.specialty.secondarySkill or hero.specialtySubject ~= skill.navigation then continue end
        if not game.rules:specialty(hero.id, C.specialty.secondarySkill, other, nobody, nobody, 0, 0, 0) then
            continue
        end
        if other == skill.logistics then
            game.rules:specialtyText(hero.id, "", T.land_navigation.logistics())
        elseif example then
            game.rules:specialtyText(hero.id, example.specialtyTitle, example.specialtyText)
        end
    end
end

local function navigators(_: E.MapPrepared, _r: E.MapPreparedResult)
    if not dry() then return end
    for _, hero in ipairs(W.game.heroes) do
        local rank = hero:skill(skill.navigation)
        if rank == C.mastery.none then continue end
        local other = replacement(function(id: C.Skill): boolean return hero:skill(id) > C.mastery.none end)
        if not other then continue end
        hero:setSkill(skill.navigation, C.mastery.none)
        hero:setSkill(other, rank)
    end
    specialize()
end

local function loaded(_: E.Ready, _r: E.ReadyResult)
    if dry() then specialize() end
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local text, game = T.land_navigation, W.game
    local navigation = game:skill(skill.navigation)
    if G.enabled("advanced_classes") or not navigation then return end
    for rank: C.Mastery = C.mastery.basic, C.mastery.expert do
        local description = text.sailing({
            bonus = Chance.percentage(rank * 50 * navigationRate()), cost = boarding(rank), rank = game:rankName(rank),
        })
        if G.enabled("seamanship") then description ..= "\n" .. text.seamanship({rank = rank}) end
        navigation:setText(rank, description)
    end
    game.rules:describeSpecialty(C.specialty.secondarySkill, skill.navigation, text.specialty())
end

return table.freeze({
    sailing = sailing, board = board, dry = dry, forbid = forbid, lessons = lessons, navigators = navigators, loaded = loaded,
    describe = describe,
})
