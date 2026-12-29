--!strict
--@option always
-- 10SSkills by igrik. A hero can learn ten secondary skills, and the window of the hero shows
-- them all. Other rules may allow still more.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult)
    rules.maxSkills = math.max(rules.maxSkills, 10)
    rules.tenSkills = true
end

return { onScenario = setup }
