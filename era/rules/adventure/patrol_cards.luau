--!strict
-- The window in which a hero meets somebody at night.
-- +--------------------------------+
-- | [hero]  [title of   ] [visitor]|
-- |         [the event  ]          |
-- |  what the hero meets           |
-- |     [card]   [card]   [card]   |
-- |      sign     sign     sign    |
-- | [no]       question?      [ok] |
-- |     hint of the item below     |
-- +--------------------------------+
local C = require("../api/catalog")
local W = require("../api/world")
local words = require("../api/text").night_patrols

-- What a picture shows: a resource, an artifact, a creature, a primary skill,
-- experience or mana by the names of `C.picture`, or one of these two.
export type Motif = number
local motif = table.freeze({face = -1, goods = 7})
-- Which artifact, creature or face it is. The other pictures need none.
export type Detail = number
local detail = table.freeze({none = 0})
-- The faces, frames of opt795he.def. A merchant has one for each resource, an
-- instructor one for each group of troops and a mentor one for each primary skill.
export type Guest = number
local guest = table.freeze({
    captive = 0, collector = 1, necromancer = 2, merchant = 3, instructor = 10, mentor = 14, spirit = 18,
})
export type Picture = {read kind: Motif, read id: Detail}
export type Card = {read kind: Motif, read id: Detail, read caption: string}
export type Offer = {
    -- Whether a hero of the computer accepts.
    read pick: boolean,
    read visitor: Picture,
    read story: string,
    read question: string,
    read cards: {Card},
    -- The player may look at the hero before the answer.
    read look: boolean,
}

local picture = C.picture
-- The window, by its number in the files opt795_2.txt and opt795_3.txt.
export type Dialog = number
local dialog = table.freeze({encounter = 77})
-- Its items. The next card and its sign follow after `step`.
export type Part = number
local part = table.freeze({
    accept = 1, decline = 2, story = 7, question = 8, border = 9, portrait = 10, visitor = 12, card = 14, sign = 15,
    title = 30,
})
local step = 3
local accept, decline, line, question, frame, portrait, visitor =
    part.accept, part.decline, part.story, part.question, part.border, part.portrait, part.visitor
-- The frames that do not follow from the number of a thing: experience and mana
-- in opt795ps.def, and goods of all kinds in BoRes.def.
export type Figure = number
local figure = table.freeze({experience = 4, spellPoints = 5, goods = 8})

local function primary(kind: Motif): boolean
    return kind >= picture.primarySkillAttack
end

local function draw(window: W.Window, number: C.Control, kind: Motif, id: Detail)
    local item = window:part(number)
    if not item then return end
    local file, index: Figure = "opt795he.def", id
    if kind == picture.monster then file, index = "twcrport.def", id + 2
    elseif kind == picture.artifact then file = "artifact.def"
    elseif kind == picture.mana then file, index = "opt795ps.def", figure.spellPoints
    elseif primary(kind) then file, index = "opt795ps.def", kind - picture.primarySkillAttack
    elseif kind == picture.experience then file, index = "opt795ps.def", figure.experience
    elseif kind >= 0 then file, index = "BoRes.def", if kind > C.resource.gold then figure.goods else kind end
    item.picture = file
    item.frame = index
end

local function write(window: W.Window, number: C.Control, text: string)
    local item = window:part(number)
    if item then item.text = text end
end

local function hint(window: W.Window, number: C.Control, text: string)
    local item = window:part(number)
    if item then item.hint = text end
end

-- `kind` is the picture of the title. "look" when the player has been to the
-- hero screen, where the army may have changed.
local function ask(hero: W.Hero, kind: C.Frame, offer: Offer): "accept" | "decline" | "look"
    local three = #offer.cards > 2
    local window = W.ui:layout(if three then "opt795_3.txt" else "opt795_2.txt", dialog.encounter, false)
    if not window then
        return if W.ui:ask(offer.story .. "\n\n" .. offer.question) then "accept" else "decline"
    end
    local face = window:part(portrait)
    if face then face.picture = hero.portrait end
    draw(window, visitor, offer.visitor.kind, offer.visitor.id)
    write(window, line, offer.story)
    write(window, question, offer.question)
    local heading = window:part(part.title)
    if heading then heading.frame = kind end
    for i, one in ipairs(offer.cards) do
        -- With two of them the place in the middle is empty.
        local place = if i == 2 and not three then 2 else i - 1
        draw(window, part.card + step * place, one.kind, one.id)
        write(window, part.sign + step * place, one.caption)
    end
    hint(window, accept, words.accept())
    hint(window, decline, words.decline())
    hint(window, frame, words.inspect())
    local border = window:part(frame)
    if border then border.clickable = offer.look end
    local answer: "accept" | "decline" | "look" = "decline"
    while true do
        local item = window:wait()
        if not item or item == window:part(decline) then break end
        if item == window:part(accept) then
            answer = "accept"
            break
        elseif item == border then
            answer = "look"
            break
        end
    end
    window:close()
    if answer == "look" then hero:open("screen") end
    return answer
end

return table.freeze({motif = motif, detail = detail, guest = guest, ask = ask})
