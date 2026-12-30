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

-- Where each kind of picture begins in Dlg_NPC2.def. The skills go by rank,
-- those that Slava's Ring has raised stand alone. The marked choice of a new
-- level has five ranks, a talent has one frame and one for the mark.
export type FirstFrame = number
local firstFrame = table.freeze({skill = 0, ringSkill = 36, markedSkill = 42, talent = 72})

-- The words of WoG's dialogs that this window has, `dialogs.52` and so on.
export type Wording = number
local wording = table.freeze({
    dismiss = 52, attack = 53, defense = 54, health = 55, speed = 56, damage = 57, magicPower = 58, resistance = 59,
    shots = 60, askToDismiss = 61, enterName = 62, withHero = 63, class = 64, dead = 65, level = 66, owner = 67,
    skills = 68, talents = 69, experience = 70, nextLevel = 71, choose = 72, name = 73, rename = 74, moveWindow = 75,
    classSkills = 76, artifacts = 77, askToPass = 78, askToLeave = 79, passed = 80,
})

-- The two powers of a class. A frame of Dlg_NPC1.def and a column of the
-- texts belong to each.
export type ClassPower = number
local classPower = table.freeze({passive = 0, spell = 1})

type Picture = {frame: C.Frame, hint: string, text: string}
export type Answer = {
    choice: Commanders.Promotion, skip: boolean, dismissed: boolean,
    give: Commanders.Place,  -- of the artifact that goes back to the hero
}
local white, yellow, red = C.textColor.primary, C.textColor.heading, C.textColor.red

-- What the sheet shows of the Commander of a hero.
local function view(hero: W.Hero, c: Commander): Numbers.Numbers
    local attack, defense = hero:primary(C.primary.attack), hero:primary(C.primary.defense)
    local r = Numbers.measure(c, attack, defense)
    if G.enabled("advanced_classes") then
        Officers.sheet(Officers.profile(hero, c), c, attack, defense, hero:rank(C.skill.magicResistance), r)
    end
    return r
end

-- A cell of the texts of WoG, which an enhanced Commander has its own of.
local function cell(row: Commanders.Line, column: Commanders.Column?, values: {string}?): string
    local enhanced = Commanders.enhanced() and not game.rules.classMedia
    return game:cell(if enhanced then "znpc00a.txt" else "znpc00.txt", row, column or Commanders.column.text, values)
        or ""
end

local function notice(row: Commanders.Line): string
    return game:cell("znpc00.txt", row, Commanders.column.text) or ""
end

local function label(row: Wording, fallback: string): string
    return game:wording("dialogs." .. tostring(row)) or fallback
end

local function basic(id: Commanders.Stat, rank: C.Mastery, ring: boolean): Picture
    local offset = 6 * id + (if ring then C.mastery.advanced else rank)
    return {
        frame = if ring then firstFrame.ringSkill + id else 6 * id + rank,
        hint = cell(Commanders.line.skillHint + offset),
        text = cell(if ring then Commanders.line.ringSkillText + id else Commanders.line.skillText + offset),
    }
end

local function extra(id: Commanders.Talent, frame: C.Frame, open: boolean): Picture
    local a, b = Commanders.parents(id)
    return {
        frame = frame,
        hint = cell(Commanders.line.talentHint + 6 * a + b,
            if open then Commanders.column.other else Commanders.column.text),
        text = cell(Commanders.line.talentText + 6 * a + b),
    }
end

local bows: {[string]: Commanders.Line} = {
    archer = Commanders.line.bowArcher, archerTrained = Commanders.line.bowArcherTrained,
    trainee = Commanders.line.bowTrainee, ranged = Commanders.line.bowRanged,
    walls = Commanders.line.bowWalls, trained = Commanders.line.bowTrained,
}
local function gearText(item: C.Item, p: Numbers.Gear): string
    local function row(at: Commanders.Line, values: {number}): string
        local words: {string} = {}
        for _, value in ipairs(values) do table.insert(words, tostring(value)) end
        return cell(at, Commanders.column.text, words)
    end
    if p.bow == "ordinary" then
        return row(Commanders.line.artifactText + item - C.item.axeOfSmashing, {p.bonus, p.nextBonus, p.winsToNext})
    end
    local values = if p.bow == "trainee" then {p.winsToShoot, p.winsToClearWalls, p.winsToLongShot}
        elseif p.bow == "ranged" then {p.winsToClearWalls, p.winsToLongShot} else {p.winsToLongShot}
    return row(bows[p.bow], values)
