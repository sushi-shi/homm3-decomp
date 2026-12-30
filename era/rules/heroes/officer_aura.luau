--!strict
-- A Leader, also one of its later classes in training, strengthens the troops
-- that stand near it.
--
--            . . x x x . .
--             . x x x x . .        C the officer
--            . x x C x x .         x the stacks within two hexes
--             . x x x x . .
--            . . x x x . .
local E = require("../api/events")
local C = require("../api/catalog")
local Hex = require("../api/hex")
local State = require("../api/state")
local W = require("../api/world")
local Commanders = require("./commanders")
local Officers = require("./career_officers")
local Records = require("./class_records")
local leader, aura = Records.role.leader, Records.trait.aura

-- What the aura adds to a stack at this moment.
local strength, speed = State.stack("officers.auraStrength"), State.stack("officers.auraSpeed")

local function lend(stack: W.Stack, power: number, haste: number)
    local more, faster = power - strength:get(stack), haste - speed:get(stack)
    if more ~= 0 then
        stack.attack = math.max(0, stack.attack + more)
        stack.defense = math.max(0, stack.defense + more)
        strength:set(stack, power)
    end
    if faster ~= 0 then
        stack.speed = math.max(0, stack.speed + faster)
        speed:set(stack, haste)
    end
end

local function spread(battle: W.Battle, opening: boolean)
    if battle.quick or battle.placement then return end
    for side = C.side.attacker, C.side.defender do
        local hero, chief = battle:hero(side), Commanders.stack(battle, side)
        local c = Commanders.of(hero)
        if not hero or not c or not chief then continue end
        local o = Officers.profile(hero, c)
        local active = chief.alive
            and (o.path == leader or o.inherited == leader or hero:wears(C.item.helmOfImmortality))
        local power = if active then math.min(1000, 4 * o.traits[aura] // 100) else 0
        local haste = if active then 2 * o.traits[aura] // 100 else 0
        local radius: C.Amount = if o.path == leader and o.master then 3 else 2
        for _, stack in ipairs(battle:stacks(side)) do
            if not stack.alive or stack.id == chief.id then continue end
            local near = active and stack.speed - speed:get(stack) >= 1 and Hex.gap(stack, chief) <= radius
            local shown = opening and near and strength:get(stack) == 0
            lend(stack, if near then power else 0, if near then haste else 0)
            if shown then stack:show(C.effect.mirth) end
        end
    end
end

-- It shows when the battle begins. Later every order can change it.
local function start(e: E.BattleStarted, _: E.BattleStartedResult) spread(e.battle, true) end
local function turn(e: E.StackTurn, _: E.StackTurnResult) spread(e.battle, false) end
local function ordered(e: E.Ordered, _: E.OrderedResult) spread(e.battle, false) end

return table.freeze({start = start, turn = turn, ordered = ordered})
