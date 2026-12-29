--!strict
--@option ?
-- A hero's Ballista shot leaves Blind on a surviving target.
local api = require("./api")
local unit = require("./ids").creature

local function shot(e: api.FiringEffect, r: api.FiringEffectResult)
    if e.unit==unit.ballista and e.hero>=0 and e.blind>0 then r.preserveBlind=true end
end
return {onFiringEffect=shot}
