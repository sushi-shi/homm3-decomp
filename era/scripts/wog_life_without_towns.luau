--!strict
--@script 250
--@option 250
-- WoG Scripts 250 by daemon_n. A player with no heroes or towns still loses.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult)
    rules.allowTownless = true
end

return { onScenario = setup }
