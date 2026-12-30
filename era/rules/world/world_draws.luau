--!strict
local G = require("../api/game")
local C = require("../api/catalog")
local U = C.creature

-- Whose hero or town it is, the rank of some draws and of the gifts of a law.
export type Owner = number
local owner = table.freeze({computer = 0, person = 1})

local function succeeds(key: string, rank: number?, level: number?, creature: C.Creature?): boolean
    local points = G.measure("chance", 0, {
        of = key, rank = rank, level = level, creature = creature,
        quantity = if creature then 1 else nil,
    })
    return points > 0 and G.roll(0, 9999) < points
end

-- Leave any unallocated part of the ticket range to the original object. It
-- has no rank.
local function prizeRank(count: number): C.Row
    local ticket = G.roll(0, 9999)
    for rank = 1, count do
        ticket -= G.measure("chance", 0, {rank = rank})
        if ticket < 0 then return rank end
    end
    return 0
end

-- Stronger creatures can take the place of a band: with its numbers, which is
-- no promotion, or with a half or a quarter of them. The rank of their power.
export type Promotion = number
local promotion = table.freeze({none = 0, half = 1, quarter = 2})
local promotions: {[C.Creature]: C.Creature} = {
    [U.archangel] = U.supremeArchangel, [U.goldDragon] = U.diamondDragon,
    [U.greaterTitan] = U.lordOfThunder, [U.archDevil] = U.hellBaron,
    [U.ghostDragon] = U.bloodDragon, [U.blackDragon] = U.darknessDragon,
    [U.ancientBehemoth] = U.ghostBehemoth, [U.chaosHydra] = U.hellHydra,
    [U.phoenix] = U.sacredPhoenix,
}
local function elite(unit: C.Creature): C.Creature?
    return promotions[unit]
end

return table.freeze({owner = owner, promotion = promotion, succeeds = succeeds, prizeRank = prizeRank, elite = elite})
