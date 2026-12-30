--!strict
-- The Market of Time takes a secondary skill away again. Each blow costs gold
-- and takes one rank in one of three cases. The first look at a skill is free.
--
--     welcome -> choose a skill -> look -> blow -> blow ... -> forgotten
--
-- `open(hero)` shows it to the person whose turn it is, from any screen.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Career = require("./class_career")

local ui = W.ui
local words = T.advanced_classes.adventure
local fee, places = 1000, 10

-- The window in ss_popup.txt and its items. The ten skills have an icon and a
-- name each, and the mark is one picture behind either of them.
export type Window = number
local window = table.freeze({market = 233})
export type Control = number
local control = table.freeze({
    shaman = 1, speech = 2, acceptText = 3, stopText = 4, iconMark = 5, nameMark = 6, acceptBox = 9,
    firstIcon = 10, lastIcon = 19, firstName = 20, lastName = 29, stopBox = 39, stop = 30721, accept = 30722,
})

local onwards, stop, done = "Continue", "Stop", "Done"

-- What the shaman says and the word on the button. With `more` another blow
-- can follow, and `over` ends the visit.
type Answer = {text: string, accept: string, more: boolean, over: boolean}

local function try(hero: W.Hero, skill: C.Skill, blow: boolean): Answer
    local function answer(text: string, accept: string, more: boolean, over: boolean): Answer
        return {text = text, accept = accept, more = more, over = over}
    end
    local owner, rank: C.Mastery, name = hero.owner, hero:rank(skill), A.lessonName(skill)
    if rank == C.mastery.none then return answer(words.marketForgotten({skill = name}), done, false, true) end
    local offer = {rank = A.rankName[rank], skill = name, gold = fee}
    if not owner or owner:resource(C.resource.gold) < fee then
        return answer(words.marketPoor(offer), onwards, false, false)
    end
    local pay = words.marketPay({gold = fee})
    if not blow then return answer(words.marketOffer(offer), pay, true, false) end
    local lowered = G.roll(1, 3) == 1
    owner:take(C.resource.gold, fee)
    if not lowered then return answer(words.marketUnchanged(offer), pay, true, false) end
    hero:setSkill(skill, rank - 1)
    Career.review(hero, false)
    if rank == C.mastery.basic then
        return answer(words.marketLastRank({rank = A.rankName[rank], skill = name}), done, true, false)
    end
    return answer(words.marketLowered(offer), pay, true, false)
end

