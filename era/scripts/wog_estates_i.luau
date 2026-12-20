--!strict
-- WoG 203. Estates I can be combined with Estates II.
local api = require("./api")
local function income(e: api.Estates, r: api.EstatesResult)
    r.extra += e.rank * 5 * e.level
end
return {onEstates=income}
