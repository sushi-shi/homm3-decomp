--!strict
-- What teachers and merchants on the map take off for a diplomat.
local C = require("../api/catalog")
local E = require("../api/events")
local Gifts = require("./gift_ranks")

local regalia = {C.item.statesmansMedal, C.item.diplomatsRing, C.item.ambassadorsSash}

local function bargain(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = e.hero
    if not hero or hero.guest or not hero.owner then return end
    r.value += 5 * Gifts.rank(hero, C.skill.diplomacy)
    for _, id in ipairs(regalia) do
        if hero:equipped(id) > 0 then r.value += 10 end
    end
end

return table.freeze({bargain = bargain})
