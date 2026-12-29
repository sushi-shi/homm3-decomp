--!strict
--@builtin
local api = require("./api")
local skills = require("./hero_skills")

-- A meeting or overview has eight slots even with ten on the full
-- sheet. Old saves can contain learned skills displaced by a page.
local function sheet(e: api.HeroSheet, r: api.HeroSheetResult)
    if r.layout or e.view == "career" or e.view == "details" or e.view == "officer" then return end
    local order: {number} = {}
    if e.view == "level" then
        for i = 0, e.offers - 1 do table.insert(order, e.choices[i]) end
    else
        local learned = skills.learned(e.mastery, e.warfare)
        for i = 1, e.count do
            for _, skill in learned do
                if e.order[skill] == i then table.insert(order, skill) end
            end
        end
    end
    skills.layout(e, r, order, 0, 1)
end

return { onHeroSheet = api.at(-100, sheet) }
