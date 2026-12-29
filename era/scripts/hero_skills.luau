--!strict
--@library
local api = require("./api")
local s = require("./ids").skill

-- Joined Warfare occupies the first machine position and keeps the hero's
-- selected icon, including after rebirth.
local function learned(mastery: {read [number]: number}, warfare: number): {number}
    local result: {number} = {}
    local listed = false
    for skill = 0, 27 do
        if mastery[skill] > 0 then
            if warfare > 0 and (skill == s.ballistics or skill == s.artillery or skill == s.firstAid) then
                if not listed then table.insert(result, warfare) end
                listed = true
            else
                table.insert(result, skill)
            end
        end
    end
    return result
end

local function layout(e: api.HeroSheet, r: api.HeroSheetResult, order: {number}, page: number, pages: number)
    r.layout, r.total, r.page, r.pages = true, #order, page, pages
    for i = 0, 9 do
        local slot = r.slots[i]
        local skill = if i < e.places then order[page * e.places + i + 1] or -1 else -1
        slot.skill = skill
        slot.rank = if skill < 0 then 0 elseif e.view == "level" then e.promotions[i] else e.ranks[skill]
    end
end

return table.freeze({learned=learned, layout=layout})
