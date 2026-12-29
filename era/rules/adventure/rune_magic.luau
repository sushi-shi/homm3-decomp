--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Site = require("./site_codes")
local A = require("./site_offers")

local function scan(e: E.MapScan, r: E.MapScanResult)
    if e.stage ~= "seed" then return end
    r.count = 1
    r.kinds[0] = Site.obelisk
end

local function carve(e: E.MapSite, r: E.MapSiteResult)
    if e.stage ~= "seed" or e.object ~= Site.obelisk then return end
    local spells: {number} = {}
    for id = 1, #e.allowed - 1 do
        if e.allowed[id] then table.insert(spells, id) end
    end
    if #spells == 0 then return end
    r.action = "rune"
    r.spell = spells[1 + G.roll(0, #spells - 1)]
end

local function cast(e: E.AdventureUse, r: E.AdventureUseResult)
    local visit, spell = e.offer.visit, e.offer.freeSpell
    if visit.object ~= Site.obelisk or spell <= 0 or spell > 9 then return end
    -- Computer heroes can use either movement enchantment without a target.
    if not visit.human and spell ~= 6 and spell ~= 7 then return end
    A.offer(r, "confirm").cast = true
    r.text = T.obelisk_runes.cast({spell = G.name("spell", spell)})
    A.picture(r.pictures[0], A.spell, spell)
end

local function readRune(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local site = e.offer
    if site.visit.object ~= Site.obelisk or e.purpose ~= "popup" or not site.used or site.freeSpell == 0 then return end
    r.handled = true
    r.hint = T.obelisk_runes.rune({hint = e.hint, spell = G.name("spell", site.freeSpell)})
    A.picture(r.picture, A.spell, site.freeSpell)
end

local function book(e: E.AdventureUse, r: E.AdventureUseResult)
    if e.goods.kind ~= "artifact" or e.goods.artifact ~= C.item.spellBook then return end
    local change = A.offer(r, "give")
    change.mark = "pickup"
    change.unique = true
    local roll = G.roll(0, 9) + e.luck + 2 * e.offer.wisdom - 6
    local highest = if roll >= 9 then 5 elseif roll >= 7 then 4 elseif roll >= 4 then 3 else 2
    local lines = {T.spellbook.found()}
    for tier = highest, 1, -1 do
        local spells: {number} = {}
        for id = 0, #e.catalog.allowed - 1 do
            if e.catalog.allowed[id] and e.catalog.levels[id] == tier then
                table.insert(spells, id)
            end
        end
        local count = #spells
        local limit = G.measure("limit", 3, {level = tier, high = count})
        for _ = 1, limit do
            -- Fill the gap with the last eligible spell before drawing again.
            local pick = 1 + G.roll(0, count - 1)
            local id = spells[pick]
            spells[pick] = spells[count]
            count -= 1
            change.learn[id] = true
            table.insert(lines, e.catalog.names[id])
        end
    end
    A.picture(r.pictures[0], A.artifact, C.item.spellBook)
    r.text = table.concat(lines, "\n")
end

return table.freeze({ scan = scan, carve = carve, cast = cast, readRune = readRune, book = book })
