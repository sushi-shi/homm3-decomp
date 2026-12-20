--!strict
-- WoG 215. Human players can suspend daily Rogue recruitment by hero.
local api = require("./api")
local scout = require("./ids").skill.scouting

local function morning(e: api.SkillMorning,r: api.SkillMorningResult)
    local rank=e.skills[scout]
    if e.day<=1 or rank==0 or (e.disabled and not e.ai) then return end
    r.rogues = 2*rank-1 + (if e.speculum then 1 else 0) + (if e.spyglass then 1 else 0)
end

local function setup(_: api.FactionSetup,r: api.FactionSetupResult)
    r.options.rogues = true
end
return {onFactionSetup=setup,onSkillMorning=morning}
