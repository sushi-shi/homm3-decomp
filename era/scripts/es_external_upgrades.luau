--!strict
--@option 772
-- ERA Scripts 772. The external site can only teach a creature it offers.
local api = require("./api")
local function quote(e: api.AdventureQuery, r: api.AdventureQueryResult)
    if e.purpose ~= "upgrade" then return end
    r.handled = true
    local visit = e.offer.visit
    r.value = if visit.human then 90 + e.difficulty * 10 - e.discount else 0
    for i = 0, 6 do
        local old, nextUnit = visit.army[i], e.upgrades[i]
        if old.count > 0 and nextUnit >= 0 and nextUnit ~= old.unit then
            for j = 0, 3 do
                if nextUnit == e.stock.recruits[j].unit then
                    r.upgrades[i] = true
                    break
                end
            end
        end
    end
end
return { onAdventureQuery = quote }
