--!strict
--@script 30
--@option 213
-- WoG 213. ERA Scripts' option 789 switches it off (library, line 134).
local api = require("./api")

local ids = require("./ids")
local rates = require("./wog_skill_rates")

local function factors(e: api.SkillRules, r: api.SkillRulesResult)
    if e.rank > 0 and api.profile.es_critical_sorcery == nil then
        r.factor[ids.skill.sorcery] = rates.magic[math.min(3,e.rank)]
    end
end

return {onSkillRules=factors}
