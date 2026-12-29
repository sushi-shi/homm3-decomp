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
--@script 80
--@option always
-- Advanced Classes 1.11 by Perry R. and contributors. See the launcher for options.
local api = require("./api")
local travel = require("./ac_travel")
local mastery = require("./ac_mastery")
local weeks = require("./ac_weeks")
local calendar = require("./calendar")
local specialists = require("./ac_specialties")
local casting = require("./ac_casting")
local magic = require("./ac_magic")
local explore = require("./ac_exploration")
local relics = require("./ac_relics")
local days = require("./ac_days")
local workshop = require("./ac_workshop")
local masters = require("./ac_workshop_menu")
local unit = require("./ac_officer_combat")
local officers = require("./ac_officers")
local blast = require("./ac_spell_hits")
local descriptions = require("./ac_spell_texts")
local bonuses = require("./ac_bonus_table")
local say = require("./text_ac_advanced_classes_skills").say
local combat = require("./ac_combat")
local stage = require("./ac_stage")
local hits = require("./ac_hits")
local potency = require("./ac_spell_damage")
local journey = require("./ac_adventure")
local growth = require("./ac_growth")
local classWindows = require("./ac_class_windows")
local rates = require("./ac_rates")
local luck = require("./ac_luck")
local talents = require("./ac_talents")
local ids = require("./ids")

local function scenario(_: api.Scenario, r: api.ScenarioResult)
    r.advanced=true
    -- 4605318: six points of morale count, 3% each. Bad morale is likelier too.
    r.moraleTop,r.moraleRoll,r.badMoraleRoll=6,33,10
    r.disableEagleEye=false
end

local function heroSheet(e: api.HeroSheet, r: api.HeroSheetResult, flags: number)
    if e.view=="officer" then unit.sheet(e,r)
    elseif e.view=="details" then
        if e.detail.topic=="artifact" then relics.list(e.detail.recipe,r.detail)
        elseif e.detail.topic=="specialty" then talents.talent(e.detail,r.detail)
        else luck.sheet(e,r.detail,flags) end
    else
        growth.sheet(e,r,flags)
    end
end

local function spellBook(e: api.SpellBook,r: api.SpellBookResult,flags: number)
    if e.view=="study" then casting.study(e,r,flags)
    elseif e.view=="summary" or e.view=="target" then blast.castNote(e,r)
    else descriptions.write(e,r,flags) end
end

local function battleCast(e: api.BattleCast, r: api.BattleCastResult, flags: number)
    if e.step=="setup" then casting.forces(e,r,flags)
    elseif e.step=="visible" then weeks.gifts(e,r)
    elseif e.step=="quantity" then casting.summon(e,r,flags,false)
    elseif e.step=="watch" then luck.eagle(e,r)
    elseif e.step=="summon" then mastery.call(e,r)
    elseif e.step=="boost" then casting.pulse(e,r.bonus)
    else casting.order(e,r,flags) end
end

local function heroCommand(e: api.HeroCommand, r: api.HeroCommandResult, flags: number)
    if e.control=="officer" then unit.study(e,r)
    elseif e.control=="artifact" then workshop.inspect(e,r)
    elseif e.control=="skill" then rates.undead(e,r,flags)
    else growth.command(e,r,flags) end
end

-- 101 to 125 two messages, each one only once for all games.
local function greeting(e: api.Greeting, r: api.GreetingResult)
    for i,key in {"AC_Misc.First_Time","AC_Misc.First_Time2"} do
        if not e.shown[i-1] then r.text[i-1]=say(key) end
    end
end

local function machine(e: api.Creature, r: api.CreatureResult)
    if e.id==146 then
        r.attack,r.minDamage,r.maxDamage=6,3,5
    elseif e.id==147 or e.id==148 then
        r.hitPoints,r.cost[ids.resource.gold]=150,1000
    end
end

local function screen(e: api.ScreenCommand, r: api.ScreenCommandResult, flags: number)
    if not e.down then return end
    if e.screen == "adventure" then
        if e.device ~= "right" then return end
        if e.role == "kingdom" then
            r.action, r.popup, r.notice = "notice", true, travel.report(e.stockChanges)
        elseif e.role == "endTurn" then
            -- 29840: the help of the game for End Turn follows.
            r.action, r.allowNative = "notice", true
            r.notice, r.picture, r.item = weeks.message(e.magicWeek)
        end
        return
    end
    if e.hero < 0 then return end
    if e.screen == "meeting" and e.role == "mana" then
        r.action, r.selection = "career", 6
        return
    end
    if e.screen ~= "hero" then return end
    local modified = e.shift or e.alt or e.ctrl
    local select = -1
    if e.device == "keyboard" then
        if e.key == "W" then select = 0
        elseif e.key == "A" then select = 1
        elseif e.key == "E" then select = 8
        elseif e.key == "R" and bit32.btest(flags, 1) then select = 3 end
    elseif e.role == "spellbook" and e.device == "right" then
        select = 3
    elseif e.role == "portrait" then
        if e.device == "right" then select = 1
        elseif not modified then select = 0 end
    elseif (e.role == "name" or e.role == "classLabel") and e.device == "right" then
        select = 4
    elseif e.role == "luck" then
        select = 5
    elseif e.role == "experienceIcon" and e.device == "right" then
        select = 8
    elseif e.role == "specialty" then
        select = 7
    elseif e.role == "backpackArrow" and e.device == "right" then
        -- Both arrows open the artifact sets table.
        select = 9
    elseif e.role == "mana" then
        -- 7494 answers a left click without Shift, Alt or Ctrl only.
        if e.device == "left" and modified then r.action = "consume" else select = 6 end
    end
    if select >= 0 then r.action, r.selection = "career", select end
