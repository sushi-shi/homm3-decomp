--!strict
--@option 749
-- The first visitor uses the shrine for the day even with a full mana pool.
local api = require("./api")

local function finish(e: api.AdventureEnd, r: api.AdventureEndResult)
    local site = e.visit
    if not e.sameObject or site.object < 88 or site.object > 90 then return end
    if e.lastDay == site.day or e.outcome == "cancelled" then return end
    local points = e.knowledge * 10
    local extra = if e.intelligence == 1 then points // 4
        elseif e.intelligence == 2 then points // 2
        elseif e.intelligence == 3 then points else 0
    if e.specialist then extra = extra * (20 + site.level) // 20 end
    r.change.mark = "today"
    r.change.mana = math.clamp(points + extra - e.mana, 0, (site.object - 87) * 5)
end

return {onAdventureEnd=api.at(0, finish)}
