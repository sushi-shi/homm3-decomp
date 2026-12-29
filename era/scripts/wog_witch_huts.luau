--!strict
-- WoG 194. A hero may walk away, learn, pay for Advanced, or forget.
local api = require("./api")

local function offer(e: api.WitchHut, r: api.WitchHutResult)
    if e.level == 0 and e.full then return end
    if not e.human then
        if e.level <= 1 and e.gold >= 500 then
            r.action, r.cost = "advance", 500
        end
    elseif e.level == 0 then
        r.action, r.prompt = "learn", "Learn Basic " .. e.name .. "?"
    elseif e.level == 1 then
        if e.gold >= 3000 then
            r.action, r.cost = "advance", 3000
            r.prompt = "Study Advanced " .. e.name .. " for 3,000 gold?"
        else
            r.action, r.prompt = "stop", "You need 3,000 gold for Advanced " .. e.name .. "."
        end
    else
        r.action, r.prompt = "forget", "Forget " .. e.name .. " and free its skill slot?"
    end
end

return {onWitchHut=offer}
