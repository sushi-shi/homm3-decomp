--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Site = require("./site_codes")

local function train(e: E.AdventureQuery, r: E.AdventureQueryResult)
    if e.purpose ~= "upgrade" then return end
    local visit = e.offer.visit
    r.handled = true
    -- The local price is quoted per hundred gold before bargaining.
    r.value = if visit.human then math.clamp(G.measure("cost", 100, {level = e.difficulty}) - e.discount, 0, 300) else 0
    for i = 0, #visit.army - 1 do
        local old, upgrade = visit.army[i], e.upgrades[i]
        if old.count <= 0 or upgrade < 0 or upgrade == old.unit then continue end
        for j = 0, #e.stock.recruits - 1 do
            if upgrade == e.stock.recruits[j].unit then
                r.upgrades[i] = true
                break
            end
        end
    end
end

local function stock(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local site = e.offer.visit.object
    if e.purpose ~= "popup" or (site ~= Site.dwelling and site ~= Site.multipleDwelling) then return end
    if e.stock.owner < 0 or not e.stock.ally or e.stock.heroOnSite then return end
    r.handled = true
    r.hint = T.dwelling_hint.owner({owner = e.stock.ownerName, site = e.stock.site})
end

return table.freeze({ train = train, stock = stock })
