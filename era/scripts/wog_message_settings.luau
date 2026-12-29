--!strict
--@setting 0
-- WoG 185. Defaults can be changed independently for each player in a save.
local api = require("./api")
local function defaults(_: api.MapOptions,r: api.MapOptionsResult,setting: number)
    r.messages = true
    r.muted = bit32.band(setting, 15)
end
return { onMapOptions = defaults }
