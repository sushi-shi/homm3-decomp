--!strict
--@option 994
-- On Sunday the first eligible town receives the entire stock.
local api = require("./api")
local creature = require("./ids").creature

local function collect(e: api.Turn, r: api.TurnResult)
    if e.subject == "summary" then
        if e.phase == "ready" and e.weekday == 7 then
            r.walk, r.compare = "dwellings", creature.bloodDragon
        end
        return
    end
    if e.subject ~= "stock" then return end
    local s = e.stock
    local limit = if s.comparison < 0 then 12000 else s.comparison
    if s.faction < 0 or s.faction ~= s.townType or s.fight >= limit then return end
    if s.unit ~= s.basic and s.unit ~= s.upgraded then return end
    -- A full first town keeps its claim. The dwelling keeps the stock.
    if s.upgradeBuilt then
        r.send = if s.upgradedCount <= 32767 - s.count then "upgraded" else "hold"
    elseif s.basicBuilt and s.unit == s.basic then
        r.send = if s.basicCount <= 32767 - s.count then "basic" else "hold"
    end
end

return { onTurn = api.at(2000, collect) }
