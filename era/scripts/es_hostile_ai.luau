--!strict
-- ERA Scripts 792
local api = require("./api")

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.searchDistance = 64000
end

local function train(e: api.AIStart, r: api.AIStartResult)
    r.experience += e.difficulty * e.difficulty * 1000
end

local function target(e: api.AITown, r: api.AITownResult)
    if e.allied or not (e.neutral or e.human) then return end
    r.value = if e.neutral then 500000 else 5000000
    r.radius = 3
end

return { onScenario = setup, onAIStart = train, onAITown = target }
