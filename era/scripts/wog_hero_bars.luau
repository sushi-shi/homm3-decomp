--!strict
--@setting 3
-- The movement and spell point bars have independent details.
local api = require("./api")
local function bars(_: api.MapOptions,r: api.MapOptionsResult,setting: number)
    r.movement = bit32.btest(setting, 1)
    r.mana = bit32.btest(setting, 2)
end
return { onMapOptions = bars }
