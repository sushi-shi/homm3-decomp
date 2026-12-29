--!strict
--@option 730
-- ERA Scripts 730. Combinations take only the slot of the assembled artifact.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult)
    rules.singleSlot = true
end

return { onScenario = setup }
