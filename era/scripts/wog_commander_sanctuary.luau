--!strict
-- WoG 76. The sanctuary revives an AI commander for free.
local api = require("./api")
local function visit(e: api.CommanderVisit, r: api.CommanderVisitResult)
    if e.kind ~= "sanctuary" or e.npc.status ~= "dead" then return end
    r.npc.status = "alive"
    r.action = "accept"
    if e.human then
        r.action,r.amount,r.payment = "pay",2,4+e.roll%2
        r.prompt = "Donate two " .. (if r.payment==4 then "crystals" else "gems") .. " to revive your Commander?"
        r.notice = "Your Commander returns to life."
    end
end
return {onCommanderVisit=visit}
