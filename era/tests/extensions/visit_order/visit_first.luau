--!strict
local api = require("./api")

local function enter(e: api.AdventureEnter, r: api.AdventureEnterResult)
    if e.visit.x == 5 and e.visit.origin == "direct" then
        r.payment.change[6] = 10
    elseif e.visit.x == 6 and e.visit.origin == "nested" then
        r.block = true
    elseif e.visit.x == 7 and e.visit.origin == "adjacent" then
        r.block = true
    end
end

local function use(e: api.AdventureUse, r: api.AdventureUseResult)
    if e.offer.visit.x ~= 5 then return end
    r.mode = "give"
    local option = r.options[0]
    option.id = 41
    -- The visitor has only one piece of wood. No part of this grant can commit.
    option.change.payment.change[0] = -2
    option.change.payment.change[6] = 200
    option.change.army[0].count = 9
    option.change.memory[0].write, option.change.memory[0].value = true, 44
end

local function finish(e: api.AdventureEnd, r: api.AdventureEndResult)
    if e.visit.x == 5 and e.outcome == "accepted" and e.choice == 47 and e.memory[0] == 0
        and e.visit.wallet.resources[6] == 0 and e.visit.army[0].count == 12 then
        r.change.payment.change[6] = 3
    elseif (e.visit.x == 6 or e.visit.x == 7) and e.outcome == "refused" then
        r.change.payment.change[1] = 1
    end
end

local function query(e: api.AdventureQuery, r: api.AdventureQueryResult)
    if e.purpose == "access" then
        local site = e.offer.visit
        if site.object == 81 and e.access.fates[57] then
            r.handled = true
            r.blocked = site.wallet.player ~= 0 and site.x ~= 13
            r.hint = "Only the red player may visit this Scholar."
        end
        return
    end
    if e.purpose == "experience" then
        local x = e.offer.visit.x
        if x == 11 then r.value = -1
        elseif x >= 9 then r.value += 120 end
        return
    end
    if e.offer.visit.x ~= 5 then return end
    r.handled = true
    if e.purpose == "value" then r.value = 77 else r.hint = "A special lesson" end
end

local function scan(e: api.MapScan, r: api.MapScanResult)
    if e.stage == "settle" then r.count, r.kinds[0] = 1, 17 end
end

local function setup(e: api.MapSite, r: api.MapSiteResult)
    r.action = "dwelling"
    r.recruits[0].count = if e.x == 9 then 32768 else 32767
    r.guards[0].unit, r.guards[0].count = 1, 10
end

return {
    onMapScan = scan,
    onMapSite = api.at(120, setup),
    onAdventureEnter = api.at(120, enter),
    onAdventureUse = api.at(120, use),
    onAdventureEnd = api.at(120, finish),
    onAdventureQuery = api.at(120, query),
}
