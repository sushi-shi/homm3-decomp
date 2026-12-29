--!strict
local api = require("./api")
local function enable(_: api.MapOptions, r: api.MapOptionsResult)
    r.quickChoice = true
end
return { onMapOptions = enable }
