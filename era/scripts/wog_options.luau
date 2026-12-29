--!strict
--@setting 3638
--@option 0&1 1=1 1&2=0 2=1 2&4=0 4=1 4&16=0 5&32=2 7&128 8&256 9&512 10&1024 902&2048 903&4096
--@without 5=2 9 10 902
-- WoG's "Hard-Coded Options": 1 level 8 dwellings like others (0), 2 experience
-- for arrow towers (1), 4 leaving troops (2), 16 demolition of towns (4), 32
-- WoGification preference (ERA keeps the WoG rules active), 128
-- dwellings add up creatures (7), 256 dwellings add up guards (8), 512 Sylvan
-- Centaurs (9), 1024 left troops join again (10), 2048 leaving artifacts (902),
-- 4096 no cheats (903). Bits 8 and 64 stay free: options 3 and 6, the
-- Commanders, belong to wog_commanders.
local api = require("./api")
local engine = require("./wog_engine")

local function options(_: api.EngineOptions, r: api.EngineOptionsResult)
    local o, on = engine.option, engine.on
    r.normalDwellings = on(o.normalDwellings)
    r.towers = on(o.towers)
    r.leaveTroops, r.leaveArtifacts, r.rejoin = on(o.leaveTroops), on(o.leaveArtifacts), on(o.rejoin)
    r.demolition, r.everyMap = on(o.demolition), on(o.everyMap)
    r.gatherCreatures, r.gatherGuards = on(o.gatherCreatures), on(o.gatherGuards)
    r.centaurs = on(o.centaurs)
    r.noCheats = on(o.noCheats)
end

return {onEngineOptions = options}
