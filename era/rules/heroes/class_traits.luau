--!strict
-- The adventure and battle rules use the same skills, careers, collections
-- and officers as the hero sheet.
local A = require("./career_basics")
local Gear = require("./career_gear")
local Paths = require("./career_progression")
local Roles = require("./career_officer_roles")
local Roster = require("./career_roster")
local Skills = require("./career_skills")

export type Collection = Gear.Collection
export type Path = A.Path
export type Track = A.Track
export type Choice = A.Choice

return table.freeze({
    path = A.path, track = A.track, choice = A.choice, share = Paths.share, threshold = Paths.threshold,
    SpellTrainer = A.SpellTrainer, EasierClasses = A.EasierClasses,
    UndeadChoices = A.UndeadChoices, ShortSpells = A.ShortSpells,
    ChooseCareer = A.ChooseCareer, OpenMastery = A.OpenMastery,
    Deployment = A.Deployment, WeakOfficers = A.WeakOfficers,
    ClassicDiplomacy = A.ClassicDiplomacy, ClassicIcons = A.ClassicIcons,
    Warrior = A.Warrior, Mage = A.Mage, Battlemage = A.Battlemage,
    Explorer = A.Explorer, Hunter = A.Hunter, Druid = A.Druid,

    options = A.options, enabled = A.enabled, oneOf = A.oneOf, amount = A.amount, percent = A.percent,
    weighted = A.weighted, chance = A.chance, tell = A.tell, show = A.show,
    siegeUnit = A.siegeUnit, fireproof = A.fireproof,

    sets = Gear.sets, collections = Gear.collections, regalia = Gear.regalia,
    count = Gear.count, omen = Gear.omen, efficiencyBonus = Gear.efficiencyBonus,
    rankName = Skills.rankName, curves = Skills.curves, rankValue = Skills.rankValue,
    lessonName = Skills.lessonName, careerSkill = Skills.careerSkill,
    specialist = Roster.specialist,

    careers = Paths.careers, pathName = Paths.pathName, explorer = Paths.explorer,
    title = Paths.title, careerBenefits = Paths.careerBenefits,
    following = Paths.following, follow = Paths.follow, summary = Paths.summary,
    officerNames = Roles.names, abilities = Roles.details, passives = Roles.passives,
    officerNumbers = Roles.numbers, officerShoots = Roles.shoots, passive = Roles.passive,
    dodge = Roles.dodge, officerProtection = Roles.protection, spellEffect = Roles.spellEffect,
})
