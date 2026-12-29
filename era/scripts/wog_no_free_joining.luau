--!strict
--@script 251
--@option 251
-- WoG 251. Paid recruitment is still possible.
local api = require("./api")

local monster = require("./ids").object.monster

local function offer(e: api.AdventureQuery, r: api.AdventureQueryResult)
    local visit = e.offer.visit
    if e.purpose ~= "join" or visit.object ~= monster then return end
    r.handled = true
    r.blocked = e.disposition > 0 and (e.placedBy < 0 or e.placedBy ~= visit.wallet.player)
end

return {onAdventureQuery=offer}
