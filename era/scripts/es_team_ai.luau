--!strict
-- ERA Scripts 734. The next surviving AI teammate gets the treasury.
local api = require("./api")

local function handoff(e: api.EndTurn, r: api.EndTurnResult)
    local sender = e.players[e.player]
    if sender.human or not sender.alive or sender.team < 0 then return end
    for step = 1, 7 do
        local id = (e.player + step) % 8
        local other = e.players[id]
        if other.alive and not other.human and other.team == sender.team then
            r.sendResourcesTo = id
            break
        end
    end
end

return { onEndTurn = handoff }
