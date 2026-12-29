--!strict
--@script 30
--@option 210
-- WoG 210. ERA Scripts' option 777 switches it off (library, line 108). The complete set stacks with the three ordinary artifact bonuses.
local api = require("./api")

local ids = require("./ids")
local rates = require("./wog_skill_rates")
local replaced = api.profile.es_enhanced_resistance ~= nil

local function setup(_: api.FactionSetup,r: api.FactionSetupResult)
    if not replaced then r.options.resistanceII=true end
end
local function factors(e: api.SkillRules, r: api.SkillRulesResult)
    if replaced then return end
    if e.rank > 0 then r.factor[ids.skill.resistance] = rates.magic[math.min(3,e.rank)] end
    local a = ids.artifact
    r.setPieces[0] = a.garnitureOfInterference
    r.setPieces[1] = a.surcoatOfCounterpoise
    r.setPieces[2] = a.bootsOfPolarity
    r.suppressor = a.orbOfVulnerability
    r.setBonus = 20
end

return {onFactionSetup=setup,onSkillRules=factors}
