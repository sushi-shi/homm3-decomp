--!strict
local E = require("../api/events")
local Tyranny = require("../economy/tyranny")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Aid = require("./aid_plan")
local Ranks = require("./rival_ranks")
local Origins = require("../api/origins")

local skill = C.skill

-- Consider weak skills in this order. A replacement keeps the old
-- mastery and cannot itself be traded away in this lesson.
local weak = {
    skill.scouting, skill.eagleEye, skill.estates, skill.scholar, skill.navigation,
    skill.ballistics, skill.artillery, skill.firstAid, skill.learning, skill.fireMagic,
    skill.waterMagic, skill.sorcery, skill.luck, skill.tactics, skill.resistance,
    skill.archery, skill.leadership, skill.diplomacy, skill.necromancy, skill.mysticism,
}
local strong = {
    skill.offense, skill.earthMagic, skill.armorer, skill.archery, skill.wisdom,
    skill.airMagic, skill.waterMagic, skill.pathfinding, skill.logistics, skill.leadership,
    skill.diplomacy, skill.tactics, skill.resistance, skill.intelligence,
}
local engines = {skill.ballistics, skill.artillery, skill.firstAid}

local machine = C.skills.machine

-- The heroes of living computer players, once the game has begun.
local function rival(hero: W.Hero, setup: boolean): boolean
    return not setup and hero.owner ~= nil and not hero.owner.human and hero.owner.alive
end

local function retrain(e: E.LevelSettled, _: E.LevelSettledResult)
    local hero = e.hero
    if not rival(hero, e.setup) then return end
    local rank = Ranks.position(hero)
    if rank < 1 or rank > 2 then return end

    local ranks = table.clone(hero.bareSkills)
    local added: {boolean} = {}
    local joined, ability, subject = G.enabled("warfare"), hero.specialty, hero.specialtySubject
    local spell = if ability == C.specialty.spell then W.game:spell(subject) else nil
    local schools = if spell then spell.schools else 0
    local town: C.Faction = Origins.home(hero)
    local combat = town == C.faction.necropolis or town == C.faction.stronghold or town == C.faction.fortress
    local archer = town == C.faction.tower or town == C.faction.stronghold
    local tidal = G.enabled("remagic")

    local function keep(id: C.Skill): boolean
        if ability == C.specialty.secondarySkill
            and (id == subject or (joined and machine(id) and machine(subject))) then return true end
        if id == skill.leadership then return town ~= C.faction.necropolis
        elseif id == skill.diplomacy then
            return rank == 1 and (ranks[skill.leadership + 1] > 0 or town == C.faction.inferno)
        elseif id == skill.tactics then return combat
        elseif id == skill.resistance then return town == C.faction.rampart
        elseif id == skill.archery then return archer
        elseif id == skill.waterMagic then return tidal
        elseif id == skill.necromancy then return town == C.faction.necropolis end
        return false
    end

    local function useful(id: C.Skill): boolean
        local kind = W.game:skill(id)
        if ranks[id + 1] > 0 or not kind or kind.banned then return false end
        if id == skill.archery then return archer
        elseif id == skill.resistance then return town == C.faction.rampart
        elseif id == skill.tactics then return combat
        elseif id == skill.diplomacy then return ranks[skill.leadership + 1] > 0 and rank == 1
        elseif id == skill.airMagic then return bit32.btest(schools, C.school.air)
        elseif id == skill.waterMagic then return tidal or bit32.btest(schools, C.school.water)
        elseif id == skill.leadership then return town ~= C.faction.necropolis end
        return true
    end

    for _, old in ipairs(weak) do
        local mastery = ranks[old + 1]
        if mastery == 0 or added[old + 1] or keep(old) then continue end
        for _, replacement in ipairs(strong) do
            if not useful(replacement) or not hero:retrain(old, replacement) then continue end
            ranks[old + 1] = 0
            if joined and machine(old) then
                for _, member in ipairs(engines) do ranks[member + 1] = 0 end
            end
            ranks[replacement + 1] = mastery
            added[replacement + 1] = true
            break
        end
    end
end

-- What a hero learns for travelling, the rank of the level it takes.
type Lesson = number
local lesson = table.freeze({townPortal = 1, fly = 2})

local function travel(e: E.LevelGained, _: E.LevelGainedResult)
    local hero = e.hero
    if not rival(hero, e.setup) or Tyranny.leads(assert(hero.owner).color) then return end
    local first = G.measure("limit", 0, {rank = lesson.townPortal, low = 1})
    if e.level < first then return end
    if not hero:knows(C.spell.townPortal) and Aid.allowed(C.spell.townPortal) then hero:teach(C.spell.townPortal) end
    if e.level >= G.measure("limit", 0, {rank = lesson.fly, low = first}) and not hero:knows(C.spell.fly)
        and Aid.allowed(C.spell.fly) then
        hero:teach(C.spell.fly)
    end
end

-- Attack, defense, power and knowledge, in hero class order.
local weights = {
    {2, 2, 1, 1}, {1, 1, 2, 2}, {1, 3, 1, 1}, {0, 2, 1, 3}, {1, 1, 2, 2}, {0, 1, 2, 3},
    {2, 2, 1, 1}, {1, 1, 2, 2}, {1, 2, 2, 1}, {1, 0, 2, 3}, {2, 2, 1, 1}, {1, 0, 3, 2},
    {4, 0, 1, 1}, {2, 1, 2, 1}, {0, 4, 1, 1}, {0, 2, 2, 2}, {3, 1, 1, 1}, {0, 0, 3, 3},
}

local function primary(e: E.LevelGained, _: E.LevelGainedResult)
    local hero = e.hero
    if not hero.owner or hero.owner.human then return end
    local row = weights[hero.profession + 1]
    local total = 0
    for i, weight in ipairs(row) do
        if hero:primaryRoom(i - 1) > 0 then total += weight end
    end
    if total == 0 then return end

    local chance = G.measure("chance", 0, {rank = W.game.difficulty, level = e.level})
    if chance == 0 then return end
    if chance < 10000 then
        -- Preserve the four-way draw for a whole number of quarters.
        local sides = if chance % 2500 == 0 then 4 else 10000
        if G.roll(1, sides) > chance // (10000 // sides) then return end
    end
    local ticket = G.roll(1, total)
    for i, weight in ipairs(row) do
        if hero:primaryRoom(i - 1) == 0 then continue end
        ticket -= weight
        if ticket <= 0 then
            hero:improve(i - 1, 1)
            return
        end
    end
end

return table.freeze({retrain = retrain, travel = travel, primary = primary})
