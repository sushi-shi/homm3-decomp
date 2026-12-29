--!strict
--@setting 7
--@script 58
--@option 20 134&1 136&2 200&4 135&8 234&16
-- WoG 20 plus resource piles (1), stationary guards (2), camps (4),
-- wandering guards (8) and the option to disable Warlord's Banners (16).
local api = require("./api")
local calendar = require("./calendar")

-- Report the monster week before Advanced Classes or the ordinary help.
local function screen(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen == "adventure" and e.device == "right" and e.down and e.role == "endTurn" then
        r.action, r.panel = "panel", "week"
    end
end

return {onCalendarPlan=calendar.plan,onCalendar=calendar.describe,onScreenCommand=api.at(600, screen)}
