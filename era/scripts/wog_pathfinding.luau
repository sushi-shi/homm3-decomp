--!strict
-- WoG 209. Army speeds below eight use the skill's movement row.
local api = require("./api")

local function factors(e: api.SkillFactors,r: api.SkillFactorsResult)
    if e.rank>0 then r.minimumSpeed=5+e.rank end
end

return {onSkillFactors=factors}
