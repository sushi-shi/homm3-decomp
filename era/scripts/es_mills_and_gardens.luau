--!strict
-- ERA Scripts 879. Ownership persists independently of weekly production.
local api = require("./api")
local t = require("./english").es879
local notice = {
    wheel = {t.site109_Gives, t.site109_Owned, t.site109_Sent},
    garden = {t.site55_Gives, t.site55_Owned, t.site55_Sent},
    windmill = {t.site112_Gives, t.site112_Owned, t.site112_Sent},
    warehouse = {"You captured the warehouse.", "You captured the warehouse.", "No new stock until next week."},
}

local function visit(e: api.Harvest, r: api.HarvestResult)
    r.owner = if e.defeated then -1 else e.owner
    if e.visitor < 0 then
        r.deliver = r.owner >= 0 and e.amount > 0
    elseif r.owner < 0 or not e.allied then
        r.owner = e.visitor
        r.deliver = e.amount > 0
        r.notice = notice[e.site][if r.deliver then 1 else 2]
    elseif r.owner == e.visitor then
        r.deliver = e.amount > 0
        r.notice = notice[e.site][if r.deliver then 1 else 3]
    end
end
return { onHarvest = visit }
