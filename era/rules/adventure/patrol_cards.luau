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

-- A resource, an artifact, a creature, a primary skill, experience or mana.
-- 7 stands for goods of all kinds and -1 for one of the faces.
export type Picture = {read kind: number, read id: number}
export type Card = {read kind: number, read id: number, read caption: string}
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
local accept, decline, line, question, frame, portrait, visitor = 1, 2, 7, 8, 9, 10, 12
local card, sign, step, title = 14, 15, 3, 30

local function draw(window: W.Window, number: number, kind: number, id: number)
    local item = window:part(number)
    if not item then return end
    local file, index = "opt795he.def", id
    if kind == picture.monster then file, index = "twcrport.def", id + 2
    elseif kind == picture.artifact then file = "artifact.def"
    elseif kind == picture.mana then file, index = "opt795ps.def", 5
    elseif kind >= picture.primarySkillAttack then file, index = "opt795ps.def", kind - picture.primarySkillAttack
    elseif kind == picture.experience then file, index = "opt795ps.def", 4
    elseif kind >= 0 then file, index = "BoRes.def", if kind > C.resource.gold then 8 else kind end
    item.picture = file
    item.frame = index
end

local function write(window: W.Window, number: number, text: string)
    local item = window:part(number)
    if item then item.text = text end
end

local function hint(window: W.Window, number: number, text: string)
    local item = window:part(number)
    if item then item.hint = text end
end

-- `kind` is the picture of the title. "look" when the player has been to the
-- hero screen, where the army may have changed.
local function ask(hero: W.Hero, kind: number, offer: Offer): "accept" | "decline" | "look"
    local three = #offer.cards > 2
    local window = W.ui:layout(if three then "opt795_3.txt" else "opt795_2.txt", 77, false)
    if not window then
        return if W.ui:ask(offer.story .. "\n\n" .. offer.question) then "accept" else "decline"
    end
    local face = window:part(portrait)
    if face then face.picture = hero.portrait end
    draw(window, visitor, offer.visitor.kind, offer.visitor.id)
    write(window, line, offer.story)
    write(window, question, offer.question)
    local heading = window:part(title)
    if heading then heading.frame = kind end
    for i, one in ipairs(offer.cards) do
        -- With two of them the place in the middle is empty.
        local place = if i == 2 and not three then 2 else i - 1
        draw(window, card + step * place, one.kind, one.id)
        write(window, sign + step * place, one.caption)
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

return table.freeze({ask = ask})
