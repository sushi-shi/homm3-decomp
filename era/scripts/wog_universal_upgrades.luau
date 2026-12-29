--!strict
--@script 174
--@option 174
-- WoG Scripts 174. A built upgraded dwelling works for other factions too.
local api = require("./api")

local function offer(e: api.TownUpgrade, r: api.TownUpgradeResult)
    if r.target < 0 and e.upgradedDwelling and e.upgrade >= 0 then r.target = e.upgrade end
end

return { onTownUpgrade = offer }
