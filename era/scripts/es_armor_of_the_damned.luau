--!strict
-- ERA Scripts 282 by Jim Vogan and Archer30.
local api = require("./api")
local armor = require("./ids").artifact.armorOfTheDamned
local text = require("./english").es282

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.armorBonusPerLevels = 5
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "artifact" and e.id == armor then r.text ..= text.desc end
end

return { onScenario = setup, onDescription = describe }
