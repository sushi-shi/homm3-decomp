--!strict
local api = require("./api")
local stock = require("./ids").resource

local function open(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "ready" or e.subject ~= "summary" or not e.first or e.player ~= 0 then return end
    assert(e.day == 8 and e.weekday == 1 and e.week == 2 and e.month == 1)
    assert(e.wallet.player == 0 and e.players[0].human and e.players[5].alive)
    if e.memory[0] == 0 then
        r.payment.change[stock.gold] = 10
        r.memory[0].write, r.memory[0].value = true, 23
    end
end

return { onTurn = api.at(2147483647, open) }
