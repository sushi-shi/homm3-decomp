--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")

-- Map object ID to the fate recorded on the hero. All shrines and dwellings
-- share their respective bans, while each cartographer chart has its own.
local forbidden: {[number]: number} = {
    [109] = 22, -- Water Wheel
    [17] = 23, [20] = 23, [216] = 23, [217] = 23, [218] = 23,
    [4] = 24,   -- Arena
    [61] = 25,  -- School of Power
    [32] = 26,  -- Garden of Revelation
    [100] = 27, -- Training Grounds
    [41] = 28,  -- Library
    [23] = 29,  -- Defense Tower
    [51] = 30,  -- Mercenary Camp
    [47] = 31,  -- School of Magic
    [104] = 32, -- University
    [107] = 33, -- School of War
    [113] = 34, -- Witch Hut
    [103] = 35, -- Subterranean Gate
    [101] = 36, -- Treasure Chest
    [55] = 37,  -- Mystical Garden
    [79] = 38,  -- Resource
    [97] = 39,  -- Thieves' Den
    [31] = 40,  -- Fountain of Youth
    [84] = 41,  -- Crypt
    [35] = 42,  -- Hill Fort
    [88] = 43, [89] = 43, [90] = 43,
    [42] = 44,  -- Lighthouse
    [7] = 48,   -- Black Market
    [43] = 49, [44] = 49, -- One-way monolith
    [57] = 50,  -- Obelisk
    [60] = 51,  -- Pillar of Fire
    [99] = 52,  -- Trading Post
    [62] = 54,  -- Prison
    [58] = 55,  -- Observatory
    [80] = 56,  -- Sanctuary
    [81] = 57,  -- Scholar
    [94] = 58,  -- Stables
    [102] = 59, -- Tree of Knowledge
    [95] = 60,  -- Tavern
    [49] = 61,  -- Magic Well
    [111] = 62, -- Whirlpool
}

local function curse(site: E.Adventure): number?
    if site.object == 13 then
        local charts = {47, 45, 46}
        return charts[site.subtype + 1]
    elseif site.object == 63 and site.subtype == 0 then
        return 53 -- Only the plain pyramid.
    end
    return forbidden[site.object]
end

local function blocked(site: E.Adventure, gate: E.AdventureAccess): boolean
    if gate.haunted then
        local player = site.wallet.player
        if gate.garrison and gate.owner == player then return false end
        local age = site.day - gate.destroyed
        return age < gate.duration or (age == gate.duration and gate.destroyer ~= player)
    end
    local ban = curse(site)
    return ban ~= nil and gate.fates[ban]
end

type Fate = {kind: number, low: number, high: number}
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
    return {kind = 22 + index - #curses, low = 0, high = 0}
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
local tired, caption, right, wrong = 18, 122, 190, 191

local function known(row: number, answer: string): boolean
    if answer == "" then return false end
    local column = 1
    local text = W.game:cell(riddles, row, column)
    while text do
        if words(text) == answer then return true end
        column += 1
        text = W.game:cell(riddles, row, column)
    end
    return false
end

-- WoG has four Sphinxes on Pyramids. An answer takes effort, and right or
-- wrong the visitor meets a fate. The computer knows all the answers.
local function sphinx(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    if not hero or not place or place.site ~= C.object.pyramid or place.variant < 10 or place.variant > 13 then return end
    local ui, game, effort = W.ui, W.game, 1280
    local count = 0
    while game:cell(riddles, count, 0) do count += 1 end
    if count == 0 then return end
    r.handled = true
    local row = G.roll(0, count - 1)
    if e.human and hero.movement < effort then
        ui:message(game:cell(texts, tired, 0) or "")
        return
    end
    hero.movement = math.max(0, hero.movement - effort)
    local correct = true
    if e.human then
        local answer = ui:input(game:cell(riddles, row, 0) or "", game:cell(texts, caption, 0) or "", 63)
        correct = answer ~= nil and known(row, words(answer))
    end
    local gift = fate(correct)
    local value = G.roll(gift.low, gift.high)
    hero:afflict(gift.kind, value, G.roll(1, 7), true)
    if e.human then
        ui:message(game:cell(texts, if correct then right else wrong, 0) or "")
        ui:refresh()
    end
end

return table.freeze({blocked = blocked, sphinx = sphinx})
