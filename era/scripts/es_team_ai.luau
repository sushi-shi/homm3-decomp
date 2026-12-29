--!strict
--@option 734
-- ERA Scripts 734. The next surviving AI teammate gets the treasury.
local api = require("./api")
local changes = require("./changes")

local function handoff(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "settle" or e.subject ~= "summary" then return end
    local sender = e.players[e.player]
    if sender.human or not sender.alive or sender.team < 0 then return end
    for step = 1, 7 do
        local id = (e.player + step) % 8
        local other = e.players[id]
        if other.alive and not other.human and other.team == sender.team then
            changes.giveStock(e, r, id)
            break
        end
    end
end

return { onTurn = api.at(1000, handoff) }
