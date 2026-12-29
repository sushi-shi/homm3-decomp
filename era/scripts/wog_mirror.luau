--!strict
-- WoG 52. The Mirror of the Home-Way offers free travel.
local api = require("./api")

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 66 then
        r.name = "Mirror of the Home-Way"
        r.hint = "Travel to an unoccupied town."
    end
end

local function travel(e: api.Visit, r: api.VisitResult)
    if e.site ~= 66 then return end
    if e.human or e.roll[0] % 4 == 0 then r.action = "portal" end
end

return {onLandmark=register, onVisit=travel}
