--!strict
--@option 769
-- ERA Scripts 769
local api = require("./api")
local a = require("./ids").artifact
local say = require("./text_es769").say

local monster = require("./ids").object.monster

-- The game's draw advances its artifact allocation table, including on
-- rejections. Choose the forbidden IDs once before the shared map pass.
local function scan(e: api.MapScan, r: api.MapScanResult)
    if e.stage ~= "convert" then return end
    r.count, r.kinds[0], r.attempts = 1, monster, 100
    r.excluded[a.bootsOfSpeed] = true
    r.excluded[a.equestriansGloves] = true
    r.excluded[a.bootsOfLevitation] = true
    r.excluded[a.angelWings] = true
    if e.land then
        r.excluded[a.necklaceOfOceanGuidance] = true
        r.excluded[a.seaCaptainsHat] = true
        r.excluded[a.admiralsHat] = true
    end
end

local function seed(e: api.MapSite, r: api.MapSiteResult)
    if e.stage ~= "convert" or e.object ~= monster then return end
    if api.draw(1, 100) > 25 or e.monster.mood == 0 or e.artifact >= 0 then return end
    local price = e.monster.gold * e.monster.count
    if price < 1000 then return end
    r.action = "artifact"
    if price >= 40000 then r.quality = "relic"
    elseif price >= 12000 then r.quality = "major"
    elseif price >= 3000 then r.quality = "minor"
    else r.quality = "treasure" end
end

local function notice(e: api.AdventureQuery, r: api.AdventureQueryResult)
    if e.purpose ~= "notice" or e.offer.visit.object ~= monster or not e.offer.visit.human then return end
    local band = e.band
    if band.item == "" then return end
    local template = if band.count == 1 then "es.769.singEncounter" else "es.769.plurEncounter"
    r.handled, r.hint = true, say(template, {mon=band.name, art=band.item})
end

local function gift(e: api.AdventureEnd, r: api.AdventureEndResult)
    local band = e.encounter
    if band.outcome == "pending" or band.taken or band.artifact < a.centaurAxe then return end
    r.gift = true
    if e.visit.human and band.room then
        r.picture.kind, r.picture.id = 8, band.artifact
        r.text = say("es.769.leave", {hero=e.name})
    end
end

return {onMapScan = scan, onMapSite = seed, onAdventureQuery = notice,
        onAdventureEnd = api.at(769, gift)}
