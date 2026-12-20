--!strict
-- ERA Scripts 779 by Algor and daemon_n. Learning is applied by the game.
local api = require("./api")

local function award(event: api.LearningStone, result: api.LearningStoneResult)
    result.experience += 100 * (event.level - 1)
end

return { onLearningStone = award }
