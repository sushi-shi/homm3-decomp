--!strict
-- WoG 203. Estates I can be combined with Estates II.
local api = require("./api")
local function income(e: api.Estates, r: api.EstatesResult)
    r.extra += e.rank * 5 * e.level
end
local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.estates = true
end
local rank = require("./ids").skill.estates
local function weekly(e: api.SkillMorning,r: api.SkillMorningResult)
    if e.day<=1 or e.weekday~=1 then return end
    for i=0,e.skills[rank]-1 do
        local id = if e.estate[i]<0 then e.roll[i]%6 else e.estate[i]
        r.estate[i]=id
        local scale = if id==0 or id==2 then 2 else 1
        r.payout[id]+=(1+e.roll[3+i]%2)*scale
    end
end

return {onFactionSetup=setup, onEstates=income, onSkillMorning=weekly}
