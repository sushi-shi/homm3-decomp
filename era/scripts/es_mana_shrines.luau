--!strict
-- ERA Scripts 749. A visit with full mana still consumes the shrine for the day.
local api = require("./api")

local function visit(e: api.Shrine, r: api.ShrineResult)
    r.markVisited = true
    if e.lastDay ~= e.day then
        r.restore = math.clamp(e.maximum - e.mana, 0, e.level * 5)
    end
end

return { onShrine = visit }
