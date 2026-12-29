--!strict
--@setting 0
--@disables wog_magic_mushrooms wog_hidden_skills wog_artillery wog_estates_i wog_estates_ii
--@disables wog_learning_i wog_first_aid wog_field_hospital wog_mysticism wog_pathfinding
--@disables wog_resistance_ii wog_scouting_ii wog_sorcery_ii wog_armorer wog_tactics
--@disables wog_commander_gear wog_warfare wog_espionage wog_artifact_boost wog_enhanced_artifacts
--@disables wog_war_machines_1 wog_war_machines_2 wog_war_machines_3 wog_specialization wog_enhanced_commanders
--@disables es_buckler es_remagic es_creature_specialists es_health_artifacts es_necromancy es_misfortune
--@disables es_monster_resources es_monster_artifacts es_elemental_suppression es_medicine es_mana_recovery
--@disables es_mortal_heroes es_critical_sorcery es_economy
-- Advanced Classes 1.1 by Perry R. and contributors. See the launcher for options.
local api = require("./api")
local travel = require("./ac_travel")
local mastery = require("./ac_mastery")
local weeks = require("./ac_weeks")
local specialists = require("./ac_specialties")
local magic = require("./ac_magic")
local explore = require("./ac_exploration")
local relics = require("./ac_relics")
local workshop = require("./ac_workshop")
local unit = require("./ac_officer_combat")
local officers = require("./ac_officers")
local combat = require("./ac_combat")
local journey = require("./ac_adventure")
local growth = require("./ac_growth")
local rates = require("./ac_rates")
local keys = require("./keys")
local ids = require("./ids")

local function scenario(_: api.Scenario, r: api.ScenarioResult)
    r.advanced=true
    r.moraleMin,r.moraleMax=-10,6
    r.disableEagleEye=false
end

local function machine(e: api.Creature, r: api.CreatureResult)
    if e.id==146 then
        r.attack,r.minDamage,r.maxDamage=6,3,5
    elseif e.id==147 or e.id==148 then
        r.hitPoints,r.cost[ids.resource.gold]=150,1000
    end
end

local function screen(e: api.ScreenInput, r: api.ScreenInputResult)
    if not e.down then return end
    if e.screen=="adventure" then
        if e.device~="right" then return end
        if e.widget==3 then
            r.consume,r.notice=true,travel.report(e.stockChanges)
        elseif e.widget==12 then
            r.consume,r.notice=true,weeks.message(e.magicWeek)
        end
        return
    end
    if e.hero<0 or e.screen~="hero" then return end
    local select=-1
    if e.device=="keyboard" then
        if e.key==keys.W then select=0
        elseif e.key==keys.A then select=1
        elseif e.key==keys.E then select=2
        elseif e.key==keys.R then select=3 end
    elseif e.widget==19 and e.device=="right" then
        select=3
    elseif e.widget==45 and not e.shift and not e.alt and not e.ctrl then
        select=if e.device=="right" then 1 else 0
    end
    if select>=0 then r.action,r.selection="career",select end
end

return {
    onTimeMarket=travel.time, onPlunder=travel.plunder, onBankMedal=travel.medal,
    onSpellImpact=mastery.impact, onEnchantedBlow=mastery.blow,
    onMagicWeek=weeks.forecast,
    onChampion=specialists.champion, onCreatureSpecialty=specialists.creature, onHeroStart=specialists.start, onSpellContinuation=specialists.continuation,
    onSpell=magic.spell, onGrimoire=magic.book, onSpellLesson=magic.lesson,
    onScoutStep=explore.scout, onWeeklyGear=explore.weekly,
    onEnsemble=relics.ensemble, onRelicReward=relics.reward, onArtifact=relics.artifact,
    onTownMenu=workshop.townMenu, onTownCommand=workshop.townCommand,
    onImprovement=workshop.trade, onEquipmentCare=workshop.care, onMachineImpact=workshop.impact, onTreatment=workshop.treat, onMachineTravel=workshop.travel,
    onOfficerStudy=unit.study, onOfficerTraining=unit.training, onOfficerStrike=unit.strike, onOfficerDefense=unit.defense, onOfficerSpell=unit.spell,
    onOfficerCareer=officers.career,
    onBattleTraining=combat.training,
    onCareerVisit=journey.visit, onNobility=journey.noble, onSkillLoot=journey.loot,
    onCareerRates=rates.rates, onTerrainCost=rates.costs, onEstatePile=rates.pile,
    onScenario=scenario, onCreature=machine, onScreenInput=screen,
    onHeroTemplate=growth.template, onDescription=growth.describe, onSkillStudy=growth.study,
    onCareerReview=growth.review, onCareerLevel=growth.level,
}
