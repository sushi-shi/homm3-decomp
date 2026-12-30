--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")

-- Which places the curse of a locked slot takes.
export type Lock = number
local lock = table.freeze({any = -1})

type Fate = {kind: C.Fate, low: number, high: number}
local blessings: {Fate} = {
    {kind = 5, low = 1, high = 3},      -- Rare resources
    {kind = 7, low = 1, high = 3},      -- Mana
    {kind = 9, low = 50, high = 200},   -- Experience
    {kind = 15, low = 1, high = 6},     -- Wood
    {kind = 16, low = 1, high = 6},     -- Ore
    {kind = 17, low = 1, high = 2},     -- Gems
    {kind = 18, low = 1, high = 2},     -- Mercury
    {kind = 19, low = 1, high = 2},     -- Sulfur
    {kind = 20, low = 1, high = 2},     -- Crystal
    {kind = 21, low = 100, high = 500}, -- Gold
    {kind = 64, low = 1, high = 4},     -- Wood and ore
    {kind = 65, low = 100, high = 500}, -- Haste
}
local curses: {Fate} = {
    {kind = 1, low = 0, high = 0},      -- Dazzled
    {kind = 2, low = -1, high = -1},    -- Locked slot
    {kind = 3, low = 0, high = 0},      -- No followers
    {kind = 4, low = 100, high = 500},  -- Lose gold
    {kind = 6, low = 1, high = 3},      -- Lose mana
    {kind = 8, low = 0, high = 0},      -- Short sight
    {kind = 10, low = 100, high = 300}, -- Slow
}

local function fate(correct: boolean): Fate
    if correct then return blessings[G.roll(0, #blessings - 1) + 1] end
    -- Each of the 41 banned visits has the weight of an ordinary curse.
    local index = G.roll(0, #curses + 40)
    if index < #curses then return curses[index + 1] end
    return {kind = 22 :: C.Fate + index - #curses, low = 0, high = 0}
end

-- Compare words case-insensitively. Any run of whitespace separates two
-- words, and whitespace at either end of the answer is immaterial.
local function words(text: string): string
    local parts: {string} = {}
    local first = 0
    for i = 1, #text do
        local c = string.byte(text, i)
        if c == 32 or (c >= 9 and c <= 13) then
            if first ~= 0 then table.insert(parts, string.sub(text, first, i - 1)) end
            first = 0
        elseif first == 0 then
            first = i
        end
    end
    if first ~= 0 then table.insert(parts, string.sub(text, first)) end
    return string.upper(table.concat(parts, " "))
end

-- The riddles of the Sphinx with their answers, one in each row, and the
-- texts around them.
local riddles, texts = "zsphinx0.txt", "zmess00.txt"
-- The columns of a riddle. More answers can follow the first one.
export type RiddleColumn = number
local riddleColumn = table.freeze({question = 0, answer = 1})
-- The rows of the texts, and their only column.
export type Message = number
local message = table.freeze({tired = 18, caption = 122, right = 190, wrong = 191})
export type Column = number
local column = table.freeze({message = 0})

local function known(row: C.Amount, answer: string): boolean
    if answer == "" then return false end
    local column: RiddleColumn = 1
    local text = W.game:cell(riddles, row, column)
    while text do
        if words(text) == answer then return true end
        column += 1
        text = W.game:cell(riddles, row, column)
    end
    return false
end

-- The Sphinxes among the buildings that WoG adds, by their subtypes.
export type Monument = number
local monument = table.freeze({firstSphinx = 10, lastSphinx = 13})

-- WoG has four Sphinxes on Pyramids. An answer takes effort, and right or
-- wrong the visitor meets a fate. The computer knows all the answers.
local function sphinx(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    if not hero or not place or place.site ~= C.object.pyramid or place.variant < 10 :: Monument
        or place.variant > 13 :: Monument then return end
    local ui, game, effort = W.ui, W.game, 1280
    local count: C.Amount = 0
    while game:cell(riddles, count, 0 :: RiddleColumn) do count += 1 end
    if count == 0 then return end
    r.handled = true
    local row: C.Amount = G.roll(0, count - 1)
    if e.human and hero.movement < effort then
        ui:message(game:cell(texts, message.tired, 0 :: Column) or "")
        return
    end
    hero.movement = math.max(0, hero.movement - effort)
    local correct = true
    if e.human then
        local answer = ui:input(game:cell(riddles, row, 0 :: RiddleColumn) or "",
            game:cell(texts, message.caption, 0 :: Column) or "", 63)
        correct = answer ~= nil and known(row, words(answer))
    end
    local gift = fate(correct)
    local value = G.roll(gift.low, gift.high)
    hero:afflict(gift.kind, value, G.roll(1, 7), true)
    if e.human then
        ui:message(game:cell(texts, if correct then message.right else message.wrong, 0 :: Column) or "")
        ui:refresh()
    end
end

return table.freeze({
    lock = lock, riddleColumn = riddleColumn, message = message, column = column, monument = monument,
    sphinx = sphinx})
