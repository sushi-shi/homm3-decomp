--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local D = require("./class_adventure")
local M = require("./class_machines")
local W = require("./class_workshop")
local Magic = require("./class_magic")
local Calendar = require("./class_calendar")
local Skills = require("./career_skills")
local State = require("../api/state")
local World = require("../api/world")

local function skillSpecialty(e: E.HeroDetail, r: E.DetailNote)
    local training = T.advanced_classes.training
    local h, id = e.leader, e.subject
    local level = h.level
    local base = A.rankValue(id, h.career.skills[id])
    if id == C.skill.necromancy then base = base // 2 end
    local gain = A.percent(base, level * (if id == C.skill.estates then 5 else 3))
    local text = "{" .. e.name .. " - " .. A.lessonName(id) .. "}\n" .. A.curves[id].effect
    if id == C.skill.scouting then
        text ..= "\n" .. training.scouting({bonus = 4 * level + 75})
    elseif id == C.skill.diplomacy then
        local terms = D.appeal(h)
        text ..= "\n" .. training.diplomacy({chance = terms.probability, recruits = terms.extra + 2})
    elseif id == C.skill.navigation then
        text ..= "\n" .. training.recruitment({bonus = 3 * level})
    elseif id == C.skill.mysticism then
        text ..= "\n" .. training.empower()
    elseif id == C.skill.luck then
        text ..= "\n" .. training.luckyBlow({damage = 10 + level})
    elseif id == C.skill.sorcery or (id >= C.skill.fireMagic and id <= C.skill.earthMagic) then
        text ..= "\n" .. training.regainCast({chance = math.min(level + 9, 100)})
    elseif gain ~= 0 then
        text ..= "\n" .. training.specialtyBonus({bonus = gain})
    end
    r.text = text
    r.picture = 20
    r.item = 3 * id + 5
end

