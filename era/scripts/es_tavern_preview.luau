--!strict
-- ERA Scripts, tavern hero preview. Open an inspectable, read-only hero window.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult)
    rules.tavernPreview = true
end

return { onScenario = setup }
