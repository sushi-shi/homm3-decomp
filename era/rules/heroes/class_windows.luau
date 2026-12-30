--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local World = require("../api/world")
local A = require("./class_traits")
local P = require("./class_panels")
local Bonuses = require("./class_bonuses")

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

local function preferences(e: E.Preferences, r: E.PreferencesResult)
    if e.applied then
        World.game.rules.tacticsPhase = A.enabled(A.Deployment)
        if bit32.btest(bit32.bxor(e.original, e.value), A.SpellTrainer) then
            local item = C.item
            for _, id in ipairs({item.collarOfConjuring, item.ringOfConjuring, item.capeOfConjuring, item.ringOfTheMagi}) do
                r.describe[id] = true
            end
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

local function options(e: E.Window, r: E.WindowResult)
    local text = T.advanced_classes.guide
    local choices = classChoices()
    if e.action == "open" then
        for i, choice in ipairs(choices) do
            P.change(r, i, "picture", 0, "Opt_" .. tostring(i) .. ".pcx")
            P.write(r, 19 + i, choice.name())
            P.change(r, i, "hint", 0, choice.hint())
        end
        P.write(r, 60, text.title())
        P.change(r, 30722, "hint", 0, text.beginHint())
    elseif e.action == "right" and e.item >= 1 and e.item <= #choices then
        P.box(r, choices[e.item].hint(), "popup")
        return
    elseif e.action == "release" and e.item >= 40 and e.item < 40 + #choices then
        r.values[0] = bit32.bxor(e.values[0], choices[e.item - 39].bit)
    else
        return
    end
    for i, choice in ipairs(choices) do
        -- Ten skills mirrors the selected limit. The two mastery choices
        -- show opposite states of the same switch.
        local enabled = bit32.band(r.values[0], choice.bit) ~= 0
        if i == 9 then enabled = not enabled end
        P.frame(r, 39 + i, if i == 2 then e.values[1] elseif enabled then 1 else 0)
    end
end

local tracks = {A.Warrior, A.Mage, A.Explorer, A.Hunter, A.Druid, A.Battlemage}
local start = {41, 71, 91}
local skills = {
    {22, 23, 1, 19, 6, 9, 20, 10, 26, 12},
    {25, 24, 7, 8, 18, 14, 15, 16, 17, 12},
    {27, 0, 3, 2, 4, 11, 21, 13, 5, 12},
}

local function pointsTable(e: E.Window, r: E.WindowResult)
    if e.action == "right" then
        local index = if e.item >= 26 then e.item - 25 else e.item - 10
        if index >= 1 and index <= #tracks then P.box(r, A.careerBenefits(tracks[index]), "popup") end
        return
    end
    if e.action ~= "open" then return end
    local text, v = T.advanced_classes.guide, e.values
    P.write(r, 20, text.standing({hero = e.name, master = v[6], grandmaster = v[7]}))
    for i, path in ipairs(tracks) do P.write(r, 10 + i, A.pathName[path]) end
    local warfare = G.enabled("warfare")
    for i, row in ipairs(skills) do
        P.write(r, 21 + i, A.pathName[tracks[i]] .. " " .. tostring(v[i - 1]))
        for j, id in ipairs(row) do
            if A.careerSkill(id, warfare) ~= id then continue end
            local last = j == 10 and i > 1
            local item = if last then 59 + 2 * (i - 1) else start[i] + j - 1
            local name = A.lessonName(id)
            if v[16 + id] ~= 0 then name = "{" .. name .. "}" end
            P.write(r, item, name)
            local points = ""
            for _, value in ipairs(A.careers[id].points) do points ..= tostring(value) .. " " end
            P.write(r, item + (if last then 1 else 10), points)
        end
    end
    P.write(r, 21, text.careerBonuses({
        warrior = A.pathName[A.Warrior], warriorPoints = v[44], warriorMastery = v[47],
        mage = A.pathName[A.Mage], magePoints = v[45], mageMastery = v[48],
        adventurer = A.pathName[A.Explorer], adventurerPoints = v[46], adventurerMastery = v[49],
        levels = v[50], badge = v[52],
    }))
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

