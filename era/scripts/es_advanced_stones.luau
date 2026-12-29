--!strict
--@option 779
-- ERA Scripts 779 by Algor and daemon_n. Learning is applied by the game.
local api = require("./api")
local stone = require("./ids").object.learningStone

local function award(e: api.AdventureQuery, r: api.AdventureQueryResult)
    if e.purpose == "experience" and e.offer.visit.object == stone and not e.offer.used then
        r.value += 100 * (e.offer.visit.level - 1)
    end
end

return { onAdventureQuery = award }
