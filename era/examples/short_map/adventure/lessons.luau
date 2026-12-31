--!strict
local E = require("../api/events")

local function limit(_: E.ObjectNumber, r: E.ObjectNumberResult)
    r.value = math.min(r.value, 2000)
end

return table.freeze({limit = limit})
