--!strict
-- ERA Scripts 772. The external site can only teach a creature it offers.
local api = require("./api")
local function upgrade(e: api.ExternalUpgrade, r: api.ExternalUpgradeResult)
    if e.upgrade < 0 or e.upgrade == e.creature then return end
    for i = 0, 3 do
        if e.offers[i] == e.upgrade then
            r.upgrade = e.upgrade
            r.percent = if e.human then 90 + e.difficulty * 10 - e.discount else 0
            return
        end
    end
end
return { onExternalUpgrade = upgrade }
