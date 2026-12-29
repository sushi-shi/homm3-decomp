--!strict
local api = require("./api")

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 91 then r.name = "The toll bridge" end
end

local function offer(e: api.Visit, r: api.VisitResult)
    if e.site ~= 91 then return end
    if e.x == 5 then
        -- A draft belongs only to its author, even when it passes.
        r.payment.change[6], r.state[0], r.personal[0] = -30, 50, 40
        return
    elseif e.x == 6 then
        r.reply, r.seen, r.closed = "refuse", true, true
        r.payment.change[6] = -30
        return
    end
    r.reply = "claim"
    if e.x == 8 then
        r.action = "again"
    elseif e.x == 10 then
        r.action, r.seen = "menu", true
    elseif e.phase == 0 then
        r.action, r.phase, r.prompt = "ask", 1, "Cross for 15 gold?"
        r.keys[1].id = 41
    elseif e.x == 9 then
        r.reply = "pass"
    elseif e.choice == 1 and e.selection.id == 41 then
        r.payment.change[6], r.state[0], r.personal[0] = -15, 2, 1
    else
        r.reply = "cancel"
    end
end

return {onLandmark=register, onVisit=api.at(200, offer)}
