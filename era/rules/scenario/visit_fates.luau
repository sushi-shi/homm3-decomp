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
    {kind = C.fate.gainsRare, low = 1, high = 3},
    {kind = C.fate.gainsMana, low = 1, high = 3},
    {kind = C.fate.gainsExperience, low = 50, high = 200},
    {kind = C.fate.gainsWood, low = 1, high = 6},
    {kind = C.fate.gainsOre, low = 1, high = 6},
    {kind = C.fate.gainsGems, low = 1, high = 2},
    {kind = C.fate.gainsMercury, low = 1, high = 2},
    {kind = C.fate.gainsSulfur, low = 1, high = 2},
    {kind = C.fate.gainsCrystal, low = 1, high = 2},
    {kind = C.fate.gainsGold, low = 100, high = 500},
    {kind = C.fate.gainsWoodAndOre, low = 1, high = 4},
    {kind = C.fate.hastened, low = 100, high = 500},
}
local curses: {Fate} = {
    {kind = C.fate.dazzled, low = 0, high = 0},
    {kind = C.fate.lockedPlace, low = lock.any, high = lock.any},
    {kind = C.fate.noFollowers, low = 0, high = 0},
    {kind = C.fate.losesGold, low = 100, high = 500},
    {kind = C.fate.losesMana, low = 1, high = 3},
    {kind = C.fate.shortSighted, low = 0, high = 0},
    {kind = C.fate.slowed, low = 100, high = 300},
}

local function fate(correct: boolean): Fate
    if correct then return blessings[G.roll(0, #blessings - 1) + 1] end
    -- Each of the 41 banned visits has the weight of an ordinary curse.
    local index = G.roll(0, #curses + 40)
    if index < #curses then return curses[index + 1] end
    return {kind = C.fate.waterWheelForbidden + index - #curses, low = 0, high = 0}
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
-- The rows of the texts.
export type Message = number
local message = table.freeze({tired = 18, caption = 122, right = 190, wrong = 191})

local function known(row: C.Amount, answer: string): boolean
    if answer == "" then return false end
    local column: RiddleColumn = riddleColumn.answer
    local text = W.game:cell(riddles, row, column)
    while text do
        if words(text) == answer then return true end
        column += 1
        text = W.game:cell(riddles, row, column)
    end
    return false
end

local function isSphinx(landmark: C.Landmark): boolean
    return landmark >= C.landmark.firstSphinx and landmark <= C.landmark.fourthSphinx
end

-- WoG has four Sphinxes on Pyramids. An answer takes effort, and right or
-- wrong the visitor meets a fate. The computer knows all the answers.
local function sphinx(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    if not hero or not place or place.site ~= C.object.pyramid or not isSphinx(place.variant) then return end
    local ui, game, effort = W.ui, W.game, 1280
    local count: C.Amount = 0
    while game:cell(riddles, count, riddleColumn.question) do count += 1 end
    if count == 0 then return end
    r.handled = true
    local row: C.Amount = G.roll(0, count - 1)
    if e.human and hero.movement < effort then
        ui:message(game:cell(texts, message.tired, 0) or "")
        return
    end
    hero.movement = math.max(0, hero.movement - effort)
    local correct = true
    if e.human then
        local answer = ui:input(game:cell(riddles, row, riddleColumn.question) or "",
            game:cell(texts, message.caption, 0) or "", 63)
        correct = answer ~= nil and known(row, words(answer))
    end
    local gift = fate(correct)
    local value = G.roll(gift.low, gift.high)
    hero:afflict(gift.kind, value, G.roll(1, 7), true)
    if e.human then
        ui:message(game:cell(texts, if correct then message.right else message.wrong, 0) or "")
        ui:refresh()
    end
end

return table.freeze({
    lock = lock, riddleColumn = riddleColumn, message = message,
    sphinx = sphinx})
