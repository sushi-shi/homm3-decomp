--!strict
-- ERA Scripts 735. Fill empty artifact merchant and black market slots on Mondays.
local api = require("./api")

local function refill(e: api.Market, r: api.MarketResult)
    r.quality = if e.roll == 4 then "minor" else "treasure"
end

return { onMarket = refill }
