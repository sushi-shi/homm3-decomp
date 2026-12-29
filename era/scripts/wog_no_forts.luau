--!strict
--@setting 0
--@script 131
--@option 131 144&1
-- WoG Scripts 131. Setting 1 also enables 144 (exempt AI towns).
local api = require("./api")

local function setup(e: api.StartingTown, r: api.StartingTownResult, humanOnly: number)
    r.removeForts = e.owner == -1 or e.human or humanOnly ~= 1
end

return { onStartingTown = setup }
