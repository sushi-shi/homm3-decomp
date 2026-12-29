--!strict
-- WoG 24. Right-clicking an allied dwelling shows its available stock.
local api = require("./api")

local function hint(e: api.DwellingHint, r: api.DwellingHintResult)
    if e.heroOnSite or not e.ally or e.owner < 0 then return end
    r.show = true
    r.notice = "{" .. e.site .. "}\n\n" .. e.ownerName
end

return {onDwellingHint=hint}
