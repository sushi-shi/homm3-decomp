--!strict
--@script 75
--@option 218
-- WoG 218. Replace the placement phase with a speed bonus.
local api = require("./api")

local function tactics(e: api.FieldTactics,r: api.FieldTacticsResult)
    r.speed,r.replace = e.tactics,true
end

return {onFieldTactics=tactics}
