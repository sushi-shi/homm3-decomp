--!strict
-- The sheet of a Commander: WoG's own window with the numbers, the skills and
-- the artifacts. With every new level the player picks a skill in it.
--
--   +----------------------------------------------+
--   | name                                         |
--   | +----+ Level       owner        Experience   |
--   | |    | Attack                   Next level   |
--   | |    | Defense            [ ]       [ ]      |   what its class can do
--   | +----+ ...                 Artifacts         |
--   | class  Speed             [][][][][][]        |
--   |      [  ] [  ] [  ] [  ] [  ] [  ]           |   basic skills
--   |     < [] [] [] [] [] [] >                    |   talents
--   |      [  ] [  ] [  ] [  ] [  ] [  ]           |   the choices of a new level
--   |                  [ OK ]              [X]     |
--   | hint                                         |
--   +----------------------------------------------+
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Commanders = require("./commanders")
local Numbers = require("./commander_numbers")
local Officers = require("./career_officers")
local Service = require("./commander_service")
local game, ui = W.game, W.ui

type Commander = Commanders.Commander
type Picture = {frame: number, hint: string, text: string}
export type Answer = {choice: number, skip: boolean, dismissed: boolean, give: number}
local white, yellow, red = 1, 7, 27

local function blank(): Numbers.Numbers
    local gear: {E.GearProgress} = {}
    for i = 0, 5 do
        gear[i] = {bonus = 0, nextBonus = 0, winsToNext = 0, bow = "ordinary",
            winsToShoot = 0, winsToClearWalls = 0, winsToLongShot = 0}
    end
    return {
        attack = 0, defense = 0, hp = 0, low = 0, high = 0, speed = 0, resistance = 0, power = 0, spell = -1, casts = 0,
        additional = -1, ranged = false, flight = false, twice = false, freeAttack = false, adjacent = false, breath = false,
        block = 0, charge = false, penetration = 0, paralyze = 0, deathStare = false, ward = "none", wardRounds = 0,
        wardMastery = 0, counters = 0, regeneration = false, shots = 0, spellRank = 0, mixedSummons = false, aim = false,
        absorb = 0, intercept = false, heal = false, poison = false, fear = false, undead = false, next = 0,
        sheet = "standard", title = "", description = "", classText = "", share = 0, bribe = 0, lure = 0,
        overWalls = false, longShot = false, displayPower = 0, worth = 0, gear = gear, enchantments = {},
        closeShot = false, refresh = false,
    }
end

-- What the sheet shows of the Commander of a hero.
local function view(hero: W.Hero, c: Commander): Numbers.Numbers
    local r = blank()
    local attack, defense = hero:primary(0), hero:primary(1)
    Numbers.numbers({npc = c, enhanced = Commanders.enhanced(), heroAttack = attack, heroDefense = defense}, r)
    if G.enabled("advanced_classes") then
        Officers.sheet(Officers.profile(hero, c), c, attack, defense, hero:rank(C.skill.resistance), r)
    end
    return r
end

-- A cell of the texts of WoG, which an enhanced Commander has its own of.
local function cell(row: number, column: number?, values: {string}?): string
    local enhanced = Commanders.enhanced() and not game.rules.classMedia
    return game:cell(if enhanced then "znpc00a.txt" else "znpc00.txt", row, column or 1, values) or ""
end

local function notice(row: number): string
    return game:cell("znpc00.txt", row, 1) or ""
end

local function label(row: number, fallback: string): string
    return game:wording("dialogs." .. tostring(row)) or fallback
end

-- A talent has the number of its pair of basic skills: 0 with 1, 0 with 2 ...
local function parents(id: number): (number, number)
    local a = 0
    while id >= 5 - a do
        id -= 5 - a
        a += 1
    end
    return a, a + 1 + id
end

local function basic(id: number, rank: number, ring: boolean): Picture
    local offset = 6 * id + (if ring then 2 else rank)
    return {
        frame = if ring then 36 + id else 6 * id + rank,
        hint = cell(100 + offset), text = cell(if ring then 236 + id else 136 + offset),
    }
end

local function extra(id: number, frame: number, open: boolean): Picture
    local a, b = parents(id)
    return {frame = frame, hint = cell(28 + 6 * a + b, if open then 2 else 1), text = cell(64 + 6 * a + b)}
end

