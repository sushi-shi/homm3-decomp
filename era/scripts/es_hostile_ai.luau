--!strict
--@option 792
-- ERA Scripts 792
local api = require("./api")
local distance = require("./ai_sight").distance

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    distance(r, r.searchDistance)
end

local function train(e: api.AIStart, r: api.AIStartResult)
    r.experience += e.difficulty * e.difficulty * 1000
end

-- Each active rival gets its own priority and sight around the target town.
local function target(e: api.AITown, r: api.AITownResult)
    if not e.rival or not (e.neutral or e.human) then return end
    r.value = if e.neutral then 500000 else 5000000
    r.radius = 5
end

return { onScenario = setup, onAIStart = train, onAITown = target }
