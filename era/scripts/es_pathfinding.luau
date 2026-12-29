--!strict
--@option 739
-- ERA Scripts 739. Ground first, then water, rock and three road materials.
local api = require("./api")
local skill = require("./ids").skill
local say = require("./text_es739").say
local step = { 10, 20, 5, 20, 25, 15, 5, 10 }
local fixed = { 100, 0, 80, 65, 50 }

local function costs(e: api.TerrainCost, r: api.TerrainCostResult)
    for mastery = 0, 3 do
        r.cost[mastery] = if e.surface < 8 then 100 + (3 - mastery) * step[e.surface + 1]
            else fixed[e.surface - 7]
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill.pathfinding and e.rank > 0 then
        r.text = say("es.739.desc" .. e.rank)
        -- WoG 209 keeps its line, a break apart (lines 28 to 33).
        if api.profile.wog_pathfinding ~= nil then
            r.text ..= "\n" .. say(tostring(175111 + e.rank))
        end
    end
end

return { onTerrainCost = costs, onDescription = describe }
