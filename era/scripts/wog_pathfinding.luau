--!strict
--@script 30
--@option 209
-- WoG 209. Army speeds below eight use the skill's movement row.
local api = require("./api")

local function factors(e: api.SkillRules, r: api.SkillRulesResult)
    if e.rank > 0 then
        for slowest = 0,7 do
            r.speed[slowest] = 5 + math.min(3,e.rank)
        end
    end
end

return {onSkillRules=factors}
