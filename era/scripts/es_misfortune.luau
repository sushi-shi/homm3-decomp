--!strict
--@option 767
-- ERA Scripts 767
-- The limits hold for the rolls in battle and for the luck of a stack in
-- a hero's army. The original leaves the luck and morale of heroes, and
-- the morale shown for a stack in an army, at three points.
local api = require("./api")

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.moraleMin, r.moraleMax = -12, 24
    r.luckMin, r.luckMax = -12, 24
end

return { onScenario = setup }
