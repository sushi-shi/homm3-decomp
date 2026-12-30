--!strict
-- The windows of Advanced Classes. The mod lays each of them out in a table of
-- its archive. Without the archive a plain message tells the same.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")

local ui = W.ui
local okay = 30722
local picture, frame = State.game("advanced_classes.picture"), State.game("advanced_classes.frame")

local function write(w: W.Window, number: number, text: string)
    local item = w:part(number)
    if item then item.text = text end
end

local function explain(w: W.Window, number: number, text: string)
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

local tracks = {A.Warrior, A.Mage, A.Explorer, A.Hunter, A.Druid, A.Battlemage}
local start = {41, 71, 91}
local skills = {
    {22, 23, 1, 19, 6, 9, 20, 10, 26, 12},
    {25, 24, 7, 8, 18, 14, 15, 16, 17, 12},
    {27, 0, 3, 2, 4, 11, 21, 13, 5, 12},
}

local function points(hero: W.Hero)
    local my = A.follow(hero)
    local w = ui:layout("class_table.txt", 270, false)
    if not w then
        ui:message(A.summary(hero, my) .. "\n\n" .. A.careerBenefits(my.path))
        return
    end
    local text, shares = T.advanced_classes.guide, my.shares
    write(w, 20, text.standing({hero = hero.name, master = my.thresholds[2], grandmaster = my.thresholds[3]}))
    for i, path in ipairs(tracks) do
        write(w, 10 + i, A.pathName[path])
        explain(w, 10 + i, A.careerBenefits(path))
        explain(w, 25 + i, A.careerBenefits(path))
    end
    local warfare = G.enabled("warfare")
    for i, row in ipairs(skills) do
        write(w, 21 + i, A.pathName[tracks[i]] .. " " .. tostring(my.points[i - 1]))
        for j, id in ipairs(row) do
            if A.careerSkill(id, warfare) ~= id then continue end
            local last = j == 10 and i > 1
            local item = if last then 59 + 2 * (i - 1) else start[i] + j - 1
            local name = A.lessonName(id)
            write(w, item, if hero:rank(id) ~= 0 then "{" .. name .. "}" else name)
            local worth = ""
            for _, value in ipairs(A.careers[id].points) do worth ..= tostring(value) .. " " end
            write(w, item + (if last then 1 else 10), worth)
        end
    end
    write(w, 21, text.careerBonuses({
        warrior = A.pathName[A.Warrior], warriorPoints = shares[0], warriorMastery = shares[3],
        mage = A.pathName[A.Mage], magePoints = shares[1], mageMastery = shares[4],
        adventurer = A.pathName[A.Explorer], adventurerPoints = shares[2], adventurerMastery = shares[5],
        levels = shares[6], badge = shares[8],
    }))
    read(w)
end

type Portrait = {file: string, icons: {number}, lessons: {string}}
local portraits: {Portrait} = {
    {file = "MWar", icons = {1, 36}, lessons = {"Training", "Critical hits"}},
    {file = "MMage", icons = {53, 70}, lessons = {"Extra cast", "Resistance"}},
    {file = "BM", icons = {53, 1, 75, 37}, lessons = {"Extra cast", "Training", "Precast", "Intimidation"}},
    {file = "MAdv", icons = {50, 58}, lessons = {"Plunder", "Horsemaster"}},
    {file = "Hunter", icons = {1, 50, 10, 21}, lessons = {"Training", "Plunder", "First shot", "Magic block"}},
    {file = "Druid", icons = {53, 63, 68, 61}, lessons = {"Extra cast", "Healing", "Resistance", "Concentration"}},
    {file = "GMWar", icons = {5, 80, 44, 52}, lessons = {"Elite troops", "Critical hits", "Retaliation", "Commander"}},
    {file = "GMMage", icons = {56, 70, 47, 55}, lessons = {"Extra cast", "Resistance", "Foresight", "Channeling"}},
    {file = "GMAdv", icons = {81, 11, 49, 43}, lessons = {"Plunder", "Landlord", "Growth", "Coordinated attack"}},
}
local specialPortraits: {[number]: string} = {[152] = "Roland.pcx", [146] = "Catherin.pcx", [74] = "Sandro.pcx"}

