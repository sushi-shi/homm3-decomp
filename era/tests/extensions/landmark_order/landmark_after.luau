--!strict
local api = require("./api")

local function offer(e: api.Visit, r: api.VisitResult)
    if e.site ~= 91 then return end
    r.reply = "claim"
    r.payment.change[6] += if e.x == 5 then 10 else 1000
end

return {onVisit=api.at(10, offer)}
