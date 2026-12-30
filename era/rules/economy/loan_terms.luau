--!strict
-- What the lenders at the marketplace have in common.
local C = require("../api/catalog")
local W = require("../api/world")
local Tally = require("./tally")

local R = C.resource

-- What an order does to the treasury. `price` is that of a building the loan
-- helps to pay, and `credit` the loan itself. `account` tells what is owed
-- afterwards.
export type Terms = {
    read goods: Tally.Bundle, read price: Tally.Bundle?, read credit: Tally.Bundle?, read account: string,
    read sign: () -> (),
}
export type Order = {
    read label: string,
    read most: number,      -- the largest amount, 1 for an order that has none
    read quote: (amount: number) -> Terms?,
}
export type Lender = {
    -- The debts of a player in words, empty for none.
    read account: (owner: W.Player) -> string,
    read orders: (town: W.Town, owner: W.Player) -> {Order},
    -- What the morning of a day will take from a player.
    read due: (owner: W.Player, day: number) -> Tally.Bundle,
}

-- The lists of both lenders are in the order of these names.
local names: {[C.Resource]: string} = {
    [R.wood] = "wood", [R.mercury] = "mercury", [R.ore] = "ore", [R.sulfur] = "sulfur", [R.crystal] = "crystal",
    [R.gems] = "gems", [R.gold] = "gold", [R.mithril] = "mithril",
}

return table.freeze({names = names, most = 2147483647})
