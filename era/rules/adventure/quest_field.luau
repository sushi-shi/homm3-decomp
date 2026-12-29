--!strict
local E = require("../api/events")

local function guard(stack: E.GuardHex, unit: number, count: number, hex: number)
    stack.unit = unit
    stack.count = count
    stack.hex = hex
    stack.ally = false
end

type Operation = "activate" | "influence" | "cast" | "attempt" | "ground"
local function effect(action: E.SceneEffect, op: Operation, source: number, target: number,
    hex: number, spell: number, rank: number, power: number)
    action.op = op
    action.source = source
    action.target = target
    action.hex = hex
    action.spell = spell
    action.rank = rank
    action.power = power
end

-- A side owns 21 contiguous physical slots, including the fallen.
return table.freeze({guard = guard, effect = effect, sideSlots = 21})
