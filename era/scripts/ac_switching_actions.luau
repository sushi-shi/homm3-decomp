--!strict
-- Select melee, ranged or spell targeting with 1, 2 or 3.
local api = require("./api")
local unit = require("./ids").creature

local function input(e: api.ScreenInput, r: api.ScreenInputResult)
    if not e.down or e.screen~="battle" or e.device~="keyboard" or not e.localSide then return end
    if e.actor<0 or e.actor==unit.astralSpiritA or e.actor==unit.astralSpiritD then return end
    if e.key==49 then r.action="melee"
    elseif e.key==50 then r.action="ranged"
    elseif e.key==51 then r.action="magic" end
end
return {onScreenInput=input}
