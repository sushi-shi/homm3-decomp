--!strict
local G = require("../api/game")
local C = require("../api/catalog")
local U = C.creature

-- A group of switches shares one decision. Only its first active member
-- spends the draw, even when the host calls each participating feature.
local function owns(features: {string}): boolean
    for _, key in ipairs(features) do
        if G.enabled(key) then return key == G.feature() end
    end
    return false
end

local function succeeds(key: string, rank: number?, level: number?, creature: number?): boolean
    local points = G.measure("chance", 0, {
        of = key, rank = rank, level = level, creature = creature,
        quantity = if creature then 1 else nil,
    })
    return points > 0 and G.roll(0, 9999) < points
end

-- Leave any unallocated part of the ticket range to the original object.
local function prizeRank(count: number): number
    local ticket = G.roll(0, 9999)
    for rank = 1, count do
        ticket -= G.measure("chance", 0, {rank = rank})
        if ticket < 0 then return rank end
    end
    return 0
end

local promotions: {[number]: number} = {
    [U.archangel] = U.supremeArchangel, [U.goldDragon] = U.diamondDragon,
    [U.titan] = U.lordOfThunder, [U.archDevil] = U.hellBaron,
    [U.ghostDragon] = U.bloodDragon, [U.blackDragon] = U.darknessDragon,
    [U.ancientBehemoth] = U.ghostBehemoth, [U.chaosHydra] = U.hellHydra,
    [U.phoenix] = U.sacredPhoenix,
}
local function elite(unit: number): number?
    return promotions[unit]
end

return table.freeze({owns = owns, succeeds = succeeds, prizeRank = prizeRank, elite = elite})
