--!strict
local api = require("./api")

local function enter(e: api.AdventureEnter, r: api.AdventureEnterResult)
    if e.visit.x == 5 and e.visit.wallet.resources[6] == 10 then
        r.payment.change[0] = 1
    end
end

local function use(e: api.AdventureUse, r: api.AdventureUseResult)
    if e.offer.visit.x ~= 5 or e.offer.visit.wallet.resources[0] ~= 1 then return end
    r.mode, r.pick, r.text = "confirm", 47, "Spend one wood, ten gold and one mithril?"
    local option = r.options[0]
    option.id = 47
    option.change.payment.change[0] = -1
    option.change.payment.change[6] = -10
    option.change.payment.change[7] = -1
    option.change.army[0].count = 2
    option.change.memory[0].write, option.change.memory[0].value = true, 17
end

local function finish(e: api.AdventureEnd, r: api.AdventureEndResult)
    if e.visit.x == 5 and e.memory[0] == 17 and e.visit.wallet.resources[6] == 3 then
        r.change.payment.change[6] = 4
    end
end

local function query(e: api.AdventureQuery, r: api.AdventureQueryResult)
    if e.purpose ~= "experience" then return end
    local x = e.offer.visit.x
    if x == 9 then r.value = 10000000
    elseif x == 10 then r.value = 10000001
    elseif x >= 11 then r.value *= 2 end
end

local function scan(e: api.MapScan, r: api.MapScanResult)
    if e.stage == "settle" then r.count, r.kinds[0] = 1, 17 end
end

local function setup(_: api.MapSite, r: api.MapSiteResult)
    r.action = "dwelling"
    r.recruits[0].count += 1
end

return {
    onMapScan = scan,
    onMapSite = api.at(10, setup),
    onAdventureQuery = api.at(10, query),
    onAdventureEnter = api.at(10, enter),
    onAdventureUse = api.at(10, use),
    onAdventureEnd = api.at(10, finish),
}
