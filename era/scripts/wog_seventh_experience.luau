--!strict
--@script 245
--@option 245
-- WoG Scripts 245, halve the experience multiplier of tier seven.
local api = require("./api")
local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.halfSeventh = true
end
return { onScenario = setup }
