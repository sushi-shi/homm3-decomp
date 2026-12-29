--!strict
local api = require("./api")
local stock = require("./ids").resource

local function close(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "ready" or e.subject ~= "summary" or e.player ~= 0 then return end
    if not e.first then
        -- A refusal by the preceding subscriber must still reach this point.
        r.payment.change[stock.mercury] = 1
    elseif e.wallet.resources[stock.mercury] == 3 and e.wallet.resources[stock.crystal] == 0 then
        r.payment.change[stock.crystal] = 5
    end
end

return { onTurn = api.at(-2147483648, close) }
