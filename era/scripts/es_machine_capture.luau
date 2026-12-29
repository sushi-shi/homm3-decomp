--!strict
-- ERA Scripts 737
local api = require("./api")
local text = require("./english").es737

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.captureMachines = true
    r.machineDiscard = text.heroScr
end

return { onScenario = setup }
