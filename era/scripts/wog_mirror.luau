--!strict
--@script 26
--@option 52
-- WoG 52. The Mirror of the Home-Way opens an expert Town Portal that costs
-- neither movement nor mana. Computer players get nothing from it: the
-- original switched them off because they could travel in circles.
local api = require("./api")
local actions = require("./visit_actions")
local say = require("./text_wog_26").say

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 66 then r.name = say("wog.52.objName") end
end

-- Lines 30 to 70
local function travel(e: api.Visit, r: api.VisitResult)
    if not e.human then r.reply = "refuse"; return end
    r.action = "portal"
end

return {onLandmark=register, onVisit=actions.site(66, travel)}
