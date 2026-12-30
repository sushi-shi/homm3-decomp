--!strict
-- The windows of Advanced Classes. The mod lays each of them out in a table of
-- its archive. Without the archive a plain message tells the same.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Options = require("../api/options")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Gear = require("./career_gear")
local Layout = require("./career_layouts")

local ui = W.ui
local skill = C.skill
local okay = Layout.button.okay
local picture, frame = State.game("advanced_classes.picture"), State.game("advanced_classes.frame")

-- The items of the windows, by their numbers in the files. Of several in a row
-- it is the first one.
export type PointsItem = number
local pointsItem = table.freeze({
    path = 11, standing = 20, bonuses = 21, total = 22, benefits = 26, warriorSkill = 41, lastMageSkill = 61,
    lastExplorerSkill = 63, mageSkill = 71, explorerSkill = 91,
})
export type PortraitItem = number
local portraitItem = table.freeze({
    portrait = 19, firstLesson = 50, secondLesson = 51, thirdLesson = 52, fourthLesson = 53, lessonName = 60,
})
export type PromotionItem = number
local promotionItem = table.freeze({heading = 1, abilities = 2, benefits = 3, title = 4})
export type ClassItem = number
local classItem = table.freeze({title = 20, points = 33, face = 45})
export type SetsItem = number
local setsItem = table.freeze({artifact = 0, set = 400, title = 500})
export type OptionsItem = number
local optionsItem = table.freeze({option = 1, name = 20, mark = 40, title = 60})

local function write(w: W.Window, number: C.Control, text: string)
    local item = w:part(number)
    if item then item.text = text end
end

local function explain(w: W.Window, number: C.Control, text: string)
    local item = w:part(number)
    if item then item.help = text end
end

-- Until the player is done with it.
local function read(w: W.Window)
    local done = w:part(okay)
    local item: W.Item?
    repeat item = w:wait() until not item or item == done
    w:close()
end

local tracks: {A.Path} = {A.path.warrior, A.path.mage, A.path.explorer, A.path.hunter, A.path.druid, A.path.battlemage}
local start: {PointsItem} = {pointsItem.warriorSkill, pointsItem.mageSkill, pointsItem.explorerSkill}
-- The skills that the hero has stand in the color of their track.
local learned = {"{~Red}", "{~DodgerBlue}", "{~LimeGreen}"}
local skills: {{C.Skill}} = {
    {
        skill.offense, skill.armorer, skill.archery, skill.tactics, skill.leadership, skill.luck,
        skill.artillery, skill.ballistics, skill.resistance, skill.necromancy
    }, {
        skill.sorcery, skill.intelligence, skill.wisdom, skill.mysticism, skill.scholar, skill.fireMagic,
        skill.airMagic, skill.waterMagic, skill.earthMagic, skill.necromancy
    }, {
        skill.firstAid, skill.pathfinding, skill.scouting, skill.logistics, skill.diplomacy, skill.eagleEye,
        skill.learning, skill.estates, skill.navigation, skill.necromancy
    },
}

