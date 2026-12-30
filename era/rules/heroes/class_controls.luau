--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local Classes = require("./officer_classes")
local D = require("./class_adventure")
local M = require("./class_machines")
local W = require("./class_workshop")
local Magic = require("./class_magic")
local Bonuses = require("./class_bonuses")
local Calendar = require("./class_calendar")
local Windows = require("./class_windows")
local Mornings = require("./class_mornings")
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
        local text, hero = T.advanced_classes.career.weeklyGrowth(), assert(World.game:hero(h.hero))
        for tier = 1, 7 do
            text ..= "\nTier " .. tostring(tier) .. "   " .. tostring(Mornings.gathered(hero, tier))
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
    if e.view == "details" then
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
    else
        A.career.command(e, r)
        if e.interactive and r.action == "advance" and r.career.promoted then
            Windows.promotion(assert(World.game:hero(e.hero)), r.career.path, r.career.level, r.career.heading)
        end
    end
end

local function levelUp(e: E.HeroLevel, r: E.HeroLevelResult)
    if not e.career then return end
    if e.phase == "prepare" then
        A.prepareCareer(e, r)
    elseif e.phase == "lessons" and e.owned and not (e.setup and e.human) then
        r.action = "train"
        local hero = World.game:hero(e.hero)
        if hero and not e.human then Classes.lesson(hero, e.level) end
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
-- What a player had on the evening before.
local stock: {State.Saved<World.Player>} = {}
for i = 1, #resourceNames do stock[i] = State.player("advanced_classes.stock" .. i) end

local function evening(e: E.TurnEnded, _: E.TurnEndedResult)
    local player = e.player
    if not player then return end
    for i = 1, #resourceNames do stock[i]:set(player, player:resource(i - 1)) end
end

local function stockChanges(e: E.Clicked, r: E.ClickedResult)
    local player = e.player
    if not player then return end
    local text = T.advanced_classes.career.resourceChanges()
    for i, name in ipairs(resourceNames) do
        text ..= "\n" .. name .. "  " .. tostring(player:resource(i - 1) - stock[i]:get(player))
    end
    r.handled = true
    World.ui:popup(text)
end

-- The week comes first, then what the game says about the button.
local function weekNote(_: E.Clicked, _r: E.ClickedResult)
    local week = Calendar.weeks[World.game.magicWeek]
    if week then World.ui:message(week.text(), {week.icon, week.item}) end
end

-- "points", "class", "sets" and "bonuses" are windows of these rules, the others of the engine.
local function show(hero: World.Hero, page: string, popup: boolean): boolean
    if page == "points" then
        Windows.points(hero)
    elseif page == "sets" then
        Windows.sets()
    elseif page == "bonuses" then
        return Bonuses.open(hero)
    elseif page == "class" then
        if not hero:open("review", false) then return false end
        Windows.class(hero)
    else
        return hero:open(page, popup)
    end
    return true
end

local function heroPage(e: E.Clicked, r: E.ClickedResult)
    local hero, item, right = e.hero, e.item, e.right
    if not hero then return end
    local modified = e.shift or e.ctrl or e.alt
    local page: string? = nil
    if item == "mana" then
        if e.screen == "hero" and not right and modified then
            r.handled = true
            return
        end
        page = "mana"
    elseif e.screen ~= "hero" then
        return
    elseif item == "luck" or item == "specialty" then
        page = item
    elseif item == "portrait" then
        if right then page = "class" elseif not modified then page = "points" end
    elseif not right then
        return
    elseif item == "name" or item == "classLabel" then
        page = "title"
    elseif item == "spellbook" then
        if A.enabled(A.SpellTrainer) then page = "study" end
    elseif item == "experienceIcon" then
        page = "bonuses"
    elseif item == "backpackArrow" then
        page = "sets"
    end
    if page and show(hero, page, right) then r.handled = true end
end

local keyPages: {[number]: string} = {
    [C.key.w] = "points", [C.key.a] = "class", [C.key.e] = "bonuses", [C.key.r] = "study",
}
local function heroKey(e: E.KeyPressed, r: E.KeyPressedResult)
    local hero, page = e.hero, keyPages[e.key]
    if not hero or not page or (page == "study" and not A.enabled(A.SpellTrainer)) then return end
    if show(hero, page, false) then r.handled = true end
end

return table.freeze({
    personSheet = personSheet, personControl = personControl, levelUp = levelUp,
    introduction = introduction, townServices = W.townServices,
    evening = evening, stockChanges = stockChanges, weekNote = weekNote, heroPage = heroPage, heroKey = heroKey,
})
