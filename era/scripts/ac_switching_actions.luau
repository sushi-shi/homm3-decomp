--!strict
--@option always
-- Select melee, ranged or spell targeting with 1, 2 or 3.
local api = require("./api")
local unit = require("./ids").creature

local function input(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if not e.down or e.screen ~= "battle" or e.key ~= "digit" or not e.localSide then return end
    if e.actor < 0 or e.actor == unit.astralSpiritA or e.actor == unit.astralSpiritD then return end
    if e.digit == 1 then r.action, r.mode = "mode", "melee"
    elseif e.digit == 2 then r.action, r.mode = "mode", "ranged"
    elseif e.digit == 3 then r.action, r.mode = "mode", "magic" end
end
return {onScreenCommand=input}