local bows = {
    archer = 244, archerTrained = 245, trainee = 246, ranged = 247, walls = 248, trained = 249,
}
local function gearText(item: number, p: E.GearProgress): string
    local function row(at: number, values: {number}): string
        local words: {string} = {}
        for _, value in ipairs(values) do table.insert(words, tostring(value)) end
        return cell(at, 1, words)
    end
    if p.bow == "ordinary" then
        return row(226 + item - C.item.axeOfSmashing, {p.bonus, p.nextBonus, p.winsToNext})
    end
    local values = if p.bow == "trainee" then {p.winsToShoot, p.winsToClearWalls, p.winsToLongShot}
        elseif p.bow == "ranged" then {p.winsToClearWalls, p.winsToLongShot} else {p.winsToLongShot}
    return row(bows[p.bow], values)
end

local function open(hero: W.Hero, c: Commander, commands: boolean, choices: {number}?, many: boolean): Answer
    local answer: Answer = {choice = -1, skip = false, dismissed = false, give = -1}
    local height = if choices and #choices > 0 then 600 else 505
    local owner = hero.owner
    local w = if owner and owner.present then owner:window(634, height) else ui:window(634, height)
    if not w then
        if choices and #choices > 0 then answer.choice = choices[1] end
        return answer
    end
    local r = view(hero, c)

    local back = w:picture(0, 0, if height == 600 then "Dlg_NPCu.pcx" else "Dlg_NPCn.pcx")
    if back then back.flag = if owner then owner.color else assert(game.current).color end
    local figure = w:creature(20, 70, C.creature.paladinA + c.faction)
    figure.hint, figure.help = cell(215), game:cell("znpc01.txt", hero.id, 1) or ""

    local function text(x: number, y: number, width: number, words: string, color: number, side: "left" | "right" | "middle"): W.Item
        local item = w:text(x, y, width, 20, words)
        item.color = color
        if side == "left" then item.centered = false elseif side == "right" then item.flush = true end
        return item
    end
    local function line(x: number, y: number, width: number, name: string, value: string)
        local left, right = text(x, y, width, name, yellow, "left"), text(x, y, width, value, white, "right")
        left.hint, right.hint = name .. " " .. value, name .. " " .. value
    end
    local function heading(x: number, y: number, width: number, words: string)
        text(x, y, width, words, yellow, "middle").hint = words
    end

    if c.status == "dead" then
        local dead = label(65, "!!! DEAD !!!")
        text(131, 18, 370, dead, red, "left")
        text(131, 18, 370, dead, red, "right")
    end
    local name = Commanders.name(hero)
    local title = text(131, 18, 370, if choices then cell(195, 1, {name, tostring(c.level + 1)}) else name, yellow, "middle")
    title.hint, title.help = label(73, "The Name of your Commander"), figure.help
    line(22, 46, 96, label(66, "Level:"), tostring(c.level + 1))
    text(16, 205, 110, label(64, "Commander Class:"), yellow, "middle")
    local class = text(16, 220, 110, cell(216 + c.faction), white, "middle")
    class.hint, class.help = cell(242), cell(186 + c.faction)
    line(128, 46, 192, label(67, "Hero owner:"), hero.name)
    line(330, 46, 284, label(70, "Experience:"), tostring(c.experience))
    line(330, 68, 284, label(71, "Next Level At:"), tostring(r.next))
    heading(377, 90, 192, label(76, "Class specific skills"))
    heading(133, 246, 366, label(68, "Basic skills set of your Commander (may have 4 out of 6)"))
    heading(133, 343, 366, label(69, "Extra skills set of your Commander (may have 6 out of 15)"))
    heading(377, 159, 192, label(77, "Artifacts"))

    local function led(stat: number, own: number): string
        local bonus = hero:primary(stat)
        return tostring(own) .. " (" .. tostring(own + bonus + bonus * r.share // 100) .. ")"
    end
    local rows = {
        {label(53, "Attack:"), led(0, r.attack)}, {label(54, "Defense:"), led(1, r.defense)},
        {label(55, "Hit Points:"), tostring(r.hp)}, {label(57, "Damage:"), tostring(r.low) .. " - " .. tostring(r.high)},
        {label(58, "Magic Power:"), tostring(r.displayPower)}, {label(59, "Magic Resistance:"), tostring(r.resistance) .. "%"},
        {label(60, "Shots:"), tostring(if r.ranged then r.shots else 0)}, {label(56, "Speed:"), tostring(r.speed)},
    }
    for i, one in ipairs(rows) do line(128, 47 + 22 * i, 192, one[1], one[2]) end

    local function picture(x: number, y: number, file: string, one: Picture): W.Item?
        local item = w:picture(x, y, file)
        if not item then return nil end
        item.frame, item.hint, item.help, item.pictured = one.frame, one.hint, one.text, true
        return item
    end
    for i = 0, 1 do
        picture(395 + 109 * i, 113, "Dlg_NPC1.def", {
            frame = 2 * c.faction + i, hint = cell(10 + c.faction, i + 1),
            text = if i == 0 and r.classText ~= "" then r.classText else cell(19 + c.faction, i + 1),
        })
    end
    local worn: {{item: W.Item, place: number}} = {}
    for i = 0, 5 do
        local id = c.equipment[i]
        local item = if id >= 0 then w:icon(330 + 48 * i, 184, C.picture.artifact, id) else nil
        if item then
            item.hint, item.help, item.pictured = cell(225), gearText(id, r.gear[i]), true
            item.clickable = commands and not choices
            table.insert(worn, {item = item, place = i})
        end
    end

    local ring = Commanders.wearing(c, C.item.slavasRingOfPower)
    for i = 0, 5 do
        picture(40 + 96 * i, 270, "Dlg_NPC2.def", basic(i, c.skills[i], ring and c.skills[i] < 2))
    end
    -- First the talents it has, then those that its skills could open.
    local extras: {Picture} = {}
    for id = 0, 14 do
        if Commanders.has(c.abilities, id) then table.insert(extras, extra(id, 2 * id + 1, false)) end
    end
    for id = 0, 14 do
        local a, b = parents(id)
        if not Commanders.has(c.abilities, id) and c.skills[a] > 0 and c.skills[b] > 0 then
            table.insert(extras, extra(id, 2 * id + 2, true))
        end
    end
    local shown: {W.Item} = {}
    for i = 1, math.min(6, #extras) do
        local item = picture(57 + 93 * (i - 1), 367, "Dlg_NPC3.def", extras[i])
        if item then table.insert(shown, item) end
    end
    local first = 0
    local backward: W.Item? = nil
    local forward: W.Item? = nil
    if #extras > 6 then
        backward = w:button(32, 370, "hsbtns3.def", C.key.a)
        forward = w:button(577, 370, "hsbtns5.def", C.key.d)
        if backward then backward:press(C.key.left) end
        if forward then forward:press(C.key.right) end
    end
    local function scroll(to: number)
        first = to
        for i, item in ipairs(shown) do
            local one = extras[first + i]
            item.frame, item.hint, item.help = one.frame, one.hint, one.text
        end
        if backward then backward.enabled = first > 0 end
        if forward then forward.enabled = first + 6 < #extras end
    end
    if #extras > 6 then scroll(0) end

    local offers: {{item: W.Item, lesson: number, frame: number}} = {}
    local marked = 1
    local function mark(i: number)
        marked = i
        for k, one in ipairs(offers) do
            one.item.frame = if k ~= i then one.frame elseif one.lesson < 6 then 42 + 5 * one.lesson + c.skills[one.lesson]
                else one.frame + 1
        end
    end
    if choices and #choices > 0 then
        text(133, 422, 366, label(72, "Choose a skill to improve:"), yellow, "middle")
        for i, lesson in ipairs(choices) do
            local one = if lesson < 6 then basic(lesson, c.skills[lesson] + 1, false)
                else extra(lesson - 6, 72 + 2 * (lesson - 6), false)
            local item = picture(40 + 96 * (i - 1), 445, "Dlg_NPC2.def", one)
            if item then
                item.clickable = true
                item:press(C.key.digit1 + i - 1)
                table.insert(offers, {item = item, lesson = lesson, frame = one.frame})
            end
        end
        mark(1)
    end

    local bottom = height - 76
    local okay = w:okay(285, bottom)
    okay:press(C.key.escape)
    if not choices then okay:press(C.key.space) end
    okay.hint = game:wording(if choices then "wnd.dlg_commander.bttn_lvlup_hint" else "wnd.dlg_commander.bttn_exit_hint") or ""
    local skip = if choices and many then w:button(213, bottom, "iOKAL.def", C.key.none) else nil
    if skip then
        w:outline(211, bottom - 3, 68, 34)
        skip.hint = game:wording("wnd.level_up_dlg.skip_hint") or ""
        skip.help = skip.hint
    end
    local away = w:button(564, bottom, "Dlg_NPCdel.def", C.key.delete)
    if away then
        away.enabled = commands and c.status == "alive"
        away.hint = label(52, "Dismiss Commander")
        away.help = game:wording("wnd.dlg_commander.bttn_dismiss_rmc") or away.hint
    end
    w:hintLine(8, height - 26, 618)

    local function agrees(question: string, pictures: {number}?): boolean
        return if owner and owner.present then owner:ask(question, pictures) else ui:ask(question, pictures)
    end
    while true do
        local item = w:wait()
        if not item then break end
        if item == okay then
            if choices and many and game.rules.levelCtrl and ui:pressed(C.key.control) then
                answer.skip = true
            elseif offers[marked] then
                answer.choice = offers[marked].lesson
            end
            break
        elseif item == skip then
            answer.skip = true
            break
        elseif item == away then
            if agrees(label(61, "Do you really want to dismiss this perfect Commander?")) then
                answer.dismissed = true
                break
            end
        elseif item == backward then
            scroll(first - 1)
        elseif item == forward then
            scroll(first + 1)
        end
        local taken = false
        for i, one in ipairs(offers) do
            if item == one.item then
                if i == marked and w.doubled then
                    answer.choice = one.lesson
                    taken = true
                end
                mark(i)
            end
        end
        for _, one in ipairs(worn) do
            if item == one.item and agrees(one.item.help .. "\n\n" .. label(78, "Pass this Artifact to the Hero? "
                .. "Warning: Incremental bonuses (if any) will be LOST!"), {C.picture.artifact, c.equipment[one.place]}) then
                answer.give = one.place
                taken = true
            end
        end
        if taken then break end
    end
    w:close()
    return answer
end

local function promotion(hero: W.Hero, c: Commander, choices: {number}, many: boolean): Answer
    return open(hero, c, true, choices, many)
end

-- The hero hands an artifact over. True when the Commander has taken it.
local function give(hero: W.Hero, item: number): boolean
    local c = Commanders.of(hero)
    if not c then
        ui:message(notice(if Commanders.enabled() then 181 else 182))
        return false
    end
    local place = 0
    while place < 6 and c.equipment[place] >= 0 do place += 1 end
    local reason = if not Commanders.wearable(item) then 210 elseif Commanders.wearing(c, item) then 243
        elseif place == 6 then 212 else nil
    if reason then
        ui:message(notice(reason))
        return false
    end
    c.equipment[place], c.battles[place] = item, 0
    Commanders.save(hero, c)
    return true
end

-- The sheet opens again after an artifact went back to the hero.
local function inspect(hero: W.Hero, commands: boolean)
    while true do
        local c = Commanders.of(hero)
        if not c then return end
        local answer = open(hero, c, commands, nil, false)
        if answer.dismissed then Service.dismiss(hero, c) end
        if answer.give < 0 then return end
        if hero:stow(c.equipment[answer.give]) then
            c.equipment[answer.give], c.battles[answer.give] = -1, 0
            Commanders.save(hero, c)
        else
            ui:message(notice(214))
        end
    end
end

local buttonName = "Commander"
local function button(_e: E.ScreenOpened, _: E.ScreenOpenedResult)
    local one = ui:button(buttonName, "bttnNPC.def", 316, 17)
    if one then one.hint = T.commanders.sheetHint() end
end

local function click(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if not hero or e.button ~= buttonName then return end
    r.handled = true
    if e.right then
        ui:popup(notice(if Commanders.of(hero) then 180 elseif Commanders.enabled() then 181 else 182))
        return
    end
    if ui.held >= 0 then
        if give(hero, ui.held) then ui:release() end
    elseif Commanders.of(hero) then
        local owner = hero.owner
        inspect(hero, owner ~= nil and owner.present and owner.color == assert(game.current).color)
    else
        ui:message(notice(if Commanders.enabled() then 181 else 182))
    end
    ui:refresh()
end

-- The pictures of the two talents and the two spells that enhanced
-- Commanders have in place of the ordinary ones.
local pictures = {
    {"dlg_npc2.def", 86, "mirror2d.pcx"}, {"dlg_npc2.def", 87, "mirror2l.pcx"},
    {"dlg_npc2.def", 96, "poison2d.pcx"}, {"dlg_npc2.def", 97, "poison2l.pcx"},
    {"dlg_npc3.def", 15, "mirror3l.pcx"}, {"dlg_npc3.def", 16, "mirror3d.pcx"},
    {"dlg_npc3.def", 25, "poison3l.pcx"}, {"dlg_npc3.def", 26, "poison3d.pcx"},
    {"dlg_npc1.def", 17, "summon44.pcx"}, {"dlg_npc1.def", 5, "prayer44.pcx"},
}
local function repaint(_e: E.Configuring, _: E.ConfiguringResult)
    if not Commanders.enhanced() then return end
    for _, one in ipairs(pictures) do
        game.rules:repaint(one[1] :: string, one[2] :: number, one[3] :: string)
    end
end

return table.freeze({
    view = view, promotion = promotion, inspect = inspect, give = give, button = button, click = click, repaint = repaint,
})
