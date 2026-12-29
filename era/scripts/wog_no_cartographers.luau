--!strict
-- WoG 145. The game places the new sprite relative to its entrance.
local api = require("./api")
local object = require("./ids").object

local function transform(e: api.MapSite, r: api.MapSiteResult)
    if e.object == object.cartographer and e.x + 1 <= e.width then
        r.replacement = "darkness"
    end
end

return {onMapSite=transform}
