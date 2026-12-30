--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local text = T.advanced_classes.calendar
local kind, picture, spell = C.magicWeek, C.picture, C.spell

-- The pictures of the schools of magic, each a secondary skill at expert rank.
export type SchoolPicture = number
local school = table.freeze({fire = 47, air = 50, water = 53, earth = 56})

-- The same forecast serves the Monday announcement and the end-turn shortcut.
local weeks = {
    [kind.quiet] = {text = text.quiet, icon = picture.badLuck, item = 0},
    [kind.earth] = {text = text.earth, icon = picture.secondarySkill, item = school.earth},
    [kind.air] = {text = text.air, icon = picture.secondarySkill, item = school.air},
    [kind.water] = {text = text.water, icon = picture.secondarySkill, item = school.water},
    [kind.fire] = {text = text.fire, icon = picture.secondarySkill, item = school.fire},
    [kind.criticalChance] = {text = text.criticalChance, icon = picture.spell, item = spell.chainLightning},
    [kind.criticalDamage] = {text = text.criticalDamage, icon = picture.spell, item = spell.titansLightningBolt},
    [kind.weaker] = {text = text.weaker, icon = picture.badMorale, item = 1},
    [kind.discount] = {text = text.discount, icon = picture.primarySkillKnowledge, item = 0},
    [kind.doubleArrow] = {text = text.doubleArrow, icon = picture.spell, item = spell.magicBolt},
    [kind.stronger] = {text = text.stronger, icon = picture.primarySkillPower, item = 0},
    [kind.implosion] = {text = text.implosion, icon = picture.spell, item = spell.decay},
    [kind.earthAgain] = {text = text.earth, icon = picture.secondarySkill, item = school.earth},
    [kind.tripleArrow] = {text = text.tripleArrow, icon = picture.spell, item = spell.magicBolt},
    [kind.airAgain] = {text = text.air, icon = picture.secondarySkill, item = school.air},
    [kind.quintupleArrow] = {text = text.quintupleArrow, icon = picture.spell, item = spell.magicBolt},
    [kind.waterAgain] = {text = text.water, icon = picture.secondarySkill, item = school.water},
    [kind.lightning] = {text = text.lightning, icon = picture.spell, item = spell.lightningBolt},
    [kind.fireAgain] = {text = text.fire, icon = picture.secondarySkill, item = school.fire},
    [kind.iceBolt] = {text = text.iceBolt, icon = picture.spell, item = spell.iceRay},
    [kind.quietAgain] = {text = text.quiet, icon = picture.badLuck, item = 0},
    [kind.fireball] = {text = text.fireball, icon = picture.spell, item = spell.spontaneousCombustion},
    [kind.quietAfterwards] = {text = text.quiet, icon = picture.badLuck, item = 0},
    [kind.freeFire] = {text = text.freeFire, icon = picture.artifact, item = C.item.tomeOfFireMagic},
    [kind.freeAir] = {text = text.freeAir, icon = picture.artifact, item = C.item.tomeOfAirMagic},
    [kind.freeEarth] = {text = text.freeEarth, icon = picture.artifact, item = C.item.tomeOfEarthMagic},
    [kind.freeWater] = {text = text.freeWater, icon = picture.artifact, item = C.item.tomeOfWaterMagic},
    [kind.summons] = {text = text.summons, icon = picture.spell, item = spell.summonFireElemental},
    [kind.block] = {text = text.block, icon = picture.spell, item = spell.antiMagic},
    [kind.slow] = {text = text.slow, icon = picture.spell, item = spell.muckAndMire},
    [kind.haste] = {text = text.haste, icon = picture.spell, item = spell.tailWind},
    [kind.blessed] = {text = text.blessed, icon = picture.spell, item = spell.bless},
    [kind.bloodlust] = {text = text.bloodlust, icon = picture.spell, item = spell.bloodLust},
    [kind.stoneSkin] = {text = text.stoneSkin, icon = picture.spell, item = spell.toughSkin},
    [kind.extraCast] = {text = text.extraCast, icon = picture.primarySkillPower, item = 0},
    [kind.artifactPower] = {text = text.artifactPower, icon = picture.primarySkillPower, item = 0},
    [kind.manaDamage] = {text = text.manaDamage, icon = picture.primarySkillKnowledge, item = 0},
    [kind.repeatFire] = {text = text.repeatFire, icon = picture.secondarySkill, item = school.fire},
    [kind.repeatWater] = {text = text.repeatWater, icon = picture.secondarySkill, item = school.water},
    [kind.repeatEarth] = {text = text.repeatEarth, icon = picture.secondarySkill, item = school.earth},
    [kind.repeatAir] = {text = text.repeatAir, icon = picture.secondarySkill, item = school.air},
    [kind.extraCasts] = {text = text.extraCasts, icon = picture.primarySkillPower, item = 0},
    [kind.power] = {text = text.power, icon = picture.primarySkillPower, item = 0},
    [kind.schools] = {text = text.schools, icon = picture.primarySkillPower, item = 0},
    [kind.startingMana] = {text = text.startingMana, icon = picture.primarySkillKnowledge, item = 0},
    [kind.level] = {text = text.level, icon = picture.primarySkillPower, item = 0},
    [kind.strength] = {text = text.strength, icon = picture.primarySkillPower, item = 0},
}

-- The weeks that let a hero cast all spells of a school, and those in which a
-- spell of a school can bring one more.
local freeSchool: {[C.MagicWeek]: C.School} = table.freeze({
    [kind.freeFire] = C.school.fire, [kind.freeAir] = C.school.air, [kind.freeEarth] = C.school.earth,
    [kind.freeWater] = C.school.water,
})
local repeatedSchool: {[C.MagicWeek]: C.School} = table.freeze({
    [kind.repeatFire] = C.school.fire, [kind.repeatWater] = C.school.water, [kind.repeatEarth] = C.school.earth,
    [kind.repeatAir] = C.school.air,
})
-- The weeks of a single strong spell, from Implosion to Fireball. An ordinary
-- week follows each.
local function strongSpell(week: C.MagicWeek): boolean
    return week >= kind.implosion and week <= kind.fireball and week % 2 == 1
end

local function forecast(e: E.TurnStarted, _: E.TurnStartedResult)
    local game = W.game
    if not e.first or game.day == 1 or game.weekday ~= C.weekday.monday then return end
    local week = G.roll(0, kind.last)
    if week == kind.extraCasts or strongSpell(week) then
        week = G.roll(week, week + 1)
    end
    -- The published calendar excludes free schools, double summons and counterspell.
    if week == kind.summons then week = kind.startingMana end
    if freeSchool[week] or week == kind.block or week == kind.schools then
        week = kind.quiet
    end
    game.magicWeek = week
    local player = e.player
    if player and player.present then
        W.ui:message(weeks[week].text(), {weeks[week].icon, weeks[week].item})
    end
end

return table.freeze({weeks = weeks, freeSchool = freeSchool, repeatedSchool = repeatedSchool, forecast = forecast})
