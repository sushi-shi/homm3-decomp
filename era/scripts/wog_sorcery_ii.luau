--!strict
-- WoG 213
local api = require("./api")

local function factors(e: api.SkillFactors,r: api.SkillFactorsResult)
    r.sorcery=10*e.rank
end

return {onSkillFactors=factors}
