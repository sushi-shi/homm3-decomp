--!strict
--@script 54
--@option everywhere 24
-- WoG 24. Right-clicking an allied dwelling shows its available stock.
local api = require("./api")

local object = require("./ids").object

local function hint(e: api.AdventureQuery, r: api.AdventureQueryResult)
    local kind = e.offer.visit.object
    if e.purpose ~= "popup" or (kind ~= object.creatureGenerator1 and kind ~= object.creatureGenerator4) then return end
    local site = e.stock
    if site.heroOnSite or not site.ally or site.owner < 0 then return end
    r.handled = true
    r.hint = "{" .. site.site .. "}\n\n" .. site.ownerName
end

return {onAdventureQuery=hint}
