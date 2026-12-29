--!strict
--@option always
-- Ctrl + right-click a visible monolith to cycle through known links.
local api=require("./api")
local objects=require("./ids").object
local function screen(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen == "adventure" and e.ctrl and e.device == "right" and e.down and e.role == "map" then
        r.action, r.panel = "panel", "portals"
    end
end
local function pair(id:number):boolean
    return id==objects.monolithOneWayEntrance or id==objects.monolithOneWayExit
end
local function link(e:api.PortalLink,r:api.PortalLinkResult)
    -- MN_CheckPortals counts entrances and exits separately (lines 27–29, 42–43).
    if not e.sameColor or e.count<1 or e.sameFloor and e.distanceSquared<=2 then return end
    if pair(e.source) and pair(e.target) or e.source==objects.monolithTwoWay and e.target==e.source then
        r.duration=1500
    end
end
return {onScreenCommand=api.at(400, screen),onPortalLink=link}
