--!strict
-- How guards and friends come onto the field of a prepared battle.
local C = require("../api/catalog")
local G = require("../api/game")
local Hex = require("../api/hex")
local W = require("../api/world")

-- Where a side has its back: the middle row, one hex from the edge.
local homes: {read [C.Side]: C.Hex} = table.freeze({[C.side.attacker] = 87, [C.side.defender] = 99})

-- A new stack takes the nearest open hex if somebody stands on its own. The
-- one it gets among hexes of the same distance is drawn.
local function post(
    battle: W.Battle, side: C.Side, unit: C.Creature, count: number, hex: number, radius: number
): boolean
    if battle:summon(side, unit, count, hex) then return true end
    for ring = 1, radius do
        local open: {number} = {}
        for at = 0, Hex.cells - 1 do
            if Hex.valid(at) and Hex.distance(hex, at) == ring and battle:free(at) then table.insert(open, at) end
        end
        while #open > 0 do
            if battle:summon(side, unit, count, table.remove(open, G.roll(1, #open)) or hex) then return true end
        end
    end
    return false
end

-- Reinforcements appear as near to the home of their side as they can, at
-- the side's own edge first. They leave after the battle and do not count
-- among the fallen.
local function join(battle: W.Battle, side: C.Side, unit: C.Creature, count: number): boolean
    local home = homes[side]
    for ring = 0, Hex.columns + Hex.rows do
        for i = 0, Hex.cells - 1 do
            local at = if side == C.side.attacker then i else Hex.cells - 1 - i
            if not Hex.valid(at) or Hex.distance(home, at) ~= ring or not battle:free(at) then continue end
            local stack = battle:summon(side, unit, count, at)
            if stack then
                stack:mark(C.trait.summoned, true)
                return true
            end
        end
    end
    return false
end

return table.freeze({homes = homes, distance = Hex.distance, post = post, join = join})
