--!strict
local api = require("./api")
local function enable(_: api.MapOptions, r: api.MapOptionsResult)
    r.signs = true
end
return { onMapOptions = enable }
