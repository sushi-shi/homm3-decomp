--!strict
--@option 282
-- ERA Scripts 282 by Jim Vogan and Archer30.
local api = require("./api")
local armor = require("./ids").artifact.armorOfTheDamned
local say = require("./text_es282").say

local interval = 5

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.armorBonusPerLevels = interval
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "artifact" and e.id == armor then r.text ..= say("es.282.desc") end
end

local function level(e: api.HeroLevel, r: api.HeroLevelResult)
    if e.phase ~= "lessons" or e.worn[armor] == 0 or e.level//interval == e.previous//interval then return end
    r.action = "grant"
    for stat = 0, 3 do
        if e.room[stat] > 0 then r.gains[stat] = 1 end
    end
end

return { onScenario = setup, onDescription = describe, onHeroLevel = api.at(480, level) }
