--!strict
-- WoG 251. Paid recruitment is still possible.
local api = require("./api")

local function offer(e: api.JoinOffer, r: api.JoinOfferResult)
    r.free = e.disposition <= 0 or (e.placedBy >= 0 and e.placedBy == e.visitor)
end

return {onJoinOffer=offer}
