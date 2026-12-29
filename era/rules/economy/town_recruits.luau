--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")

local function mobilize(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "ready" or (e.subject ~= "summary" and e.subject ~= "stock") then return end
    if e.weekday ~= G.measure("duration", 0, {low = 1, high = 7}) then return end
    if e.subject == "summary" then
        r.walk = "dwellings"
        r.compare = C.creature.bloodDragon
        return
    end

    local stock = e.stock
    if stock.faction < 0 or stock.faction ~= stock.townType then return end
    if stock.unit ~= stock.basic and stock.unit ~= stock.upgraded then return end
    if stock.fight >= G.measure("limit", stock.comparison) then return end
    -- A full destination leaves the entire group at the dwelling.
    if stock.upgradeBuilt then
        r.send = if stock.upgradedCount <= 32767 - stock.count then "upgraded" else "hold"
    elseif stock.basicBuilt and stock.unit == stock.basic then
        r.send = if stock.basicCount <= 32767 - stock.count then "basic" else "hold"
    end
end

local function curriculum(_e: E.FactionSetup, r: E.FactionSetupResult)
    local rule = G.feature()
    if rule == "town_estates" then
        r.options.estates = true
    elseif rule == "estate_income" then
        r.options.estatesII = true
    elseif rule == "daily_learning" then
        r.options.learning = true
    end
end

return table.freeze({ mobilize = mobilize, curriculum = curriculum })
