--!strict
--@option 735
-- The first Monday runs on day setup. Later Mondays follow the new
-- player's income and the settling of the previous player's accounts.
local api = require("./api")

local function trade(e: api.Turn, r: api.TurnResult)
    if e.subject == "summary" then
        local opening = if e.day == 1 then e.phase == "day" else e.phase == "ready" and e.first
        if opening and e.weekday == 1 then r.walk = "markets" end
    elseif e.subject == "offer" then
        local offer = e.offer
        if offer.attempt == 0 then
            r.offer = if api.draw(0, 4) == 4 then "minor" else "treasure"
        elseif offer.price > 0 then
            r.offer = "accept"
        else
            -- Retry the same class. The class roll belongs to the slot.
            r.offer = offer.quality
        end
    end
end

return { onTurn = api.at(3000, trade) }
