--!strict
--@setting 12
--@option 824
-- ERA Scripts 824 by igrik. Respect a larger limit requested by another mod.
local api = require("./api")

local function setup(_event: api.Scenario, rules: api.ScenarioResult, limit: number)
    rules.maxSkills = math.max(rules.maxSkills, math.clamp(limit, 8, 28))
end

return { onScenario = setup }
