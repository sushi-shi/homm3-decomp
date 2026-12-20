--!strict
-- ERA Scripts 767
local api = require("./api")

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.moraleMin, r.moraleMax = -12, 24
end

return { onScenario = setup }
