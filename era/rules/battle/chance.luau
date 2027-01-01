--!strict
-- A chance in percent. Nothing is drawn where the outcome is certain.
local C = require("../api/catalog")
local G = require("../api/game")
local function chance(percent: C.Amount): boolean
    return percent >= 100 or (percent > 0 and G.roll(1, 100) <= percent)
end
return chance
