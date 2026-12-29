--!strict
-- WoG 214
local api = require("./api")
local ranks = {10,15,20}

local function factors(e: api.SkillFactors,r: api.SkillFactorsResult)
    if e.rank>0 then r.defense=ranks[e.rank] end
end

return {onSkillFactors=factors}
