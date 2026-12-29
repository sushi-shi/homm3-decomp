--!strict
--@script 30
--@option 214
-- WoG 214
local api = require("./api")
local ids = require("./ids")
local rates = require("./wog_skill_rates")

local function factors(e: api.SkillRules, r: api.SkillRulesResult)
    if e.rank > 0 then r.factor[ids.skill.armorer] = rates.armorer[math.min(3,e.rank)] end
end

return {onSkillRules=factors}
