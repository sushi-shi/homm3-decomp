--!strict
--@option 745
-- ERA Scripts 745. Fortress and Conflux aren't in tier order in the creature table.
local api = require("./api")
local replaceable = require("./wog").replaceable
local changes = require("./changes")
local monster = require("./ids").object.monster
local c = require("./ids").creature
local alternatives: {[number]: {number}} = {
    [98] = {100, 106, 104}, [99] = {101, 107, 105},
    [104] = {106, 108, 102}, [105] = {107, 109, 103},
    [106] = {108, 110, 102}, [107] = {109, 111, 103},
    [102] = {108, 110}, [103] = {109, 111},
    [118] = {112, 115, 114}, [119] = {127, 123, 129},
    [112] = {115, 114, 113}, [127] = {123, 129, 125},
    -- Some conditions test the newly assigned ID a second time.
    [115] = {114, 113, 120}, [123] = {121, 125, 121},
    [114] = {113, 130, 130}, [129] = {125, 121, 131},
    [113] = {120, 130}, [125] = {121, 131},
    [120] = {130}, [121] = {131},
}

-- Line 101 raises the minimum only on a round up. A weak stack can
-- become empty. MO:G writes the low twelve bits, even for zero.
local function replacementCount(e: api.TurnMonster): number
    if e.comparison <= 0 or e.fight <= 0 then return e.count end
    local total = e.count * e.fight
    local count = total // e.comparison
    if total % e.comparison * 3 >= e.comparison then count += 1 end
    return bit32.band(count, 4095)
end

local function promote(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "ready" or not e.first or e.day > 1 then return end
    if e.subject == "summary" then
        changes.objects(r, monster, -1, true)
        r.objects.replace = true
        return
    end
    if e.subject ~= "object" or e.site.kind ~= monster or e.monster.tier < 0 then return end

    local band = e.monster
    if band.target >= 0 then
        -- A quote continues this stack's first roll without rolling again.
        r.monster.action = "replace"
        r.monster.count = replacementCount(band)
        r.monster.keepLoot = true
        return
    end
    if api.draw(1, 100) > 25 or not replaceable(band.count, band.custom, band.noGrowth, band.mood) then return end
    local id = e.site.subtype
    if id > c.energyElemental or id == c.goldGolem or id == c.diamondGolem then return end
    local steps = api.draw(0, math.clamp(6 - band.tier, 0, 3))
    if steps == 0 then return end
    local upgrades = alternatives[id]
    r.monster.action = "quote"
    r.compare = if upgrades and upgrades[steps] then upgrades[steps] else id + 2 * steps
end

-- After the opening mill draws and before the tavern armies.
return { onTurn = api.at(2750, promote) }
