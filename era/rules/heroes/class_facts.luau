--!strict
-- What the formulas of the advanced classes ask of a hero, read from the
-- hero. The records are those that the formulas have always taken.
local C = require("../api/catalog")
local W = require("../api/world")
local Basics = require("./career_basics")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Officers = require("./career_officers")
local Paths = require("./career_progression")
local Records = require("./class_records")
local Spells = require("./hero_spells")

local function leader(hero: W.Hero): Records.Adventurer
    local career = Paths.follow(hero)
    local worn: {[C.Item]: boolean}, discoveries: {[Records.Discovery]: number},
        primary: {[C.Primary]: number}, victories: {[Basics.Track]: number} = {}, {}, {}, {}
    for id = 0, C.item.last do worn[id] = false end
    for _, id in ipairs(hero.outfit) do
        if id <= C.item.last then worn[id] = true end
    end
    for i = 0, 5 do discoveries[i] = math.clamp(Careers.discoveries[i]:get(hero), 0, 1000) end
    for i = 0, 3 do primary[i] = hero:primary(i) end
    for i = 0, 2 do victories[i] = math.clamp(Careers.setVictories[i]:get(hero), 0, 999) end
    local kind, subject = hero.specialty, hero.specialtySubject
    return {
        hero = hero.id, profession = hero.profession, level = hero.level,
        human = hero.owner ~= nil and hero.owner.human,
        specialty = if kind == C.specialty.secondarySkill and subject <= C.skill.last then subject else C.skill.none,
        spellSpecialty = if kind == C.specialty.spell and not Spells.ofCreatures(subject) then subject
            else C.spell.none,
        career = {path = career.path, level = career.level, skills = career.skills},
        worn = worn, discoveries = discoveries, primary = primary, points = career.points,
        commander = Careers.officer:get(hero), kills = math.max(0, Careers.credits:get(hero)), victories = victories,
    }
end

-- The improvements of the war machines.
local function plan(hero: W.Hero): Records.Engineering
    local levels: Records.Levels = {}
    for i = 0, Records.upgrade.last do
        levels[i] = math.clamp(Careers.machine[i]:get(hero), 0, Records.grade.ultimate)
    end
    return {
        levels = levels, maintained = math.clamp(Careers.service:get(hero), 0, 1000),
        resisted = math.clamp(Careers.resistance:get(hero), 0, 1000),
    }
end

-- The officer beside the hero, also one that has fallen.
local function officer(hero: W.Hero): Records.Officer?
    local c = Commanders.of(hero)
    return if c then Officers.profile(hero, c) else nil
end

-- Whether a Commander of the hero lives.
local function standing(hero: W.Hero): boolean
    return Commanders.alive(hero) ~= nil
end

-- What the damage of a hero's spells depends on beside the class. A battle
-- can have foretold a spell.
local function power(hero: W.Hero, foresight: Records.Foresight?): Records.SpellPower
    return {
        mana = hero.mana, maximum = hero.maxMana, arrows = math.clamp(Careers.arrowWins:get(hero), 0, 1000),
        -- bare number: 0 foretells no spell
        rings = math.clamp(Careers.ringWins:get(hero), 0, 1000), foresight = foresight or {spell = 0, power = 0},
    }
end

-- For formulas that want an officer where a hero has none.
local nobody: Records.Officer = {
    path = 0, kills = 0, maximum = 0, master = false, level = 0, magic = 0, faction = 0,
    traits = {[0] = 0, 0, 0, 0, 0, 0, 0, 0}, constant = 0, dwarf = 0, golem = 0, inherited = 0, second = 0,
    total = 0, spell = -1, hero = 0, experienceLevel = 0, reserve = false,
}

return table.freeze({leader = leader, plan = plan, officer = officer, standing = standing, power = power, nobody = nobody})
