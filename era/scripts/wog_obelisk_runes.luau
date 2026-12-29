--!strict
--@script 35
--@option 43
-- WoG 43. Every obelisk carries one spell from the start of the map.
local api = require("./api")
local scan = require("./site_scan")
local ids = require("./ids")
local spell, obelisk = ids.spell, ids.object.obelisk
local say = require("./text_wog_35").say

-- Lines 21 to 57. Summon Boat never appears.
local function carve(e: api.MapSite, r: api.MapSiteResult)
    if e.stage ~= "seed" or e.object ~= obelisk then return end
    local spells: {number} = {}
    for i = 1, 9 do
        if e.allowed[i] then table.insert(spells, i) end
    end
    if #spells > 0 then
        r.action, r.spell = "rune", spells[1 + api.draw(0, #spells - 1)]
    end
end

-- Lines 59 to 81
local function visit(e: api.AdventureUse, r: api.AdventureUseResult)
    local site = e.offer.visit
    local id = e.offer.freeSpell
    if site.object ~= obelisk or id == 0 then return end
    local option = r.options[0]
    option.id = 1
    r.mode = "give"
    if site.human then
        r.mode, r.text = "confirm", say("wog.43.text")
        r.pictures[0].kind, r.pictures[0].id = 9, id
        option.change.cast = true
    elseif id == spell.fly or id == spell.waterWalk then
        option.change.cast = true
    else
        option.change.mana = 10
    end
end

-- Line 102. Only a player who has visited the obelisk sees its spell.
local function look(e: api.AdventureQuery, r: api.AdventureQueryResult)
    local offer = e.offer
    if e.purpose ~= "popup" or offer.visit.object ~= obelisk or not offer.used or offer.freeSpell == 0 then return end
    r.handled = true
    r.hint = e.hint .. say("wog.endl") .. say("wog.endl") .. say("wog.visited")
    r.picture.kind, r.picture.id = 9, offer.freeSpell
end

return {onMapScan=scan.only("seed", {obelisk}), onMapSite=api.at(350,carve), onAdventureUse=api.at(350,visit), onAdventureQuery=api.at(350,look)}
