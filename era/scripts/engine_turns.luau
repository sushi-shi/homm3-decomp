--!strict
--@builtin
local api = require("./api")
local ids = require("./ids")

-- DaylyMonstr (0x760A5A) includes the first Monday and every owner.
-- Duplicate creatures in different slots get separate chances.
local function calendar(e: api.Turn, r: api.TurnResult)
    if e.phase~="day" or e.weekday~=1 or e.afterActors or e.subject~="summary" then return end
    if not e.relics[2] or api.profile.advanced_classes~=nil then return end
    r.walk,r.actors.scope,r.actors.count="actors","all",1
end

local function prayer(e: api.TurnActor, r: api.TurnActorResult)
    if e.subject~="hero" then return end
    local worn=false
    for i=0,18 do
        if e.hero.inventory.body[i]==ids.artifact.monstersPower then
            worn=true
            break
        end
    end
    if not worn then return end
    local choices: {number}={}
    for i=0,6 do
        if e.army[i].unit>=0 then table.insert(choices,i) end
    end
    if #choices>0 then
        r.action,r.slot="bless",choices[1+api.draw(0,#choices-1)]
    end
end

return {onTurn=api.at(4900,calendar),onTurnActor=api.at(4900,prayer)}
