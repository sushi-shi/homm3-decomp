--!strict
--@option 780
-- ERA Scripts 780. Three ordinary weeks including fort and horde growth.
local api = require("./api")
local town = require("./ids").town
local firstTier = { 2, 1, 1, 0, 0, 0, 0, 0, 0 }
local firstBonus = { 9, 12, 12, 24, 18, 21, 24, 18, 30 }

local function cap(e: api.CityCapacity, r: api.CityCapacityResult)
    local scale = if e.castle then 4 elseif e.citadel then 3 else 2
    r.limit = e.growth * scale // 2 * 3
    if e.horde and e.tier == firstTier[e.town + 1] then r.limit += firstBonus[e.town + 1] end
    if e.secondHorde then
        if e.town == town.rampart and e.tier == 4 then r.limit += 6 end
        if e.town == town.inferno and e.tier == 2 then r.limit += 9 end
    end
    -- 780 lines 60–80. Only excess stock from a computer's own town
    -- becomes permanent wages, at the difficulty-adjusted rate.
    if e.computer and api.profile.es_peons ~= nil and e.population > r.limit then
        local excess = e.population - r.limit
        r.wages = math.min(2147483647, excess * e.fight // 50 // (5 - e.difficulty))
    end
end

return { onCityCapacity = cap }
