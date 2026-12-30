--!strict
-- Each stack of Scorpicores calls two more of them in the first three rounds.
-- They stay for this battle only and call nobody themselves.
local E = require("../api/events")
local C = require("../api/catalog")
local H = require("../api/hex")
local W = require("../api/world")
local trait = C.trait

-- The nearest place with room for a wide creature, seen from its own edge of
-- the field. The front half stands toward the enemy.
--
--     attacker  . # > .      defender  . < # .
local function landing(battle: W.Battle, side: C.Side, anchor: C.Hex, wide: boolean): C.Hex?
    local front = if side == C.side.defender then -1 else 1
    local function open(hex: number): boolean
        return H.valid(hex) and battle:free(hex)
    end
    local best: number?, least = nil, math.huge
    for i = 0, H.cells - 1 do
        local hex = if side == C.side.defender then H.cells - 1 - i else i
        local distance = H.distance(anchor, hex)
        if distance < least and open(hex) and (not wide or open(hex + front)) then best, least = hex, distance end
    end
    return best
end

local function nest(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle, scorpicore = e.battle, W.game:creature(C.creature.scorpicore)
    if battle.round > 3 or not scorpicore then return end
    for side = C.side.attacker, C.side.defender do
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.creature ~= scorpicore.id or not stack.alive or stack.slot == C.row.none then continue end
            local hex = landing(battle, side, stack.hex, scorpicore:is(trait.doubleWide))
            local young = if hex then battle:summon(side, scorpicore.id, 2, hex) else nil
            if young then young:mark(trait.summoned, true) end
        end
    end
end

return table.freeze({nest = nest})