local function points(hero: W.Hero)
    local my = A.follow(hero)
    local w = ui:layout("class_table.txt", Layout.dialog.points, false)
    if not w then
        ui:message(A.summary(hero, my) .. "\n\n" .. A.careerBenefits(my.path))
        return
    end
    local text, shares = T.advanced_classes.guide, my.shares
    write(w, pointsItem.standing, text.standing({hero = hero.name}))
    -- From `pointsItem.path` and `pointsItem.benefits` on.
    for i, path in ipairs(tracks) do
        write(w, 10 + i, A.pathName[path])
        explain(w, 10 + i, A.careerBenefits(path))
        explain(w, 25 + i, A.careerBenefits(path))
    end
    local warfare = G.enabled("warfare")
    -- The totals from `pointsItem.total` on. The last skills of the Mage and the Explorer stand apart.
    for i, row in ipairs(skills) do
        write(w, 21 + i, A.pathName[tracks[i]] .. " " .. tostring(my.points[i - 1]))
        for j, id in ipairs(row) do
            if A.careerSkill(id, warfare) ~= id then continue end
            local last = j == 10 and i > 1
            local item = if last then 59 + 2 * (i - 1) else start[i] + j - 1
            local name = A.lessonName(id)
            write(w, item, if hero:rank(id) ~= 0 then learned[i] .. name .. "{~}" else name)
            local worth = ""
            for _, value in ipairs(A.careers[id].points) do worth ..= tostring(value) .. " " end
            write(w, item + (if last then 1 else 10), worth)
        end
    end
    write(w, pointsItem.bonuses, text.careerBonuses({
        master = my.thresholds[A.threshold.master], grandmaster = my.thresholds[A.threshold.grandmaster],
        warriorPoints = shares[A.share.warriorPoints], magePoints = shares[A.share.magePoints],
        adventurerPoints = shares[A.share.explorerPoints], warriorMastery = shares[A.share.warriorMastery],
        mageMastery = shares[A.share.mageMastery], adventurerMastery = shares[A.share.explorerMastery],
        levels = shares[A.share.levels], badge = shares[A.share.badge],
    }))
    read(w)
end

-- How a class looks. One track has a second picture for a Grandmaster.
export type Look = number
local look = table.freeze({
    warrior = 1, mage = 2, battlemage = 3, explorer = 4, hunter = 5, druid = 6, grandWarrior = 7, grandMage = 8,
    grandExplorer = 9,
})
type Portrait = {file: string, icons: {C.Amount}, lessons: {string}}
local portraits: {[Look]: Portrait} = {
    {file = "MWar", icons = {1, 36}, lessons = {"Training", "Critical hits"}},
    {file = "MMage", icons = {53, 70}, lessons = {"Extra cast", "Resistance"}},
    {file = "BM", icons = {53, 1, 75, 37}, lessons = {"Extra cast", "Training", "Precast", "Intimidation"}},
    {file = "MAdv", icons = {50, 58}, lessons = {"Plunder", "Horsemaster"}},
    {file = "Hunter", icons = {1, 50, 10, 21}, lessons = {"Training", "Plunder", "First shot", "Magic block"}},
    {file = "Druid", icons = {53, 63, 68, 61}, lessons = {"Extra cast", "Healing", "Resistance", "Concentration"}},
    {file = "GMWar", icons = {5, 80, 44, 52}, lessons = {"Elite troops", "Critical hits", "Retaliation", "Commander"}},
    {file = "GMMage", icons = {56, 70, 47, 55}, lessons = {"Extra cast", "Resistance", "Foresight", "Channeling"}},
    {file = "GMAdv", icons = {81, 11, 49, 43}, lessons = {"Plunder", "Landlord", "Growth", "Unified attack"}},
}
local specialPortraits: {[C.Hero]: string} = {
    [C.hero.roland] = "Roland.pcx", [C.hero.catherine] = "Catherin.pcx", [C.hero.sandro] = "Sandro.pcx"
}

