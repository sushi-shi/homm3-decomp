--!strict
--@number 5
local api = require("./api")
local stock = require("./ids").resource

local function review(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "ready" or not e.first or e.player ~= 0 then return end
    if e.subject == "summary" then
        r.walk = "roster"
        return
    end
    assert(e.hero.id == 0)
    if e.memory[0] == 0 then
        assert(e.wallet.resources[stock.wood] == 0 and e.wallet.resources[stock.gold] == 0)
        assert(e.wallet.resources[stock.mithril] == 0 and e.army[0].count == 7)
        r.payment.change[stock.gold] = 2
        r.army[0].count = 1
        r.memory[0].write, r.memory[0].value = true, 47
    else
        assert(e.memory[0] == 47 and e.wallet.resources[stock.ore] == 1)
    end
end

return { onTurn = api.at(1500, review) }
