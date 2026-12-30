--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Site = require("./site_codes")
local A = require("./site_offers")
local W = require("../api/world")
local Sailing = require("../heroes/hero_sailing")
local words = require("../api/text").monster_artifacts
local Left = require("../world/left_behind")

-- Only a band that the visitor's own side left behind joins for nothing.
local function joins(e: E.ObjectNumber, r: E.ObjectNumberResult)
    local hero = e.hero
    if hero and not Left.belongs(e.object, hero.owner) then r.value = 0 end
end

local function scan(e: E.MapScan, r: E.MapScanResult)
    if e.stage ~= "convert" then return end
    r.count = 1
    r.kinds[0] = Site.monster
    local item = C.item
    r.excluded[item.bootsOfSpeed] = true
    r.excluded[item.equestriansGloves] = true
    r.excluded[item.bootsOfLevitation] = true
    r.excluded[item.angelWings] = true
    if Sailing.dry() then
        r.excluded[item.necklaceOfOceanGuidance] = true
        r.excluded[item.seaCaptainsHat] = true
        r.excluded[item.admiralsHat] = true
    end
end

local function equip(e: E.MapSite, r: E.MapSiteResult)
    if e.stage ~= "convert" or e.object ~= Site.monster or e.artifact >= 0 or e.monster.mood == 0 then return end
    local price = e.monster.gold * e.monster.count
    if price < 1000 then return end
    local chance = G.measure("chance", 0)
    if A.percentile(chance) > chance then return end
    r.action = "artifact"
    r.quality = if price >= 40000 then "relic" elseif price >= 12000 then "major"
        elseif price >= 3000 then "minor" else "treasure"
end

-- A person hears of the treasure that a band carries.
local function advertise(e: E.Visiting, _: E.VisitingResult)
    local band = e.object
    if not e.human or not band or band.site ~= C.object.monster or band.custom or band.artifact < 0 then return end
    local item = G.name("artifact", band.artifact)
    W.ui:message(if band.amount == 1
            then words.carrier({creature = G.name("unit", band.subtype), item = item})
            else words.band({creatures = G.name("units", band.subtype), item = item}),
        {C.picture.creature, band.subtype, C.picture.artifact, band.artifact})
end

-- Offer a held prize before the visitor can start another encounter.
local function deliver(e: E.AdventureEnter, r: E.AdventureEnterResult)
    r.task = "deliver"
    if e.visit.human then r.text = T.monster_artifacts.delivered() end
end

local function spoils(e: E.AdventureEnd, r: E.AdventureEndResult)
    local band = e.encounter
    if not e.arrived or e.visit.object ~= Site.monster or band.outcome == "pending"
        or band.taken or band.artifact < C.item.centaurAxe then return end
    r.gift = true
    r.held = T.monster_artifacts.held()
    if band.room then
        A.picture(r.picture, A.artifact, band.artifact)
        r.text = T.monster_artifacts.recover({hero = e.name})
    end
end

return table.freeze({ joins = joins, scan = scan, equip = equip, advertise = advertise, deliver = deliver, spoils = spoils })