end

-- The captain of a creature bank has no hero.
local function open(hero: W.Hero?, c: Commander, r: Numbers.Numbers, commands: boolean, choices: {Commanders.Promotion}?,
    many: boolean): Answer
    local answer: Answer = {
        choice = Commanders.promotion.none, skip = false, dismissed = false, give = Commanders.place.none,
    }
    local height = if choices and #choices > 0 then 600 else 505
    local owner = if hero then hero.owner else nil
    local w = if owner and owner.present then owner:window(634, height) else ui:window(634, height)
    if not w then
        if choices and #choices > 0 then answer.choice = choices[1] end
        return answer
    end

    local back = w:picture(0, 0, if height == 600 then "Dlg_NPCu.pcx" else "Dlg_NPCn.pcx")
    if back then back.flag = if owner then owner.color else assert(game.current).color end
    local figure = w:creature(20, 70, C.creature.paladinA + c.faction)
    figure.hint, figure.help = cell(Commanders.line.biographyHint),
        if hero then game:cell("znpc01.txt", hero.id, Commanders.personalColumn.biography) or "" else ""

    local function text(x: number, y: number, width: number, words: string, color: C.TextColor,
        side: "left" | "right" | "middle"): W.Item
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
        local dead = label(wording.dead, "!!! DEAD !!!")
        text(131, 18, 370, dead, red, "left")
        text(131, 18, 370, dead, red, "right")
    end
    local name = if hero then Commanders.name(hero) else cell(Commanders.line.spellName + c.faction)
    local title = text(131, 18, 370, if choices
        then cell(Commanders.line.levelReached, Commanders.column.text, {name, tostring(c.level + 1)})
        else name, yellow, "middle")
    title.hint, title.help = label(wording.name, "The Name of your Commander"), figure.help
    line(22, 46, 96, label(wording.level, "Level:"), tostring(c.level + 1))
    text(16, 205, 110, label(wording.class, "Commander Class:"), yellow, "middle")
    local class = text(16, 220, 110, cell(Commanders.line.className + c.faction), white, "middle")
    class.hint, class.help = cell(Commanders.line.classNameHint), cell(Commanders.line.biography + c.faction)
    line(128, 46, 192, label(wording.owner, "Hero owner:"), if hero then hero.name else "")
    line(330, 46, 284, label(wording.experience, "Experience:"), tostring(c.experience))
    line(330, 68, 284, label(wording.nextLevel, "Next Level At:"), tostring(r.next))
    heading(377, 90, 192, label(wording.classSkills, "Class specific skills"))
    heading(133, 246, 366, label(wording.skills, "Basic skills set of your Commander (may have 4 out of 6)"))
    heading(133, 343, 366, label(wording.talents, "Extra skills set of your Commander (may have 6 out of 15)"))
    heading(377, 159, 192, label(wording.artifacts, "Artifacts"))

    local function led(stat: C.Primary, own: number): string
        local bonus = if hero then hero:primary(stat) else 0
        return tostring(own) .. " (" .. tostring(own + bonus + bonus * r.share // 100) .. ")"
    end
    local rows = {
        {label(wording.attack, "Attack:"), led(C.primary.attack, r.attack)},
        {label(wording.defense, "Defense:"), led(C.primary.defense, r.defense)},
        {label(wording.health, "Hit Points:"), tostring(r.hp)},
        {label(wording.damage, "Damage:"), tostring(r.low) .. " - " .. tostring(r.high)},
        {label(wording.magicPower, "Magic Power:"), tostring(r.displayPower)},
        {label(wording.resistance, "Magic Resistance:"), tostring(r.resistance) .. "%"},
        {label(wording.shots, "Shots:"), tostring(if r.ranged then r.shots else 0)},
        {label(wording.speed, "Speed:"), tostring(r.speed)},
    }
    for i, one in ipairs(rows) do line(128, 47 + 22 * i, 192, one[1], one[2]) end

    local function picture(x: number, y: number, file: string, one: Picture): W.Item?
        local item = w:picture(x, y, file)
        if not item then return nil end
        item.frame, item.hint, item.help, item.pictured = one.frame, one.hint, one.text, true
        return item
    end
    -- Original bug: an Archmage or Warden can choose another spell for the
    -- Commander, and the sheet still shows and explains that of its class.
    local spell = if r.taught and G.enabled("original_fixes") then game:spell(r.spell) else nil
    for i: ClassPower = classPower.passive, if spell then classPower.passive else classPower.spell do
        picture(395 + 109 * i, 113, "Dlg_NPC1.def", {
            frame = 2 * c.faction + i, hint = cell(Commanders.line.classHint + c.faction, i + Commanders.column.text),
            text = if i == classPower.passive and r.classText ~= "" then r.classText
                else cell(Commanders.line.classText + c.faction, i + Commanders.column.text),
        })
    end
    if spell then
        picture(502, 117, "spellint.def", {
            frame = spell.id + 1, hint = T.original_fixes.casts({spell = spell.name}), text = spell:described(r.spellRank),
        })
    end
    local worn: {{item: W.Item, place: Commanders.Place}} = {}
    for i: Commanders.Place = Commanders.place.first, Commanders.place.last do
        local id = c.equipment[i]
        local item = if id >= C.item.first then w:icon(330 + 48 * i, 184, C.picture.artifact, id) else nil
        if item then
            item.hint, item.help, item.pictured = cell(Commanders.line.artifactHint), gearText(id, r.gear[i]), true
            item.clickable = commands and not choices
            table.insert(worn, {item = item, place = i})
        end
    end

    local ring = Commanders.wearing(c, C.item.slavasRingOfPower)
    for i = Commanders.stat.attack, Commanders.stat.speed do
        picture(40 + 96 * i, 270, "Dlg_NPC2.def", basic(i, c.skills[i], ring and c.skills[i] < C.mastery.advanced))
    end
    -- First the talents it has, then those that its skills could open.
    local extras: {Picture} = {}
    for id = Commanders.talent.pierce, Commanders.talent.flight do
        if Commanders.has(c.abilities, id) then table.insert(extras, extra(id, 2 * id + 1, false)) end
    end
    for id = Commanders.talent.pierce, Commanders.talent.flight do
        local a, b = Commanders.parents(id)
        if not Commanders.has(c.abilities, id) and c.skills[a] > C.mastery.none and c.skills[b] > C.mastery.none then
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

    local offers: {{item: W.Item, lesson: Commanders.Promotion, frame: C.Frame}} = {}
    local marked = 1
    local function mark(i: number)
        marked = i
        for k, one in ipairs(offers) do
            one.item.frame = if k ~= i then one.frame
                elseif one.lesson < Commanders.promotion.talent
                    then firstFrame.markedSkill + 5 * one.lesson + c.skills[one.lesson]
                else one.frame + 1
        end
    end
    if choices and #choices > 0 then
        text(133, 422, 366, label(wording.choose, "Choose a skill to improve:"), yellow, "middle")
        for i, lesson in ipairs(choices) do
            local one = if lesson < Commanders.promotion.talent then basic(lesson, c.skills[lesson] + 1, false)
                else extra(lesson - Commanders.promotion.talent,
                    firstFrame.talent + 2 * (lesson - Commanders.promotion.talent), false)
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
        away.hint = label(wording.dismiss, "Dismiss Commander")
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
            if agrees(label(wording.askToDismiss, "Do you really want to dismiss this perfect Commander?")) then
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
            if item == one.item and agrees(one.item.help .. "\n\n" .. label(wording.askToPass,
                "Pass this Artifact to the Hero? " .. "Warning: Incremental bonuses (if any) will be LOST!"),
                {C.picture.artifact, c.equipment[one.place]}) then
                answer.give = one.place
                taken = true
            end
        end
        if taken then break end
    end
    w:close()
    return answer
end

local function promotion(hero: W.Hero, c: Commander, choices: {Commanders.Promotion}, many: boolean): Answer
    return open(hero, c, view(hero, c), true, choices, many)
end

-- The hero hands an artifact over. True when the Commander has taken it.
local function give(hero: W.Hero, item: C.Item): boolean
    local c = Commanders.of(hero)
    if not c then
        ui:message(notice(if Commanders.enabled() then Commanders.line.noCommander else Commanders.line.notForHire))
        return false
    end
    local place: Commanders.Place = Commanders.place.first
    while place < Commanders.place.full and c.equipment[place] >= C.item.first do place += 1 end
    local reason: Commanders.Line? = if not Commanders.wearable(item) then Commanders.line.unknownArtifact
        elseif Commanders.wearing(c, item) then Commanders.line.sameArtifact
        elseif place == Commanders.place.full then Commanders.line.placesFull else nil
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
        local answer = open(hero, c, view(hero, c), commands, nil, false)
        if answer.dismissed then Service.dismiss(hero, c) end
        if answer.give < Commanders.place.first then return end
        if hero:stow(c.equipment[answer.give]) then
            c.equipment[answer.give], c.battles[answer.give] = C.item.none, 0
            Commanders.save(hero, c)
        else
            ui:message(notice(Commanders.line.backpackFull))
        end
    end
end

-- On the battlefield the sheet shows the Commander and gives no commands.
local function examine(e: E.Inspecting, r: E.InspectingResult)
    local stack = e.stack
    local hero = if stack and Commanders.leads(stack) then stack.owner else nil
    if not hero then return end
    r.handled = true
    inspect(hero, false)
end

local function captain(c: Commander, r: Numbers.Numbers)
    open(nil, c, r, false, nil, false)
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
        ui:popup(notice(if Commanders.of(hero) then Commanders.line.about
            elseif Commanders.enabled() then Commanders.line.noCommander else Commanders.line.notForHire))
        return
    end
    if ui.held >= C.item.first then
        if give(hero, ui.held) then ui:release() end
    elseif Commanders.of(hero) then
        local owner = hero.owner
        inspect(hero, owner ~= nil and owner.present and owner.color == assert(game.current).color)
    else
        ui:message(notice(if Commanders.enabled() then Commanders.line.noCommander else Commanders.line.notForHire))
    end
    ui:refresh()
end

-- The pictures of the two talents and the two spells that enhanced
-- Commanders have in place of the ordinary ones. A talent has a choice of a
-- new level and its marked form in Dlg_NPC2.def, and in Dlg_NPC3.def a picture
-- for who has it and one for who could learn it. The spells are in Dlg_NPC1.def.
export type Repainted = number
local repainted = table.freeze({
    mirrorChoice = 86, markedMirrorChoice = 87, poisonChoice = 96, markedPoisonChoice = 97,
    mirror = 15, openMirror = 16, poison = 25, openPoison = 26,
    summons = 17, prayer = 5,
})
local pictures = {
    {"dlg_npc2.def", repainted.mirrorChoice, "mirror2d.pcx"},
    {"dlg_npc2.def", repainted.markedMirrorChoice, "mirror2l.pcx"},
    {"dlg_npc2.def", repainted.poisonChoice, "poison2d.pcx"},
    {"dlg_npc2.def", repainted.markedPoisonChoice, "poison2l.pcx"},
    {"dlg_npc3.def", repainted.mirror, "mirror3l.pcx"}, {"dlg_npc3.def", repainted.openMirror, "mirror3d.pcx"},
    {"dlg_npc3.def", repainted.poison, "poison3l.pcx"}, {"dlg_npc3.def", repainted.openPoison, "poison3d.pcx"},
    {"dlg_npc1.def", repainted.summons, "summon44.pcx"}, {"dlg_npc1.def", repainted.prayer, "prayer44.pcx"},
}
local function repaint(_e: E.Configuring, _: E.ConfiguringResult)
    if not Commanders.enhanced() then return end
    for _, one in ipairs(pictures) do
        game.rules:repaint(one[1] :: string, one[2] :: C.Frame, one[3] :: string)
    end
end

return table.freeze({
    promotion = promotion, examine = examine, captain = captain, button = button, click = click, repaint = repaint,
})