-- The picture of the class and those of its lessons, which the right button explains.
local function paint(w: W.Window, hero: W.Hero, path: number, level: number)
    if path == 0 then return end
    local index = path
    if level == 5 then index = if path == A.Warrior then 7 elseif path == A.Mage then 8 else 9 end
    local row = portraits[index]
    local variant = math.max(1, (if level == 5 or #row.icons > 2 then frame else picture):get())
    local file = row.file .. tostring(variant) .. (if hero.female then "w.pcx" else "m.pcx")
    local suffix = if A.enabled(A.ClassicIcons) then "C.pcx" else ".pcx"
    local large = w:part(19)
    if large then large.picture = specialPortraits[hero.id] or file end
    for i, icon in ipairs(row.icons) do
        local small = w:part(49 + i)
        if small then small.picture = "skill" .. tostring(icon) .. suffix end
        write(w, 59 + i, row.lessons[i])
    end
    for _, number in ipairs({19, 50, 51, 52, 53}) do explain(w, number, A.careerBenefits(path)) end
end

local function promotion(hero: W.Hero, path: number, level: number, heading: string)
    local w = ui:layout("adv_clas.txt", 266, false)
    if not w then
        ui:message(heading)
        return
    end
    local text = T.advanced_classes.guide
    write(w, 1, text.promoted({hero = hero.name}))
    write(w, 2, text.classAbilities())
    write(w, 3, A.careerBenefits(path))
    write(w, 4, A.title(path, level))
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
    local w = ui:layout(if W.game.rules.skills >= 10 then "her_scre2.txt" else "her_scre.txt", 667, true)
    if not w then
        ui:message(A.summary(hero, my) .. "\n\n" .. A.careerBenefits(my.path))
        return
    end
    local sums = ""
    for i = 1, 3 do sums ..= A.pathName[tracks[i]] .. " " .. tostring(my.points[i - 1]) .. "\n" end
    write(w, 20, A.title(my.path, my.level))
    write(w, 33, sums)
    paint(w, hero, my.path, my.level)
    -- The hero's own portrait opens the table of points. The right button closes.
    local face, done = w:part(45), w:part(okay)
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
    local w = ui:layout("acm_arts.txt", 570, false)
    if not w then
        while true do
            local row = ui:pick(title, names)
            if not row then return end
            ui:message(contents[row])
        end
    end
    write(w, 500, title)
    -- The table has no room for the last two sets.
    for i = 1, 19 do
        write(w, 399 + i, names[i])
        explain(w, 399 + i, contents[i])
    end
    for id = 0, 170 do
        local item, artifact = w:part(id), W.game:artifact(id)
        if item and artifact then item.help = artifact.text end
    end
    read(w)
end

type Option = {bit: number, name: () -> string, hint: () -> string}

local function classChoices(): {Option}
    local text = T.advanced_classes.guide
    return {
        {bit = A.SpellTrainer, name = text.spellTrainer, hint = text.spellTrainerHint},
        {bit = 0, name = text.tenSkills, hint = text.tenSkillsHint},
        {bit = A.EasierClasses, name = text.easierClasses, hint = text.easierClassesHint},
        {bit = A.ClassicIcons, name = text.classicIcons, hint = text.classicIconsHint},
        {bit = A.UndeadChoices, name = text.chooseUndead, hint = text.chooseUndeadHint},
        {bit = A.ShortSpells, name = text.shorterSpells, hint = text.shorterSpellsHint},
        {bit = A.ChooseCareer, name = text.chooseCareer, hint = text.chooseCareerHint},
        {bit = A.OpenMastery, name = text.openMastery, hint = text.openMasteryHint},
        {bit = A.OpenMastery, name = text.classMastery, hint = text.classMasteryHint},
        {bit = A.Deployment, name = text.tactics, hint = text.tacticsHint},
        {bit = A.WeakOfficers, name = text.weakerCommanders, hint = text.weakerCommandersHint},
        {bit = A.ClassicDiplomacy, name = text.classicDiplomacy, hint = text.classicDiplomacyHint},
    }
end

-- Nothing without the layout. The game shows a plain list of the flags then.
local function askOptions(before: number): number?
    local w = ui:layout("gameop.txt", 271, false)
    if not w then return nil end
    local text, choices = T.advanced_classes.guide, classChoices()
    for i, choice in ipairs(choices) do
        local shown = w:part(i)
        if shown then
            shown.picture = "Opt_" .. tostring(i) .. ".pcx"
            shown.hint = choice.hint()
            shown.help = choice.hint()
        end
        write(w, 19 + i, choice.name())
        local mark = w:part(39 + i)
        if mark then mark.clickable = true end
    end
    write(w, 60, text.title())
    local done, value = w:part(okay), before
    if done then done.hint = text.beginHint() end
    while true do
        for i, choice in ipairs(choices) do
            -- Ten skills mirrors the selected limit. The two mastery choices
            -- show opposite states of the same switch.
            local on = bit32.btest(value, choice.bit)
            if i == 2 then on = W.game.rules.skills >= 10 elseif i == 9 then on = not on end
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

local function preferences(e: E.Preferences, r: E.PreferencesResult)
    if e.stage == "applied" then
        W.game.rules.tacticsPhase = A.enabled(A.Deployment)
        if bit32.btest(bit32.bxor(e.original, e.value), A.SpellTrainer) then
            local item = C.item
            for _, id in ipairs({item.collarOfConjuring, item.ringOfConjuring, item.capeOfConjuring, item.ringOfTheMagi}) do
                r.describe[id] = true
            end
        end
        return
    elseif e.stage == "ask" then
        local value = askOptions(e.value)
        if value then
            r.answered = true
            r.value = value
        end
        return
    end
    r.title = T.advanced_classes.guide.title()
    local mask, row = 0, 0
    for _, option in ipairs(classChoices()) do
        if option.bit ~= 0 and not bit32.btest(mask, option.bit) then
            r.flags[row].bit = option.bit
            r.flags[row].label = option.name()
            mask = bit32.bor(mask, option.bit)
            row += 1
        end
    end
end

return table.freeze({
    points = points, promotion = promotion, class = classPage, sets = collections, preferences = preferences,
})
