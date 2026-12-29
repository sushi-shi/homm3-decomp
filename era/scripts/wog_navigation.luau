--!strict
--@script 30
--@option 208
-- WoG 208. Every stack of a hero in a boat gets the skill level as attack and defense,
-- those that come during the battle too.
local api = require("./api")

local function factors(e: api.SkillRules, r: api.SkillRulesResult)
    local bonus = math.min(3,e.rank)
    r.seaAttack += bonus
    r.seaDefense += bonus
end

return {onSkillRules=factors}
