--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local State = require("../api/state")
local training = require("../battle/troop_training")
local aid = require("./computer_aid")
local ui = W.ui

-- The preset is counted from 0. The last one stands for the four numbers.
local preset = State.game("army_training.preset")
local entered = State.game("army_training.entered")
local own = {
    State.game("army_training.field"), State.game("army_training.garrison"),
    State.game("army_training.base"), State.game("army_training.human"),
}
local custom = 7

local function rates(_: E.TrainingRates, r: E.TrainingRatesResult)
    local rate, choice = r.rates, preset:get()
    if choice >= 1 and choice < custom then
        rate.army, rate.garrison, rate.base = training.preset(choice - 2)
        rate.human = 100
    elseif choice == custom and entered:get() == 1 then
        rate.army, rate.garrison, rate.base, rate.human = own[1]:get(), own[2]:get(), own[3]:get(), own[4]:get()
    end
end

local function menu()
    local text = T.army_training
    local now = {100, 10, 50, 100}
    if entered:get() == 1 then
        for i, field in ipairs(own) do now[i] = field:get() end
    else
        now[1], now[2], now[3] = training.preset(W.game.difficulty)
    end
    local rows = {text.mapDifficulty(), text.noDrills(), text.normal()}
    for i = 1, 4 do
        local field, garrison, base = training.preset(i)
        table.insert(rows, text.preset({base = base, field = field, garrison = garrison}))
    end
    table.insert(rows, text.custom({base = now[3], field = now[1], garrison = now[2], human = now[4]}))
    local row = ui:radio(text.chooseTraining(), rows, preset:get() + 1)
    if not row then return end
    if row - 1 == custom then
        local numbers = ui:numbers(text.enterRates(), text.columns(), now, 10000)
        if not numbers then
            ui:message(text.invalidRates())
            return
        end
        for i, field in ipairs(own) do field:set(numbers[i]) end
        entered:set(1)
    end
    preset:set(row - 1)
end

local function start(_: E.MapRead, _r: E.MapReadResult) menu() end

-- A right click on the system options of the map.
local function open(e: E.Clicked, r: E.ClickedResult)
    if not e.player then return end
    r.handled = true
    local text = T.opponent_settings
    local choice = if G.enabled("rival_difficulty") then 1 else 2
    if choice == 1 and G.enabled("army_training") then
        choice = ui:radio(text.title(), {text.aid(), text.training(), text.keep()}, 1) or 3
    end
    if choice == 1 then aid.settings() elseif choice == 2 then menu() end
end

return table.freeze({rates = rates, start = start, open = open})
