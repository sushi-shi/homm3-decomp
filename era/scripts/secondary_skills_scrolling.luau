--!strict
-- Secondary Skills Scrolling. Pages are views over the actual learned skills.
-- The hero's acquisition order and skill count stay intact while browsing.
local s = require("./ids").skill
local api = require("./api")

local function show(e: api.HeroSkills, view: api.HeroSkillsResult)
    local learned: {number} = {}
    local listed = false
    for skill = 0, 27 do
        if e.mastery[skill] > 0 then
            if e.warfare > 0 and (skill == s.ballistics or skill == s.artillery or skill == s.firstAid) then
                if not listed then table.insert(learned, e.warfare) end
                listed = true
            else
                table.insert(learned, skill)
            end
        end
    end
    view.pages = math.max(1, math.ceil(#learned / 8))
    view.page = e.requested % view.pages
    for i = 0, 7 do
        view.skills[i] = learned[view.page * 8 + i + 1] or -1
    end
end

return { onHeroSkills = show }
