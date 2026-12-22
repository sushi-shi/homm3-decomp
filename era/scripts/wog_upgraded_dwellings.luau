--!strict
-- WoG Scripts 133. Same-tier upgrades at ordinary dwellings.
local api = require("./api")

local function upgrade(e: api.Dwelling, r: api.DwellingResult)
    -- Blood Dragon fight value in the 2.306 WoG creature table.
    if e.roll == 0 and e.upgrade >= 0 and e.level == e.upgradeLevel and e.upgradeFight < 12000 then
        r.creatures[0] = e.upgrade
        if e.level >= 4 and r.counts[0] > 0 then r.guards[0] = e.upgrade end
    end
end

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.dwellings = true
end
return {onFactionSetup=setup,  onDwelling = upgrade }
