--!strict
-- WoG Scripts 133. Same-tier upgrades at ordinary dwellings.
local api = require("./api")

local function upgrade(e: api.Dwelling, r: api.DwellingResult)
    if e.roll == 0 and e.upgrade >= 0 and e.level == e.upgradeLevel then
        r.creatures[0] = e.upgrade
        if e.level >= 4 and r.counts[0] > 0 then r.guards[0] = e.upgrade end
    end
end

return { onDwelling = upgrade }
