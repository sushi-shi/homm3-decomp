--!strict
-- Limit the attacking hero's net Skeleton gain, after replacing losses.
local api = require("./api")
local unit = require("./ids").creature

local function limit(e: api.RaiseArmy, r: api.RaiseArmyResult)
    if not e.current or not e.attacker or e.skill==0 then return end
    if e.unit~=unit.skeleton and e.unit~=unit.skeletonWarrior then return end
    -- The source has two strict comparisons and leaves exactly 15000 uncapped.
    if e.initial<800 or e.initial==15000 then return end
    local net=e.initial//(if e.initial<15000 then 10 else 20)
    r.gain=math.min(r.gain,math.max(0,e.initial+net-e.surviving))
end
return {onRaiseArmy=limit}
