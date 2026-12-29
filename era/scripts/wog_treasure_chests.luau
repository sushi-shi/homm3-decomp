--!strict
-- WoG Scripts 132
local api = require("./api")

local function roll(e: api.Treasure, r: api.TreasureResult)
    if e.roll < 8 then
        r.gold = 2500
    elseif e.roll > 97 then
        r.gold = 3000
    end
end

return { onTreasure = roll }
