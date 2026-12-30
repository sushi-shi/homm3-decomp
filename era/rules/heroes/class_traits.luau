--!strict
-- The adventure and battle rules use the same skills, careers, collections
-- and officers as the hero sheet.
local A = require("./career_basics")
local Gear = require("./career_gear")
local Lessons = require("./career_lessons")
local Officers = require("./career_officers")
local Paths = require("./career_progression")
local Roles = require("./career_officer_roles")
local Roster = require("./career_roster")
local Skills = require("./career_skills")

export type Collection = Gear.Collection

return table.freeze({
    SpellTrainer = A.SpellTrainer, EasierClasses = A.EasierClasses,
    UndeadChoices = A.UndeadChoices, ShortSpells = A.ShortSpells,
    ChooseCareer = A.ChooseCareer, OpenMastery = A.OpenMastery,
    Deployment = A.Deployment, WeakOfficers = A.WeakOfficers,
    ClassicDiplomacy = A.ClassicDiplomacy, ClassicIcons = A.ClassicIcons,
    Warrior = A.Warrior, Mage = A.Mage, Battlemage = A.Battlemage,
    Explorer = A.Explorer, Hunter = A.Hunter, Druid = A.Druid,

    enabled = A.enabled, oneOf = A.oneOf, amount = A.amount, percent = A.percent,
    weighted = A.weighted, chance = A.chance, tell = A.tell, show = A.show,
    siegeUnit = A.siegeUnit, fireproof = A.fireproof,

    sets = Gear.sets, collections = Gear.collections, regalia = Gear.regalia,
    count = Gear.count, recipe = Gear.recipe, omen = Gear.omen, efficiencyBonus = Gear.efficiencyBonus,
    rankName = Skills.rankName, curves = Skills.curves, rankValue = Skills.rankValue,
    lessonName = Skills.lessonName, warfareSkill = Skills.warfareSkill, careerSkill = Skills.careerSkill,
    necromancy = Skills.necromancy, specialist = Roster.specialist,

    careers = Paths.careers, pathName = Paths.pathName, explorer = Paths.explorer,
    standing = Paths.standing, title = Paths.title, careerBenefits = Paths.careerBenefits,
    career = Paths.career, following = Paths.following, follow = Paths.follow, summary = Paths.summary,
    prepareCareer = Lessons.prepareCareer,

    officerNames = Roles.names, abilities = Roles.abilities, passives = Roles.passives,
    officerNumbers = Roles.numbers, officerShoots = Roles.shoots, passive = Roles.passive,
    dodge = Roles.dodge, officerProtection = Roles.protection, spellEffect = Roles.spellEffect,
    officerBook = Officers.book, officerStudy = Officers.study, officerLesson = Officers.lesson,
})
