--!strict
-- WoG 210. The complete set stacks with the three ordinary artifact bonuses.
local api = require("./api")

local function setup(_: api.FactionSetup,r: api.FactionSetupResult)
    r.options.resistanceII=true
end
local function factors(e: api.SkillFactors,r: api.SkillFactorsResult)
    r.resistance=10*e.rank
    r.setBonus=20
end

return {onFactionSetup=setup,onSkillFactors=factors}
