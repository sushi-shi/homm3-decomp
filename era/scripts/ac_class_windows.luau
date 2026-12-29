--!strict
--@library
-- The windows about the class of a hero: the promotion (adv_clas.txt), the class
-- in the hero screen (her_scre.txt, her_scre2.txt) and the table of points
-- (class_table.txt). showClass in src/Game/era_career.cpp fills
-- the values.
local api = require("./api")
local window = require("./window")
local text = require("./text_ac_advanced_classes_skills").say
local tags = require("./text").tags
local bonusPage = require("./ac_bonus_table").page
local has = bit32.btest
type Input = api.Window
type View = api.WindowResult

-- Places in the values.
local score, limits, ranks, shares = 0, 4, 16, 44
local chosenClasses, woman, masterPicture, grandPicture, plain = 3, 8, 9, 10, 11

local function say(key: string, values: {[string]: string | number}?): string return text("AC_Misc." .. key, values) end
local function paint(color: string, words: string): string return tags("{~" .. color .. "}" .. words .. "{~}") end

local names = {[1]="Warrior", [2]="Mage", [3]="Battlemage", [4]="Adventurer", [5]="Hunter", [6]="Druid"}

-- The pictures of a class by the start of their names, its text, the pictures of
-- the skills it brings, and what a right click on them says.
type Class = {picture: string, grand: boolean, text: number, skills: string, icons: {number}, about: {string}}
local classes: {[number]: Class} = {
    [1] = {picture="MWar", grand=false, text=189586, skills="M_Warrior", icons={1, 36},
        about={"Master_Training", "Critical_Hit_1"}},
    [9] = {picture="GMWar", grand=true, text=189587, skills="GM_Warrior", icons={5, 80, 44, 52},
        about={"Elite_Soldier", "Critical_Hit_2", "Endure_Retaliation", "Commander_1"}},
    [2] = {picture="MMage", grand=false, text=189589, skills="M_Mage", icons={53, 70},
        about={"Extra_Cast_1", "Elemental_Resistance_1"}},
    [10] = {picture="GMMage", grand=true, text=189590, skills="GM_Mage", icons={56, 70, 47, 55},
        about={"Extra_Cast_2", "Elemental_Resistance_1", "Arkane_Prophet", "Channeling"}},
    [4] = {picture="MAdv", grand=false, text=189592, skills="M_Adv", icons={50, 58},
        about={"Plunder_1", "Horsemaster"}},
    [12] = {picture="GMAdv", grand=true, text=189593, skills="GM_Adv", icons={81, 11, 49, 43},
        about={"Plunder_2", "Landlord_1", "Strength_Numbers", "Coordinated_Attack"}},
    [5] = {picture="Hunter", grand=true, text=189596, skills="Hunter", icons={1, 50, 10, 21},
        about={"Master_Training", "Plunder_1", "First_Shot", "Magic_Block"}},
    [3] = {picture="BM", grand=true, text=189595, skills="Battlemage", icons={53, 1, 75, 37},
        about={"Extra_Cast_1", "Master_Training", "Precast", "Intimidation"}},
    [6] = {picture="Druid", grand=true, text=189597, skills="Druid", icons={53, 63, 68, 61},
        about={"Extra_Cast_1", "Natural_Healer", "Natural_Resistance", "Concentration"}},
}
local portraits = {[152]="Roland.pcx", [146]="Catherin.pcx", [74]="Sandro.pcx"}

local function rank(points: number, e: Input): string
    return say(if points >= e.values[limits+3] then "Grandmaster" elseif points >= e.values[limits+2] then "Master"
        elseif points >= e.values[limits+1] then "Expert" else "Adept")
end

-- The class by the points that count for the chosen one, and its title. A mixed
-- class has no rank, and a hero below Adept neither.
local function standing(e: Input): (Class?, number, string)
    local points = {0, 0, 0}
    for i, mask in {1, 2, 4} do
        if has(e.values[chosenClasses], mask) then points[i] = e.values[score+i-1] end
    end
    local high, path = math.max(points[1], points[2], points[3]), 0
    for i, mask in {1, 2, 4} do if points[i] >= e.values[limits+2] then path += mask end end
    local mixed = path == 3 or path == 5 or path == 6
    if not mixed then
        path = 0
        for i, mask in {1, 2, 4} do if points[i] == high then path = if path == 0 then mask else 0 end end
    end
    local title = (if mixed or high < e.values[limits] then "" else rank(high, e))
        .. " " .. (if path == 0 then "" else say(names[path]))
    if high < e.values[limits+2] then return nil, path, title end
    return classes[if high >= e.values[limits+3] and not mixed then path+8 else path], path, title
