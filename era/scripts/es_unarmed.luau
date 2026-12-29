--!strict
-- ERA Scripts 728. Setting a land speed enables transfers of the last stack.
local api = require("./api")

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.unarmedSpeed = 3
end

return { onScenario = setup }
