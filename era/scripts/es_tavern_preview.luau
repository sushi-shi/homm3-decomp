--!strict
--@option ?
-- Original bug, probably (interface - tavern hero preview.erm:1): the
-- release has "ZV SE2" in place of "ZVSE2". Neither handler runs. The
-- port offers the intended behavior separately from the release presets.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult)
    rules.tavernPreview = true
end

return { onScenario = setup }
