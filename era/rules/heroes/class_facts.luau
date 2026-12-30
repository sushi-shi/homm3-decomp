--!strict
-- What the formulas of the advanced classes ask of a hero, read from the
-- hero. The records are those that the formulas have always taken.
local E = require("../api/events")
local W = require("../api/world")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Officers = require("./career_officers")
local Paths = require("./career_progression")
local game = W.game

local function leader(hero: W.Hero): E.Adventurer
    local career = Paths.follow(hero)
    local worn: {boolean}, discoveries: {number}, primary: {number}, victories: {number} = {}, {}, {}, {}
    for id = 0, 170 do worn[id] = false end
    for _, piece in ipairs(hero.worn) do
        if piece.artifact >= 0 and piece.artifact <= 170 then worn[piece.artifact] = true end
    end
    for i = 0, 5 do discoveries[i] = math.clamp(Careers.discoveries[i]:get(hero), 0, 1000) end
    for i = 0, 3 do primary[i] = hero:primary(i) end
    for i = 0, 2 do victories[i] = math.clamp(Careers.setVictories[i]:get(hero), 0, 999) end
    local kind, subject = hero.specialty, hero.specialtySubject
    return {
        hero = hero.id, profession = hero.profession, level = hero.level,
        human = hero.owner ~= nil and hero.owner.human,
        specialty = if kind == 0 and subject <= 27 then subject else -1,
        spellSpecialty = if kind == 3 and subject <= 69 then subject else -1,
        career = {path = career.path, level = career.level, skills = career.skills},
        worn = worn, discoveries = discoveries, primary = primary, points = career.points,
        commander = Careers.officer:get(hero), kills = math.max(0, Careers.credits:get(hero)), victories = victories,
    }
end

-- The improvements of the war machines.
local function plan(hero: W.Hero): E.Engineering
    local levels: {number} = {}
    for i = 0, 23 do levels[i] = math.clamp(Careers.machine[i]:get(hero), 0, 3) end
    return {
        levels = levels, maintained = math.clamp(Careers.service:get(hero), 0, 1000),
        resisted = math.clamp(Careers.resistance:get(hero), 0, 1000),
    }
end

-- The officer beside the hero, also one that has fallen.
local function officer(hero: W.Hero): E.Officer?
    local c = Commanders.of(hero)
    return if c then Officers.profile(hero, c) else nil
end

return table.freeze({leader = leader, plan = plan, officer = officer})
