--!strict
--@script 742
--@option 742
-- WoG Scripts 742. Keep only the A D H M S m bonus rows.
local api = require("./api")
local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.basicRanks = true
end
return { onScenario = setup }
