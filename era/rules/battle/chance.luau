--!strict
-- A chance in percent. Nothing is drawn where the outcome is certain.
local G = require("../api/game")
local function chance(percent: number): boolean
    return percent >= 100 or (percent > 0 and G.roll(1, 100) <= percent)
end
return chance