end

local function quote(e: api.AdventureQuote, r: api.AdventureQuoteResult)
    if not e.classes then return end
    journey.chest(e,r)
    travel.plunder(e,r)
end

local function damage(e: api.BattleDamage, r: api.BattleDamageResult, flags: number)
    if e.hit.step=="correction" then r.damage=blast.hit(e.hit,r.damage,flags,r)
    elseif e.hit.step=="secondary" then workshop.blow(e,r)
    elseif e.hit.step=="ward" then mastery.ward(e,r)
    elseif e.hit.step=="shield" then mastery.reflect(e,r)
    elseif e.hit.step=="burn" then mastery.burn(e,r)
    elseif e.hit.step=="reaction" then mastery.blow(e,r) end
end

local function estimate(e: api.BattleEstimate, r: api.BattleEstimateResult, flags: number)
    if e.hit.step=="quantity" then casting.summon(e,r,flags,true)
    elseif e.hit.step=="correction" then r.damage=blast.hit(e.hit,r.damage,flags,nil)
    elseif e.hit.step=="study" then r.help=unit.preview(e.hit,flags)
    elseif e.hit.step=="chance" then blast.guard(e,r)
    elseif e.hit.step=="fortune" then luck.strike(e,r)
    elseif e.hit.step=="artillery" then luck.artillery(e,r) end
end

local function level(e: api.HeroLevel, r: api.HeroLevelResult)
    if not e.career then return end
    if e.phase == "prepare" then
        growth.level(e, r)
    elseif e.phase == "lessons" and e.owned and not (e.setup and e.human) then
        r.action = "train"
        officers.lesson(e, r)
        workshop.lesson(e, r.lesson)
    elseif e.phase == "learned" and e.started then
        r.action = "review"
    end
end

local function action(e: api.BattleAction, r: api.BattleActionResult)
    hits.action(e,r)
    workshop.action(e,r)
end

local function strike(e: api.BattleStrike, r: api.BattleStrikeResult, flags: number)
    if e.stage == "after" and e.step == 6 then mastery.crush(e,r) end
    hits.after(e,r,flags)
end

return {
    onBattleAction=api.at(550,action), onBattleStrike=api.at(600,strike),
    onBattleDamage=api.at(0,damage), onBattleEstimate=api.at(0,estimate),
    onTimeMarket=travel.time, onAdventureQuote=api.at(100,quote),
    onTurn=api.at(1700,calendar.magic(weeks.message)),
    onChampion=specialists.champion, onCreatureSpecialty=specialists.creature, onHeroPreset=specialists.preset,
    onSpellDefinition=magic.spell, onSpellShare=potency.spell,
    onSpellBook=spellBook, onBonusTable=bonuses.write, onGreeting=greeting,
    onScoutStep=explore.scout, onCareerDay=days.day, onBattlePrize=days.prize,
    onEquipment=relics.equipment, onArtifact=relics.artifact,
    onScreenControls=masters.menu, onTownCommand=api.at(550, masters.command),
    onStackDescription=workshop.describeStack, onBattleDeploy=api.at(550, workshop.field),
    onCommanderStats=api.at(370,unit.training), onOfficerSpell=unit.spell,
    onOfficerCareer=officers.career, onOfficerGrowth=officers.growth, onOfficerMenu=officers.menu,
    onOfficerSecret=officers.secret, onOfficerAura=unit.aura,
    onHit=hits.hit, onHitStart=hits.start, onHitOver=hits.over,
    onHitPrize=hits.prize,
    onBattleTraining=combat.training, onBattleStage=stage.stage,
    onAdventureEnter=api.at(100,journey.enter), onAdventureEnd=api.at(1000,journey.visit), onNobility=journey.noble,
    onBattleReward=api.at(550,journey.reward),
    onSkillRules=rates.rates, onTerrainCost=rates.costs, onManaRecovery=rates.recover,
    onMapScan=rates.scan, onMapSite=rates.setup,
    onBattleCast=api.at(550,battleCast),
    onScenario=scenario, onCreature=machine, onScreenCommand=api.at(100, screen),
    onHeroTemplate=growth.template, onDescription=growth.describe,
    onWindow=classWindows.onWindow, onHeroSheet=heroSheet, onHeroCommand=heroCommand,
    onHeroLevel=api.at(550, level),
}
