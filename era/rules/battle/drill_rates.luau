--!strict
local G = require("../api/game")
local W = require("../api/world")
local State = require("../api/state")

-- How fast troops learn. `army` and `garrison` are percentages for the
-- troops of the computer, `base` is what its field armies learn every day
-- without a deed, and `human` is a percentage for the battles of a person.
export type Rates = {read army: number, read garrison: number, read base: number, read human: number}

-- Difficulty zero is the normal preset. One row below it disables
-- computer drills while leaving human battles unchanged.
local function preset(difficulty: number): Rates
    if difficulty < 0 then return {army = 0, garrison = 0, base = 0, human = 100} end
    if difficulty == 0 then return {army = 100, garrison = 10, base = 50, human = 100} end
    return {army = (difficulty + 1) * 100, garrison = difficulty * 25, base = difficulty * 100, human = 100}
end

-- What the player chose with the option Troop Training: a preset, counted
-- from 0, or four numbers. Without the option the map's difficulty decides.
local choice = State.game("army_training.preset")
local entered = State.game("army_training.entered")
local own = table.freeze({
    army = State.game("army_training.field"), garrison = State.game("army_training.garrison"),
    base = State.game("army_training.base"), human = State.game("army_training.human"),
})
local custom = 7

local function numbers(): Rates?
    if entered:get() ~= 1 then return nil end
    return {army = own.army:get(), garrison = own.garrison:get(), base = own.base:get(), human = own.human:get()}
end

local function current(): Rates
    local chosen = if G.enabled("army_training") then choice:get() else 0
    if chosen >= 1 and chosen < custom then return preset(chosen - 2) end
    return if chosen == custom then numbers() or preset(W.game.difficulty) else preset(W.game.difficulty)
end

local function enter(rates: Rates)
    own.army:set(rates.army)
    own.garrison:set(rates.garrison)
    own.base:set(rates.base)
    own.human:set(rates.human)
    entered:set(1)
end

return table.freeze({
    preset = preset, current = current, numbers = numbers, enter = enter, choice = choice, custom = custom,
})