local function paintPortrait(e: E.Window, r: E.WindowResult, path: number, level: number)
    if path == 0 then return end
    local index = path
    if level == 5 then
        index = if path == A.Warrior then 7 elseif path == A.Mage then 8 else 9
    end
    local row = portraits[index]
    local variant = e.values[if level == 5 or #row.icons > 2 then 10 else 9]
    local file = row.file .. tostring(variant) .. (if e.values[8] ~= 0 then "w.pcx" else "m.pcx")
    P.change(r, 19, "picture", 0, specialPortraits[e.subject] or file)
    local suffix = if e.values[11] ~= 0 then "C.pcx" else ".pcx"
    for i, icon in ipairs(row.icons) do
        P.change(r, 49 + i, "picture", 0, "skill" .. tostring(icon) .. suffix)
        P.write(r, 59 + i, row.lessons[i])
    end
end

local function careerPage(e: E.Window, r: E.WindowResult)
    local promotion = e.window == "promotion"
    local now = A.standing(e.values[3], e.values, e.values[6], e.values[7])
    if e.action == "open" then
        local heading = A.title(now.path, now.level)
        if promotion then
            local text = T.advanced_classes.guide
            P.write(r, 1, text.promoted({hero = e.name}))
            P.write(r, 2, text.classAbilities())
            P.write(r, 3, A.careerBenefits(now.path))
            P.write(r, 4, heading)
        else
            local points = ""
            for i = 1, 3 do
                points ..= A.pathName[tracks[i]] .. " " .. tostring(e.values[i - 1]) .. "\n"
            end
            P.write(r, 20, heading)
            P.write(r, 33, points)
            P.change(r, 45, "x", 19, "")
            P.change(r, 45, "y", 19, "")
            P.change(r, 45, "width", 58, "")
            P.change(r, 45, "height", 64, "")
        end
        paintPortrait(e, r, now.path, now.level)
    elseif not promotion and e.item == 45 and e.action == "press" and not (e.shift or e.ctrl or e.alt) then
        r.box.kind = "window"
        r.next = "classTable"
        r.subject = e.subject
    elseif e.action == "right" then
        if e.item == 45 then
            r.close = "accept"
        elseif e.item == 19 or (e.item >= 50 and e.item <= 53) then
            P.box(r, A.careerBenefits(now.path), "popup")
        end
    end
end

local sets = A.sets
local collectionOrder = {
    sets.Fortune, sets.Veil, sets.Dragon, sets.Orbs, sets.Eagle, sets.Angels, sets.Honor, sets.Diplomats,
    sets.Light, sets.Tomes, sets.Pegasus, sets.Dark, sets.Basilisk, sets.Magus, sets.Traveler, sets.Soldier,
    sets.Battle, sets.Devil, sets.Glass, sets.Titan, sets.Magi,
}

local function collections(e: E.Window, r: E.WindowResult)
    if e.action == "open" then
        P.write(r, 500, T.advanced_classes.guide.artifactSets())
        local count = if e.subject == 1 then #collectionOrder else 19
        for i = 1, count do P.write(r, 399 + i, collectionOrder[i].name) end
    elseif e.action == "right" and e.item >= 400 and e.item < 400 + #collectionOrder then
        local set = collectionOrder[e.item - 399]
        local text = "{" .. set.name .. "}"
        for _, id in ipairs(set.items) do text ..= "\n" .. G.name("artifact", id) end
        P.box(r, text, "popup")
    end
end

local function classWindow(e: E.Window, r: E.WindowResult)
    if e.window == "classOptions" then
        options(e, r)
    elseif e.window == "promotion" or e.window == "heroClass" or e.window == "heroClassTen" then
        careerPage(e, r)
    elseif e.window == "classTable" then
        pointsTable(e, r)
    elseif e.window == "artifactSets" then
        collections(e, r)
    elseif e.window == "bonusPage" then
        Bonuses.bonusPage(e, r)
    else
        return
    end
    if e.action == "release" and e.item == 30722 then r.close = "accept" end
end

return table.freeze({classWindow = classWindow, preferences = preferences})
