--!strict
-- ERA Scripts 994. On Sunday the first eligible town receives the entire stock.
local api = require("./api")

local function send(e: api.MilitaryDuty, r: api.MilitaryDutyResult)
    if not e.original or e.faction < 0 or e.faction ~= e.town or e.fight >= 12000 then return end
    if e.upgradeBuilt or (e.baseBuilt and not e.upgraded) then
        r.move = true
        r.upgrade = e.upgradeBuilt
    end
end

return { onMilitaryDuty = send }
