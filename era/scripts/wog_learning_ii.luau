--!strict
-- WoG 205. Stop the daily award when only one player remains.
local api = require("./api")
local learning = require("./ids").skill.learning

local function morning(e: api.SkillMorning,r: api.SkillMorningResult)
    if e.day>1 and e.rivals then r.experience = 100*e.skills[learning] end
end

return {onSkillMorning=morning}
