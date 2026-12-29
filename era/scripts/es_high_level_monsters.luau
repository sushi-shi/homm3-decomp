--!strict
-- ERA Scripts 745. Fortress and Conflux aren't in tier order in the creature table.
local api = require("./api")
local replaceable = require("./wog").replaceable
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

local function promote(e: api.MonsterSeed, r: api.MonsterSeedResult)
    if e.promotion >= 25 or not replaceable(e.count, e.custom, e.fixed, e.disposition) then return end
    local id = e.creature
    if id > c.energyElemental or id == c.goldGolem or id == c.diamondGolem then return end
    local steps = e.steps % (1 + math.clamp(6 - e.tier, 0, 3))
    if steps == 0 then return end
    local upgrades = alternatives[id]
    r.replace = if upgrades and upgrades[steps] then upgrades[steps] else id + 2 * steps
end

local function scale(e: api.MonsterCount, r: api.MonsterCountResult)
    if e.nextFight <= 0 or e.fight <= 0 then return end
    local total = e.count * e.fight
    local count = total // e.nextFight
    if total % e.nextFight * 3 >= e.nextFight then count += 1 end
    r.count = math.clamp(count, 1, 4095)
end

return { onMonsterSeed = promote, onMonsterCount = scale }
