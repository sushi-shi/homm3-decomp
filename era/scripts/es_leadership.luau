--!strict
--@setting 2
-- ERA Scripts 766. The setting is the weekly percentage per skill rank.
local api = require("./api")

local function grow(e: api.WeekArmy, r: api.WeekArmyResult, percent: number)
    if e.living and e.week > 1 then
        local growth = e.number * math.clamp(percent, 0, 100) * e.leader // 100
        r.growth = math.min(2147483647 - e.number, r.growth + growth)
    end
end

return { onWeekArmy = grow }