-- The window of the mod. A click on the marked skill is the first look as well.
--
--    +----------------------+
--    |       [shaman]       |    2 the text, 3 and 4 the words on the buttons
--    |         text         |   10 to 19 the pictures of the skills
--    |  [o] name  [o] name  |   20 to 29 their names, 22 pixels a row
--    |  [o] name  [o] name  |    5 and 6 the mark behind a picture and its name
--    |    [OK]     [Stop]   |
--    +----------------------+
local function counter(w: W.Window, hero: W.Hero, known: {C.Skill}): boolean
    local hit, leave = w:part(C.control.ok), w:part(C.control.cancel)
    -- A place counts from 1, so `names` and `icons` are one less than the first.
    local marks: {Control}, names, icons = {control.iconMark, control.nameMark}, 19, 9
    local function write(number: Control, text: string)
        local item = w:part(number)
        if item then item.text = text end
    end
    local function reveal(number: Control, on: boolean)
        local item = w:part(number)
        if item then item.visible = on end
    end
    local function move(number: Control, x: number, y: number)
        local item = w:part(number)
        if item then item.x, item.y = x, y end
    end
    local function corner(place: number): (number, number)
        return if place % 2 == 1 then 36 else 180, 158 + (place - 1) // 2 * 22
    end
    local function clear()
        for place = 1, places do
            reveal(icons + place, false)
            reveal(names + place, false)
        end
        for _, mark in ipairs(marks) do reveal(mark, false) end
    end

    for _, first in ipairs({icons, names}) do
        for place = 1, places do
            local item = w:part(first + place)
            if item then item.clickable = true end
        end
    end
    for _, mark in ipairs(marks) do
        local item = w:part(mark)
        if item then item.clickable = true end
    end
    clear()
    write(control.speech, words.marketWelcome({gold = fee}))
    write(control.acceptText, onwards)
    write(control.stopText, stop)

    local skill: C.Skill? = nil
    local looked, over, chosen = false, false, false
    while true do
        local item = w:wait()
        if not item or item == leave then
            ui:sound("Wi_WS_04.wav")
            ui:sound("WoodDRClose.wav")
            break
        end
        local picked: number? = nil
        for place = 1, #known do
            if item == w:part(icons + place) or item == w:part(names + place) then picked = place end
        end
        if picked then
            skill, looked = known[picked], false
            local x, y = corner(picked)
            move(control.iconMark, x - 5, y - 2)
            move(control.nameMark, x + 119, y - 2)
            for _, mark in ipairs(marks) do reveal(mark, true) end
            if hit then hit.enabled = true end
        elseif not skill then
            if hit then hit.enabled = false end
            write(control.speech, words.marketChoose())
            for place, id in ipairs(known) do
                local x, y = corner(place)
                local icon = w:part(icons + place)
                if icon then icon.frame = id end
                write(names + place, G.name("skill", id))
                move(names + place, x + 25, y)
                reveal(icons + place, true)
                reveal(names + place, true)
            end
        elseif over then
            break
        else
            clear()
            local answer = try(hero, skill, looked)
            chosen, over = true, answer.over
            looked = looked or answer.more
            write(control.speech, answer.text)
            write(control.acceptText, answer.accept)
        end
    end
    return chosen
end

-- The same with the dialogs of the game, for a hero with many skills or
-- without the files of the mod.
local function plain(hero: W.Hero, known: {C.Skill}): boolean
    local skill: C.Skill? = nil
    local first = 1
    while not skill do
        local rows: {string} = {}
        for place = first, math.min(#known, first + places - 1) do table.insert(rows, G.name("skill", known[place])) end
        local count = #rows
        if #known > places then table.insert(rows, "More skills") end
        table.insert(rows, stop)
        local row = ui:radio(words.marketWelcome({gold = fee}), rows, #rows)
        if not row or row == #rows then return false end
        if row <= count then
            skill = known[first + row - 1]
        else
            first = if first + count > #known then 1 else first + count
        end
    end
    local looked = false
    while skill do
        local answer = try(hero, skill, looked)
        looked = true
        if not answer.more or hero:rank(skill) == C.mastery.none then
            ui:message(answer.text)
            break
        end
        if not ui:ask(answer.text) then break end
    end
    return true
end

-- Whether the hero has chosen a skill.
local function open(hero: W.Hero): boolean
    local known = table.clone(hero.skillOrder)
    table.sort(known)
    ui:sound("Warlock Bank 01.wav")
    local w = if #known <= places then ui:layout("ss_popup.txt", 233, false) else nil
    local chosen = if w then counter(w, hero, known) else plain(hero, known)
    if w then w:close() end
    ui:refresh()
    return chosen
end

local function visitor(e: E.Clicked): W.Hero?
    local town, player = e.town, e.player
    if not town or not player or not player.present or town.owner ~= player then return nil end
    local hero = town.visitor
    return if hero and hero.owner == player then hero else nil
end

-- The row of the town menu.
local function menu(e: E.Clicked, r: E.ClickedResult)
    local hero = visitor(e)
    if not hero then return end
    r.handled = true
    open(hero)
end

-- The right button on the marketplace. The game tells about the building if the
-- hero chose nothing, unless the question is next whether to tear it down.
local function inspect(e: E.Clicked, r: E.ClickedResult)
    local hero = visitor(e)
    if hero then r.handled = open(hero) or G.enabled("demolition") end
end

return table.freeze({open = open, menu = menu, inspect = inspect})
