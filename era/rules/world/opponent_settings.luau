--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Rates = require("../battle/drill_rates")
local aid = require("./computer_aid")
local ui = W.ui

-- What a right click on the system options can change.
type Setting = number
local setting = table.freeze({aid = 1, training = 2, keep = 3})

local function menu()
    local text = T.army_training
    local now = Rates.numbers() or Rates.preset(W.game.difficulty)
    local rows = {text.mapDifficulty(), text.noDrills(), text.normal()}
    for i = C.difficulty.normal, C.difficulty.impossible do
        local rate = Rates.preset(i)
        table.insert(rows, text.preset({base = rate.base, field = rate.army, garrison = rate.garrison}))
    end
    table.insert(rows, text.custom({base = now.base, field = now.army, garrison = now.garrison, human = now.human}))
    local row = ui:radio(text.chooseTraining(), rows, Rates.choice:get() + 1)
    if not row then return end
    if row - 1 == Rates.custom then
        local entry = {now.army, now.garrison, now.base, now.human}
        local numbers = ui:numbers(text.enterRates(), text.columns(), entry, 10000)
        if not numbers then
            ui:message(text.invalidRates())
            return
        end
        Rates.enter({army = numbers[1], garrison = numbers[2], base = numbers[3], human = numbers[4]})
    end
    Rates.choice:set(row - 1)
end

local function start(_: E.MapRead, _r: E.MapReadResult) menu() end

-- A right click on the system options of the map.
local function open(e: E.Clicked, r: E.ClickedResult)
    if not e.player then return end
    r.handled = true
    local text = T.opponent_settings
    local choice: Setting = if G.enabled("rival_difficulty") then setting.aid else setting.training
    if choice == setting.aid and G.enabled("army_training") then
        choice = ui:radio(text.title(), {text.aid(), text.training(), text.keep()}, setting.aid) or setting.keep
    end
    if choice == setting.aid then aid.settings() elseif choice == setting.training then menu() end
end

return table.freeze({start = start, open = open})
