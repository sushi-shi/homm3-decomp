--!strict
local Combat = require("../api/combat")

-- What became of a Commander or a Henchman in the last battle.
export type Outcome = number
local outcome = table.freeze({none = 0, stood = 1, fell = 2})

-- Only army creatures may serve as a Henchman or learn from the Orb.
local eligible = Combat.soldier

return table.freeze({ outcome = outcome, eligible = eligible })
