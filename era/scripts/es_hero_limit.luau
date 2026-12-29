--!strict
--@setting 5
--@option 732
-- ERA Scripts 732. Number of active adventure map heroes per player.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult, limit: number)
    rules.maxHeroes = if limit >= 1 and limit <= 8 then limit else 8
end

return { onScenario = setup }
