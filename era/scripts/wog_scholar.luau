--!strict
--@script 30
--@option 211
-- WoG 211. Once a week a hero may learn a spell that Wisdom and Scholar allow.
local api = require("./api")
local say = require("./text_wog_30").say

local function research(e: api.Research, r: api.ResearchResult)
    if e.scholar < 1 then return end
    -- The roll comes before the look for a spell book.
    local roll = api.draw(0, 99) + 10*(e.scholar-1)
    if not e.book or roll <= 59 then return end
    local pool: {number} = {}
    for spell = 0, 69 do
        local level = e.level[spell]
        if level > 0 and level <= 2+e.wisdom and level <= 1+e.scholar then table.insert(pool, spell) end
    end
    if #pool == 0 then return end
    local pick = if #pool > 1 then api.draw(0, #pool-1) else 0
    r.spell = pool[pick+1]
    r.notice = say(148016, {Z700=e.hero})
end

return {onResearch=research}