end

-- Big picture 19, the skills with their names below: 50 to 53 and 60 to 63.
local function show(e: Input, r: View, class: Class?)
    if class then
        local old = if e.values[plain] ~= 0 then "C" else ""
        for i, icon in class.icons do
            window.picture(r, 49+i, "skill" .. icon .. old .. ".pcx")
            if old == "" then window.text(r, 59+i, say(class.skills .. "_Skill_" .. i)) end
        end
        window.picture(r, 19, class.picture .. e.values[if class.grand then grandPicture else masterPicture]
            .. (if e.values[woman] ~= 0 then "w" else "m") .. ".pcx")
    end
    local own = portraits[e.subject]
    if own then window.picture(r, 19, own) end
end

local function explain(e: Input, r: View)
    local class, path = standing(e)
    if not class then return end
    local about = class.about[e.item-49]
    if e.item == 19 then about = names[path] .. "_Description" end
    if about then window.popup(r, say(about)) end
end

local function promotion(e: Input, r: View)
    if e.action == "open" then
        local class, _, title = standing(e)
        window.text(r, 1, say("New Level", {Z4=e.name}))
        window.text(r, 2, say("Bonus_Level"))
        window.text(r, 4, title)
        if class then window.text(r, 3, text(class.text)) end
        show(e, r, class)
        r.sound = "ULTIMATEARTIFACT.wav"
    elseif e.action == "right" then
        explain(e, r)
    elseif e.action == "release" and e.item == 30722 then
        r.close = "accept"
    end
end

-- Item 45 lies on the portrait of the hero screen below, which has the same
-- place and size. A click on it goes on to the table, as it does there.
local function profession(e: Input, r: View)
    if e.action == "open" then
        local class, _, title = standing(e)
        window.text(r, 20, title)
        local lines = {}
        for i, color in {"r", "DodgerBlue", "LimeGreen"} do
            local points = e.values[score+i-1]
            local mask = 2^(i-1)
            local counted = if has(e.values[chosenClasses], mask) then points else 0
            table.insert(lines, rank(counted, e) .. " " .. paint(color, say(names[mask]) .. " " .. points))
        end
        window.text(r, 33, table.concat(lines, "\n"))
        show(e, r, class)
        window.place(r, 45, 19, 19, 58, 64)
    elseif e.item == 45 and e.action == "right" then
        r.close = "accept"
    elseif e.item == 45 and e.action == "press" then
        if not (e.shift or e.ctrl or e.alt) then
            r.box.kind, r.next, r.subject = "window", "classTable", e.subject
        end
    elseif e.action == "right" then
        explain(e, r)
    elseif e.action == "release" and e.item == 30722 then
        r.close = "accept"
    end
end

-- The skills in the order of the rows. Their names begin at item 41, 71 and 91,
-- the points ten items later. Necromancy, the last of the warriors, stands at the
-- end of the other columns as well.
local groups = {
    {from=41, color="Red", skills={22, 23, 1, 19, 6, 9, 20, 10, 26, 12}},
    {from=71, color="DodgerBlue", skills={25, 24, 7, 8, 18, 14, 15, 16, 17}},
    {from=91, color="LimeGreen", skills={27, 0, 3, 2, 4, 11, 21, 13, 5}},
}
local necromancy = 50
local tables = {[11]="Warrior", [12]="Mages", [13]="Adventurer", [14]="Hunter", [15]="Druid", [16]="Battlemage"}

