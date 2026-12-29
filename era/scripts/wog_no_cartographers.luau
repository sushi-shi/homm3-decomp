--!strict
--@script 145
--@option 145
-- WoG 145. The game places the new sprite relative to its entrance.
local api = require("./api")
local scan = require("./site_scan")
local object = require("./ids").object

local function transform(e: api.MapSite, r: api.MapSiteResult)
    if e.object == object.cartographer and e.x + 1 <= e.width then
        r.action = "darkness"
    end
end

return {onMapScan=scan.only("replace", {object.cartographer}), onMapSite=transform}
