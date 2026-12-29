--!strict
--@script 132
--@option 132
-- WoG Scripts 132
local api = require("./api")
local scan = require("./site_scan")

local chest = require("./ids").object.treasureChest

local function roll(_: api.MapSite, r: api.MapSiteResult)
    local chance = api.draw(0, 99)
    if chance < 8 then
        r.action, r.gold = "chest", 2500
    elseif chance > 97 then
        r.action, r.gold = "chest", 3000
    end
end

return { onMapScan = scan.only("replace", {chest}), onMapSite = roll }
