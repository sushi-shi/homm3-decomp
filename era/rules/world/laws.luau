--!strict
-- The laws of a map: which ones there are, and which ones hold. They are
-- chosen on the first day and never change.
local C = require("../api/catalog")
local State = require("../api/state")

export type Law =
    "groundFlyers" | "reverseSpeed" | "sundayDiscount" | "makePlains" | "strikeTwice" | "dailyGrowth"
    | "boarDwelling" | "heroExperience" | "doubleArtifacts" | "darkness" | "doubleMovement" | "changeMines"
    | "monthlyVisits" | "manyCapitols" | "eliteUpgrade" | "levelGift" | "rogueAmbush" | "breath"
    | "noShooters" | "everyGrail" | "townBanners"

-- The place in this list is the bit of the saved number. Both windows and
-- the journal keep the order.
local all: {Law} = {
    "groundFlyers", "reverseSpeed", "sundayDiscount", "makePlains", "strikeTwice", "dailyGrowth",
    "boarDwelling", "heroExperience", "doubleArtifacts", "darkness", "doubleMovement", "changeMines",
    "monthlyVisits", "manyCapitols", "eliteUpgrade", "levelGift", "rogueAmbush", "breath",
    "noShooters", "everyGrail", "townBanners",
}

local chosen = State.game("map_laws.chosen") :: State.Global<C.Saved>

-- What the law of growth is asked for, as the rank: the recruits of a new kind
-- in a dwelling or the troops of an army.
export type Growth = number
local growth = table.freeze({dwelling = 0, army = 1})

local function bit(law: Law): number
    return bit32.lshift(1, (table.find(all, law) or 1) - 1)
end

local function holds(law: Law): boolean
    return bit32.btest(chosen:get(), bit(law))
end

local function any(): boolean
    return chosen:get() ~= 0
end

local function enact(laws: {Law})
    local sum: C.Amount = 0
    for _, law in ipairs(laws) do sum = bit32.bor(sum, bit(law)) end
    chosen:set(sum)
end

-- Creatures that could shoot before the law against shooters.
local disarmed = State.creature("map_laws.disarmed")
-- A mine that the next change of the mines leaves alone, once.
local shield = State.object("map_laws.shield")

return table.freeze({all = table.freeze(all), growth = growth, holds = holds, any = any, enact = enact,
    disarmed = disarmed, shield = shield})