-- The picture of the class and those of its lessons, which the right button explains.
local function paint(w: W.Window, hero: W.Hero, path: A.Path, level: C.Mastery)
    if path == 0 then return end
    local index: Look = path
    if level == C.mastery.grandmaster then
        index = if path == A.path.warrior then look.grandWarrior
            elseif path == A.path.mage then look.grandMage else look.grandExplorer
    end
    local row = portraits[index]
    local variant = math.max(1, (if level == C.mastery.grandmaster or #row.icons > 2 then frame else picture):get())
    local file = row.file .. tostring(variant) .. (if hero.female then "w.pcx" else "m.pcx")
    local suffix = if A.enabled(A.choice.classicIcons) then "C.pcx" else ".pcx"
    local large = w:part(portraitItem.portrait)
    if large then large.picture = specialPortraits[hero.id] or file end
    -- From `portraitItem.firstLesson` and `portraitItem.lessonName` on.
    for i, icon in ipairs(row.icons) do
        local small = w:part(49 + i)
        if small then small.picture = "skill" .. tostring(icon) .. suffix end
        write(w, 59 + i, row.lessons[i])
    end
    for _, number in ipairs({
        portraitItem.portrait, portraitItem.firstLesson, portraitItem.secondLesson, portraitItem.thirdLesson,
        portraitItem.fourthLesson
    }) do explain(w, number, A.careerBenefits(path)) end
end

local function promotion(hero: W.Hero, path: A.Path, level: C.Mastery, heading: string)
    local w = ui:layout("adv_clas.txt", Layout.dialog.promotion, false)
    if not w then
        ui:message(heading)
        return
    end
    local text = T.advanced_classes.guide
    write(w, promotionItem.heading, text.promoted({hero = hero.name}))
    write(w, promotionItem.abilities, text.classAbilities())
    write(w, promotionItem.benefits, A.careerBenefits(path))
    write(w, promotionItem.title, A.title(path, level))
    paint(w, hero, path, level)
    read(w)
end

local function classPage(hero: W.Hero)
    local my = A.follow(hero)
    -- The hero screen may show a stack that is about to be split.
    ui:refresh()
    if my.path == 0 then
        ui:message(A.summary(hero, my))
        return
    end
    local w = ui:layout(if W.game.rules.skills >= 10 then "her_scre2.txt" else "her_scre.txt", Layout.dialog.class, true)
    if not w then
        ui:message(A.summary(hero, my) .. "\n\n" .. A.careerBenefits(my.path))
        return
    end
    local sums = ""
    for i = 1, 3 do sums ..= A.pathName[tracks[i]] .. " " .. tostring(my.points[i - 1]) .. "\n" end
    write(w, classItem.title, A.title(my.path, my.level))
    write(w, classItem.points, sums)
    paint(w, hero, my.path, my.level)
    -- The hero's own portrait opens the table of points. The right button closes.
    local face, done = w:part(classItem.face), w:part(okay)
    if face then
        face.x, face.y, face.width, face.height = 19, 19, 58, 64
        face.clickable = true
        face.inspectable = true
    end
    while true do
        local item = w:wait()
        if not item or item == done then break end
        if item ~= face then continue end
        if w.right then break end
        if not (ui:pressed(C.key.control) or ui:pressed(C.key.leftShift) or ui:pressed(C.key.rightShift)
            or ui:pressed(C.key.alt)) then points(hero) end
    end
    w:close()
end

local sets = A.sets
local collectionOrder = {
    sets.Fortune, sets.Veil, sets.Dragon, sets.Orbs, sets.Eagle, sets.Angels, sets.Honor, sets.Diplomats,
    sets.Light, sets.Tomes, sets.Pegasus, sets.Dark, sets.Basilisk, sets.Magus, sets.Traveler, sets.Soldier,
    sets.Battle, sets.Devil, sets.Glass, sets.Titan, sets.Magi,
}

local function collections()
    local title = T.advanced_classes.guide.artifactSets()
    local names, contents: {string} = {}, {}
    for i, set in ipairs(collectionOrder) do
        local text = "{" .. set.name .. "}"
        for _, id in ipairs(set.items) do text ..= "\n" .. G.name("artifact", id) end
        names[i] = set.name
        contents[i] = text
    end
    local w = ui:layout("acm_arts.txt", Layout.dialog.artifactSets, false)
    if not w then
        local row = ui:pick(title, names)
        while row do
            ui:message(contents[row])
            row = ui:pick(title, names)
        end
        return
    end
    write(w, setsItem.title, title)
    -- From `setsItem.set` on. The table has no room for the last two sets.
    for i = 1, 19 do
        write(w, 399 + i, names[i])
        explain(w, 399 + i, contents[i])
    end
    for id = 0, C.item.last do
        local item, artifact = w:part(id), W.game:artifact(id)
        if item and artifact then item.help = artifact.description end
    end
    read(w)
end

type Option = {bit: A.Choice, name: () -> string, hint: () -> string}

local function classChoices(): {Option}
    local text = T.advanced_classes.guide
    return {
        {bit = A.choice.spellTrainer, name = text.spellTrainer, hint = text.spellTrainerHint},
        {bit = 0, name = text.tenSkills, hint = text.tenSkillsHint},
        {bit = A.choice.easierClasses, name = text.easierClasses, hint = text.easierClassesHint},
        {bit = A.choice.classicIcons, name = text.classicIcons, hint = text.classicIconsHint},
        {bit = A.choice.undeadChoices, name = text.chooseUndead, hint = text.chooseUndeadHint},
        {bit = A.choice.shortSpells, name = text.shorterSpells, hint = text.shorterSpellsHint},
        {bit = A.choice.chooseCareer, name = text.chooseCareer, hint = text.chooseCareerHint},
        {bit = A.choice.openMastery, name = text.openMastery, hint = text.openMasteryHint},
        {bit = A.choice.openMastery, name = text.classMastery, hint = text.classMasteryHint},
        {bit = A.choice.deployment, name = text.tactics, hint = text.tacticsHint},
        {bit = A.choice.weakOfficers, name = text.weakerCommanders, hint = text.weakerCommandersHint},
        {bit = A.choice.classicDiplomacy, name = text.classicDiplomacy, hint = text.classicDiplomacyHint},
    }
end

-- The seventh name and picture of the mod's table stand over the eighth mark
-- and the other way round. The marks have the order of the choices.
local over: {C.Row} = {1, 2, 3, 4, 5, 6, 8, 7, 9, 10, 11, 12}

-- The choices without a switch of their own, by their places in the list.
local tenSkills, classMastery = 2, 9

-- Nothing without the layout. The options are a plain list then.
local function askOptions(before: number): number?
    local w = ui:layout("gameop.txt", Layout.dialog.options, false)
    if not w then return nil end
    local text, choices = T.advanced_classes.guide, classChoices()
    -- From `optionsItem.name` and `optionsItem.mark` on.
    for i, choice in ipairs(choices) do
        local shown = w:part(over[i])
        if shown then
            shown.picture = "Opt_" .. tostring(over[i]) .. ".pcx"
            shown.hint = choice.hint()
            shown.help = choice.hint()
        end
        write(w, 19 + over[i], choice.name())
        local mark = w:part(39 + i)
        if mark then mark.clickable = true end
    end
    write(w, optionsItem.title, text.title())
    local done, value = w:part(okay), before
    if done then done.hint = text.beginHint() end
    while true do
        for i, choice in ipairs(choices) do
            -- Ten skills mirrors the selected limit. The two mastery choices
            -- show opposite states of the same switch.
            local on = bit32.btest(value, choice.bit)
            if i == tenSkills then on = W.game.rules.skills >= 10 elseif i == classMastery then on = not on end
            local mark = w:part(39 + i)
            if mark then mark.frame = if on then 1 else 0 end
        end
        local item = w:wait()
        if not item or item == done then break end
        for i, choice in ipairs(choices) do
            if item == w:part(39 + i) then value = bit32.bxor(value, choice.bit) end
        end
    end
    w:close()
    return value
end

local function options(_: E.SetupReady, _r: E.SetupReadyResult)
    local rows: {Options.Option}, mask = {}, 0
    for _, option in ipairs(classChoices()) do
        if option.bit ~= 0 and not bit32.btest(mask, option.bit) then
            table.insert(rows, {bit = option.bit, label = option.name()})
            mask = bit32.bor(mask, option.bit)
        end
    end
    A.options.choose(T.advanced_classes.guide.title(), rows, askOptions)
    Gear.retell()
end

local function loaded(_: E.Ready, _r: E.ReadyResult) Gear.retell() end

return table.freeze({
    points = points, promotion = promotion, class = classPage, sets = collections, options = options, loaded = loaded,
})
