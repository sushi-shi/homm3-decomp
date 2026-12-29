--!strict
--@script 75
--@option 216
-- WoG 216. The lowest total gold differences are selected first.
local api = require("./api")
local say = require("./text_wog_75").say
local function setup(_: api.FactionSetup,r: api.FactionSetupResult)
    r.options.resistance = true
end

local function disarm(e: api.Disarm,r: api.DisarmResult)
    local lowest: {number} = {}
    for i=1,e.resistance do lowest[i]=-1 end
    for i=0,6 do
        if e.loss[i]<=0 then continue end
        local highest=1
        for j=2,e.resistance do
            local a,b=lowest[highest],lowest[j]
            if a>=0 and (b<0 or e.loss[b]>e.loss[a]) then highest=j end
        end
        local slot=lowest[highest]
        if slot and (slot<0 or e.loss[i]<=e.loss[slot]) then lowest[highest]=i end
    end
    for _,slot in lowest do
        if slot>=0 then r.replace[slot]=true end
    end
end

local function notice(e: api.DisarmNotice,r: api.DisarmNoticeResult)
    local enemy = if e.defender == "" then say("wog.216.neutral") else e.defender .. say("wog.216.hero")
    r.message = say("wog.216.msg",{hero=e.hero,whom=say(if e.female then "wog.whom1" else "wog.whom0"),
        endStr=enemy})
end
return {onFactionSetup=setup,onDisarm=disarm,onDisarmNotice=notice}
