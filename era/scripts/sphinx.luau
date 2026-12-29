--!strict
--@library
-- WoG's four Sphinxes. A hero can return while there is movement left.
local api = require("./api")
local effort = 1280

-- Fate numbers have the same meaning as in the hero's saved list.
type Gift = {kind: number, low: number, high: number}
local blessings: {Gift} = {
    {kind=5, low=1, high=3},       -- Rare resources
    {kind=7, low=1, high=3},       -- Mana
    {kind=9, low=50, high=200},    -- Experience
    {kind=15, low=1, high=6},      -- Wood
    {kind=16, low=1, high=6},      -- Ore
    {kind=17, low=1, high=2},      -- Gems
    {kind=18, low=1, high=2},      -- Mercury
    {kind=19, low=1, high=2},      -- Sulfur
    {kind=20, low=1, high=2},      -- Crystal
    {kind=21, low=100, high=500},  -- Gold
    {kind=64, low=1, high=4},      -- Wood and ore
    {kind=65, low=100, high=500},  -- Haste
}
local curses: {Gift} = {
    {kind=1, low=0, high=0},      -- Dazzled
    {kind=2, low=-1, high=-1},    -- Seal one equipped slot
    {kind=3, low=0, high=0},      -- No followers
    {kind=4, low=100, high=500},  -- Lose gold
    {kind=6, low=1, high=3},      -- Lose mana
    {kind=8, low=0, high=0},      -- Short sight
    {kind=10, low=100, high=300}, -- Slow
}
-- Each of the 41 forbidden objects has the same chance as one curse.
local firstBan, lastBan = 22, 62
local function choose(correct: boolean): Gift
    if correct then return blessings[api.draw(1, #blessings)] end
    local roll = api.draw(1, #curses + lastBan - firstBan + 1)
    if roll <= #curses then return curses[roll] end
    return {kind=firstBan + roll - #curses - 1, low=0, high=0}
end

local function visit(e: api.Visit, r: api.VisitResult, _setting: number)
    if e.site < 10 or e.site > 13 or e.riddles == 0 then return end
    r.reply = "claim"
    if e.phase == 0 then
        -- ApplySphinx chooses the riddle even when a tired hero must leave.
        r.action, r.phase = "riddle", 1
        r.riddle = api.draw(0, e.riddles - 1)
        if e.human and e.movement < effort then r.reply = "refuse"; return end
        r.movement = math.max(0, e.movement - effort)
        return
    end
    local gift = choose(e.choice == 1)
    r.action, r.fate.kind = "fate", gift.kind
    r.fate.value = if gift.low == gift.high then gift.low else api.draw(gift.low, gift.high)
    r.fate.days = api.draw(1,7)
end

return table.freeze({visit=visit})