local function classTable(e: Input, r: View)
    if e.action == "open" then
        window.text(r, 20, say("Bonus Table 3"))
        for i, key in {"Z6", "Z7", "Z8"} do
            local points = e.values[score+i-1]
            window.text(r, 21+i, say("Bonus Table " .. 19+i, {[key]=rank(points, e),
                ["Z" .. 2+i]=say(names[2^(i-1)]), ["Y" .. 10*i]=points}))
        end
        for item, mask in {[11]=1, [12]=2, [13]=4, [14]=5, [15]=6, [16]=3} do window.text(r, item, say(names[mask])) end
        for _, group in groups do
            for i, skill in group.skills do
                local item = group.from + i - 1
                local words = say("Bonus Table " .. item)
                if e.values[ranks+skill] > 0 then
                    words = paint(if item == necromancy then "DarkGrey" else group.color, words)
                end
                window.text(r, item, words)
                window.text(r, item+10, say("Bonus Table " .. item+10))
                if item == necromancy then
                    window.text(r, 61, words)
                    window.text(r, 63, words)
                    window.text(r, 62, say("Bonus Table 61"))
                    window.text(r, 64, say("Bonus Table 62"))
                end
            end
        end
        local values: {[string]: string | number} = {}
        for i = 0, 8 do values["Y" .. 40+i] = e.values[shares+i] end
        window.text(r, 21, say("Bonus Table 11", values))
    elseif e.action == "right" then
        local class = tables[e.item] or tables[e.item-15]
        if class then
            window.popup(r, say(class .. " Table", {Master=e.values[limits+2], Grandmaster=e.values[limits+3]}))
        end
    elseif e.action == "release" and e.item == 30722 then
        r.close = "accept"
    end
end

-- "advanced classes skills.erm", line 16167: the table of the artifact sets. A
-- right click on a piece is answered in src/Game/era_relics.cpp.
local function sets(e: Input, r: View)
    if e.action == "open" then
        window.text(r, 500, text("AC_Artifacts.ACM_Set_Table_Name"))
        for i = 0, 18 do window.text(r, 400+i, text("AC_Artifacts.Set_Name_" .. i)) end
    elseif e.action == "release" and e.item == 30722 then
        r.close = "accept"
    end
end

-- "advanced classes skills.erm", line 1072: the options at the start of a map.
--
--   +--------------------------------------+
--   |   name      name      name     name  |   28 27 26 22
--   |  [ 9] 48   [ 8] 46   [7] 47  [ 3] 42 |   the pictures with their boxes
--   |   name      name      name     name  |   20 25 21 24
--   |  [ 1] 40   [ 6] 45   [2] 41  [ 5] 44 |
--   |   name      name      name     name  |   29 30 23 31
--   |  [10] 49   [11] 50   [4] 43  [12] 51 |
--   |                 play                 |
--   +--------------------------------------+
local optionBoxes = {[40]=1, [42]=2, [43]=512, [44]=4, [45]=8, [46]=16, [47]=32, [49]=64, [50]=128, [51]=256}
local optionTexts = {"Spell_Trainer", "10_skills", "Easier_Class", "Classic_Skin", "Necro_Balancing", "Spell_Duration",
    "Berserker_Mode", "No_Class_Mode", "ACM_Core", "Tactics", "Commanders", "Diplomacy"}
-- Box 48, the mod without the Berserker mode, is the reverse of 47. Box 41 only
-- shows whether a hero may learn ten skills.
local core, tenSkills = 48, 41

local function marks(r: View, options: number)
    for item, bit in optionBoxes do window.frame(r, item, if has(options, bit) then 1 else 0) end
    window.frame(r, core, if has(options, 32) then 0 else 1)
end

local function classOptions(e: Input, r: View)
    if e.action == "open" then
        window.frame(r, tenSkills, e.values[1])
        for item = 1, 12 do
            window.picture(r, item, "Opt_" .. item .. ".pcx")
            window.text(r, 19+item, say("GameOpt_" .. item-1))
            window.hint(r, item, say("GameOpt_Hint_" .. item-1))
        end
        window.text(r, 60, say("GameOpt_Text"))
        window.hint(r, 30722, say("GameOpt_Hint_Play"))
        marks(r, e.values[0])
    elseif e.action == "right" and optionTexts[e.item] then
        window.popup(r, say("Play_" .. optionTexts[e.item], {Master=45, Grandmaster=72}))
    elseif e.action == "release" and (optionBoxes[e.item] or e.item == core or e.item == tenSkills) then
        window.click(r)
        if e.item ~= tenSkills then
            r.values[0] = bit32.bxor(e.values[0], if e.item == core then 32 else optionBoxes[e.item])
            marks(r, r.values[0])
        end
    elseif e.action == "release" and e.item == 30722 then
        r.close = "accept"
    end
end

local function open(e: api.Window, r: api.WindowResult)
    if e.window == "promotion" then promotion(e, r)
    elseif e.window == "heroClass" or e.window == "heroClassTen" then profession(e, r)
    elseif e.window == "classTable" then classTable(e, r)
    elseif e.window == "bonusPage" then bonusPage(e, r)
    elseif e.window == "artifactSets" then sets(e, r)
    elseif e.window == "classOptions" then classOptions(e, r) end
end

return {onWindow=open}
