--!strict
-- ERA Scripts 751 by D'yacon. Apply the usual hero and item bonuses afterwards.
local api = require("./api")
local skill = require("./ids").skill
local text = require("./english").es751
local levels = { text.desc1, text.desc2, text.desc3 }
local percent = { 15, 30, 50 }

local function casualties(_e: api.Scenario, r: api.ScenarioResult)
    r.raiseOwnDead = true
end

local function factor(e: api.Necromancy, r: api.NecromancyResult)
    if e.mastery > 0 then r.percent = percent[e.mastery] end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill.necromancy and e.rank > 0 then
        r.text = levels[e.rank]
    end
end

return { onScenario = casualties, onNecromancy = factor, onDescription = describe }
