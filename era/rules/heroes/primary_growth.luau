--!strict
-- Points of a primary skill for good, as long as more of it counts.
local C = require("../api/catalog")
local W = require("../api/world")

local function raise(hero: W.Hero, stat: C.Primary, points: number)
    local gift = math.min(points, W.game.rules.primaryTop - hero:rawPrimary(stat))
    if gift > 0 then hero:improve(stat, gift) end
end

return table.freeze({raise = raise})