local function creatureSpecialty(e: E.HeroDetail, r: E.DetailNote)
    local training = T.advanced_classes.training
    local h, id = e.leader, e.subject
    if id == C.creature.ballista then
        r.text = if h.hero == C.hero.arlach then training.machineEfficiency({bonus = h.level + 14})
            else training.ballistaShots({shots = 1 + math.min(5, h.level // 20)})
        r.picture = 20
        r.item = 65
    elseif not G.enabled("creature_specialists") then
        local text = G.name("units", id) .. "\n"
        if id == C.creature.firebird then
            text ..= "Health +" .. tostring(math.max(0, h.level * 2 - 52))
        else
            local t = A.specialist(h.level, e.tier, e.attack, e.defense)
            text ..= "Attack +" .. tostring(t.attack) .. ", Defense +" .. tostring(t.defense)
                .. ", damage +" .. tostring(t.damage) .. ", health +" .. tostring(t.health) .. "%, speed +1."
        end
        r.text = text
        r.picture = 21
        r.item = id
    end
end

local castIntervals = {10, 0, 7, 8, 10, 16, 15, 10, 10, 13, 12, 15}

local function spellSpecialty(e: E.HeroDetail, r: E.DetailNote)
    local training = T.advanced_classes.training
    local h, id = e.leader, e.subject
    local level = h.level
    local text = "{" .. G.name("spell", id) .. "}"
    local gain = Magic.specialtyEffect(h, id)
    if gain ~= 0 then
        text ..= "\n" .. training.spellEffect({bonus = gain})
    elseif id == C.spell.resurrection or id == C.spell.animateDead then
        text ..= "\n" .. training.recoveredHealth({health = 20 * (level + h.primary[2])})
    elseif id == C.spell.titanBolt then
        text ..= "\n" .. training.criticalStrike()
    elseif h.hero == C.hero.alamar or h.hero == C.hero.thunar then
        text ..= "\n" .. training.summonedHealth({bonus = 22 + 3 * level})
    elseif id == C.spell.cure and h.hero == C.hero.uland then
        text ..= "\n" .. (if level >= 50 then training.quadrupleHealing() else training.doubleHealing())
    elseif id == C.spell.visions and A.oneOf(h.hero, {C.hero.lordHaart, C.hero.torosar, C.hero.vey, C.hero.pasis}) then
        text = training.commanderSkills({hero = e.name})
    elseif id == C.spell.fireWall or (id >= C.spell.magicArrow and id <= C.spell.deathRipple) then
        local interval = castIntervals[id - 12]
        text ..= "\n" .. training.extraCasts({casts = level // interval, levels = interval})
    else
        return
    end
    r.text = text
    r.picture = 9
    r.item = id
end

local function specialty(e: E.HeroDetail, r: E.DetailNote)
    if e.ability == 0 and e.subject >= 0 and e.subject < 28 then
        skillSpecialty(e, r)
    elseif e.ability == 1 and e.subject >= 0 and e.subject < 197 then
        creatureSpecialty(e, r)
    elseif e.ability == 2 then
        r.text = T.advanced_classes.training.production({hero = e.name, bonus = 1 + e.leader.level // 10})
    elseif e.ability == 3 and e.subject >= 0 and e.subject < 70 then
        spellSpecialty(e, r)
    end
end

local function details(e: E.HeroSheet, r: E.DetailNote)
    local training = T.advanced_classes.training
    local d, h = e.detail, e.detail.leader
    if d.topic == "specialty" then
        specialty(d, r)
    elseif d.topic == "artifact" then
        A.recipe(d.recipe, r)
    elseif d.topic == "mana" then
        r.text = training.dailyMana({hero = d.name, mana = Skills.dailyMana(assert(World.game:hero(h.hero)))})
    elseif d.topic == "luck" then
        local rank = h.career.skills[C.skill.luck]
        local luck = rank + d.amount
        if h.worn[C.item.pendantOfCourage] then luck += 3 end
        if d.grail then luck += 2 end
        for _, id in ipairs(A.sets.Fortune.items) do luck += e.career.equipped[id] end
        local odds = Magic.fortune(luck, rank, h.specialty == C.skill.luck, h.level, A.count(A.sets.Fortune, h.worn) == 4)
        r.picture = if luck > 0 then 11 elseif luck < 0 then 13 else 12
        r.text = if luck < 0 then training.badLuck({luck = luck, chance = odds.chance})
            else training.goodLuck({luck = luck, chance = odds.chance, damage = odds.power})
    elseif d.topic == "gathered" and h.career.path == A.Explorer and h.career.level == 5 then
        local text = T.advanced_classes.career.weeklyGrowth()
        for i = 0, 6 do
            text ..= "\nTier " .. tostring(i + 1) .. "   " .. tostring(d.counts[i])
        end
        r.text = text
    elseif d.topic == "diplomacy" and h.career.skills[C.skill.diplomacy] > 0 then
        local terms = D.appeal(h)
        r.text = training.recruitOffer({
            chance = terms.probability,
            troops = terms.extra + 2,
            cost = D.diplomacyPrice() * terms.rate // 100,
        })
    end
end

local function personSheet(e: E.HeroSheet, r: E.HeroSheetResult)
    if e.view == "officer" then
        A.officerBook(e.study, r.book)
    elseif e.view == "details" then
        details(e, r.detail)
    else
        A.career.sheet(e, r)
    end
end

local function personControl(e: E.HeroCommand, r: E.HeroCommandResult)
    if e.control == "skill" then
        A.necromancy(e, r)
    elseif e.control == "artifact" then
        M.inspect(e, r)
    elseif e.control == "officer" then
        A.officerStudy(e, r)
    else
        A.career.command(e, r)
    end
end

local function levelUp(e: E.HeroLevel, r: E.HeroLevelResult)
    if not e.career then return end
    if e.phase == "prepare" then
        A.prepareCareer(e, r)
    elseif e.phase == "lessons" and e.owned and not (e.setup and e.human) then
        r.action = "train"
        A.officerLesson(e, r.officer)
        W.workshopLesson(e, r.lesson)
    else
        A.career.level(e, r)
    end
end

-- Each introduction is shown once in a profile.
local overview = State.profile("advanced_classes.notice.careers", 0)
local schooling = State.profile("advanced_classes.notice.training", 0)

local function introduction(e: E.TurnStarted, _: E.TurnStartedResult)
    if World.game.day ~= 1 or not assert(e.player).present then return end
    local dragon = {C.picture.creature, C.creature.faerieDragon}
    if overview:get() == 0 and World.ui:message(T.advanced_classes.career.introduction(), dragon) then overview:set(1) end
    if schooling:get() == 0 and World.ui:message(T.advanced_classes.training.introduction(), dragon) then schooling:set(1) end
end

local resourceNames = {"Wood", "Mercury", "Ore", "Sulfur", "Crystal", "Gems", "Gold"}

local function controls(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen == "hero" then
        -- Both arrows open the artifact sets even with an empty backpack.
        r.backpackArrows = true
    elseif e.screen == "townMenu" then
        W.townServices(e, r)
    end
end

local function shortcuts(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if not e.down then return end
    local right = e.device == "right"
    if e.screen == "adventure" and right then
        if e.role == "kingdom" then
            local text = T.advanced_classes.career.resourceChanges()
            for i, name in ipairs(resourceNames) do
                text ..= "\n" .. name .. "  " .. tostring(e.stockChanges[i - 1])
            end
            r.action = "notice"
            r.popup = true
            r.notice = text
        elseif e.role == "endTurn" then
            local week = Calendar.weeks[e.magicWeek]
            if not week then return end
            r.action = "notice"
            r.allowNative = true
            r.picture = week.icon
            r.item = week.item
            r.notice = week.text()
        end
        return
    end
    if e.hero < 0 then return end
    local modified = e.shift or e.ctrl or e.alt
    local choice = -1
    if e.screen == "meeting" and e.role == "mana" then
        choice = 6
    elseif e.screen == "hero" then
        if e.device == "keyboard" then
            if e.key == "W" then choice = 0 end
            if e.key == "A" then choice = 1 end
            if e.key == "E" then choice = 8 end
            if e.key == "R" and A.enabled(A.SpellTrainer) then choice = 3 end
        elseif e.role == "spellbook" and right and A.enabled(A.SpellTrainer) then
            choice = 3
        elseif e.role == "portrait" then
            choice = if right then 1 elseif modified then -1 else 0
        elseif e.role == "name" or e.role == "classLabel" then
            A.career.inspect(e, r)
        elseif e.role == "luck" then
            choice = 5
        elseif e.role == "experienceIcon" and right then
            choice = 8
        elseif e.role == "specialty" then
            choice = 7
        elseif e.role == "backpackArrow" and right then
            choice = 9
        elseif e.role == "mana" then
            if not right and modified then r.action = "consume" else choice = 6 end
        end
    end
    if choice >= 0 then
        r.action = "career"
        r.selection = choice
    end
end

return table.freeze({
    personSheet = personSheet, personControl = personControl, levelUp = levelUp,
    introduction = introduction, controls = controls, shortcuts = shortcuts,
})
