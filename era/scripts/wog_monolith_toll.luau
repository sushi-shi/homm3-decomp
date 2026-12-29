--!strict
-- WoG Scripts 65. AI may use the gate even when unable to pay the whole toll.
local api = require("./api")

local function visit(e: api.Monolith, r: api.MonolithResult)
    local price = e.week * (if e.human then 100 else 50)
    r.toll = math.min(math.max(0, e.gold), price)
    if e.human then
        r.allow = e.gold >= price
        r.toll = price
        r.prompt = if r.allow then "Do you pay the toll to power-up this two-way lith?"
            else "You don't have enough gold."
    end
end

return { onMonolith = visit }
