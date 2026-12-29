--!strict
--@script 133
--@option 133
-- WoG Scripts 133. One dwelling in four offers the upgraded creature.
local api = require("./api")
local scan = require("./site_scan")

local dwelling = require("./ids").object.creatureGenerator1

local function upgrade(e: api.MapSite, r: api.MapSiteResult)
    local roll = api.draw(0, 3)
    -- Blood Dragon fight value in the 2.306 WoG creature table.
    if roll ~= 0 or e.upgrade < 0 or e.level ~= e.upgradeLevel or e.upgradeFight >= 12000 then return end
    r.action = "dwelling"
    r.recruits[0].unit = e.upgrade
    if e.upgradeLevel >= 4 and r.guards[0].count > 0 then r.guards[0].unit = e.upgrade end
end

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.dwellings = true
end

return {
    onFactionSetup = setup,
    onMapScan = scan.only("replace", {dwelling}),
    onMapSite = upgrade,
}
