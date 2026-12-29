--!strict
--@option always
-- ERA Scripts, artifact helper. Show the description on an unmodified right click.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult)
    rules.artifactInfo = true
end

return { onScenario = setup }
