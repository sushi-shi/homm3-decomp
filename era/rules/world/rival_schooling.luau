--!strict
local E = require("../api/events")
local Tyranny = require("../economy/tyranny")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Ranks = require("./rival_ranks")

local skill = C.skill
local secondary, magic = 0, 3

-- Consider weak skills in this order. A replacement keeps the old
-- mastery and cannot itself be traded away in this lesson.
local weak = {
    skill.scouting, skill.eagleEye, skill.estates, skill.scholar, skill.navigation,
    skill.ballistics, skill.artillery, skill.firstAid, skill.learning, skill.fireMagic,
    skill.waterMagic, skill.sorcery, skill.luck, skill.tactics, skill.resistance,
    skill.archery, skill.leadership, skill.diplomacy, skill.necromancy, skill.mysticism,
}
local strong = {
    skill.offence, skill.earthMagic, skill.armorer, skill.archery, skill.wisdom,
    skill.airMagic, skill.waterMagic, skill.pathfinding, skill.logistics, skill.leadership,
    skill.diplomacy, skill.tactics, skill.resistance, skill.intelligence,
}
local engines = {skill.ballistics, skill.artillery, skill.firstAid}

local function machine(id: number): boolean
    return id == skill.ballistics or id == skill.artillery or id == skill.firstAid
end

local function retrain(e: E.HeroLevel, r: E.HeroLevelResult)
    local hero = e.rival
    if e.phase ~= "learned" or not hero.active then return end
    local student = W.game:hero(e.hero)
    local rank = if student then Ranks.position(student) else 0
    if rank < 1 or rank > 2 then return end
    r.action = "retrain"
    if not hero.bare then return end

    local ranks: {number} = {}
    local added: {boolean} = {}
    for i = 0, #hero.skills - 1 do
        ranks[i + 1] = hero.skills[i]
        added[i + 1] = false
    end
    local town = e.profession // 2
    local combat = town == 4 or town == 6 or town == 7
    local archer = town == 2 or town == 6
    local tidal = G.enabled("remagic")

    local function keep(id: number): boolean
        if hero.ability == secondary and (id == hero.subject or
            (e.warfare and machine(id) and machine(hero.subject))) then return true end
        if id == skill.leadership then return town ~= 4
        elseif id == skill.diplomacy then return rank == 1 and (ranks[skill.leadership + 1] > 0 or town == 3)
        elseif id == skill.tactics then return combat
        elseif id == skill.resistance then return town == 1
        elseif id == skill.archery then return archer
        elseif id == skill.waterMagic then return tidal
        elseif id == skill.necromancy then return town == 4 end
        return false
    end

    local function useful(id: number): boolean
        if ranks[id + 1] > 0 or e.forbidden[id] then return false end
        if id == skill.archery then return archer
        elseif id == skill.resistance then return town == 1
        elseif id == skill.tactics then return combat
        elseif id == skill.diplomacy then return ranks[skill.leadership + 1] > 0 and rank == 1
        elseif id == skill.airMagic then return hero.ability == magic and bit32.btest(hero.schools, 1)
        elseif id == skill.waterMagic then return tidal or (hero.ability == magic and bit32.btest(hero.schools, 4))
        elseif id == skill.leadership then return town ~= 4 end
        return true
    end

    local order = r.study
    local function change(id: number, level: number)
        ranks[id + 1] = level
        order.skill[order.steps] = id
        order.level[order.steps] = level
        order.steps += 1
    end
    for _, old in ipairs(weak) do
        local mastery = ranks[old + 1]
        if mastery == 0 or added[old + 1] or keep(old) then continue end
        for _, replacement in ipairs(strong) do
            if not useful(replacement) then continue end
            change(old, 0)
            if e.warfare and machine(old) then
                for _, member in ipairs(engines) do
                    if ranks[member + 1] > 0 then change(member, 0) end
                end
            end
            change(replacement, mastery)
            added[replacement + 1] = true
            break
        end
    end
end

local function travel(e: E.HeroLevel, r: E.HeroLevelResult)
    if e.phase ~= "lessons" or not e.rival.active or Tyranny.leads(e.owner) then return end
    local first = G.measure("limit", 0, {rank = 1, low = 1})
    if e.level < first then return end
    r.action = "travel"
    r.study.portal = true
    r.study.fly = e.level >= G.measure("limit", 0, {rank = 2, low = first})
end

-- Attack, defense, power and knowledge, in hero class order.
local weights = {
    {2, 2, 1, 1}, {1, 1, 2, 2}, {1, 3, 1, 1}, {0, 2, 1, 3}, {1, 1, 2, 2}, {0, 1, 2, 3},
    {2, 2, 1, 1}, {1, 1, 2, 2}, {1, 2, 2, 1}, {1, 0, 2, 3}, {2, 2, 1, 1}, {1, 0, 3, 2},
    {4, 0, 1, 1}, {2, 1, 2, 1}, {0, 4, 1, 1}, {0, 2, 2, 2}, {3, 1, 1, 1}, {0, 0, 3, 3},
}

local function primary(e: E.HeroLevel, r: E.HeroLevelResult)
    if e.phase ~= "award" or not e.owned or e.human then return end
    local row = weights[e.profession + 1]
    local total = 0
    for i, weight in ipairs(row) do
        if e.room[i - 1] > 0 then total += weight end
    end
    if total == 0 then return end

    local chance = G.measure("chance", 0, {rank = e.difficulty, level = e.level})
    if chance == 0 then return end
    if chance < 10000 then
        -- Preserve the four-way draw for a whole number of quarters.
        local sides = if chance % 2500 == 0 then 4 else 10000
        if G.roll(1, sides) > chance // (10000 // sides) then return end
    end
    local ticket = G.roll(1, total)
    for i, weight in ipairs(row) do
        if e.room[i - 1] == 0 then continue end
        ticket -= weight
        if ticket <= 0 then
            r.action = "grant"
            r.gains[i - 1] = 1
            return
        end
    end
end

return table.freeze({retrain = retrain, travel = travel, primary = primary})
