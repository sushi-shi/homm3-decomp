--!strict
local E = require("../api/events")
local T = require("../api/text")
local roster = require("./rival_roster")
local training = require("../battle/troop_training")

local panels = {"rival_difficulty", "army_training"}
local function options(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.down and e.device == "right" and e.screen == "adventure" and e.role == "systemOptions"
        and roster.firstEnabled(panels) then
        r.action = "panel"
        r.panel = "difficulty"
    end
end

local function saved(value: number, fallback: number): number
    return if value >= 0 and value <= 10000 then value else fallback
end

local function rates(e: E.TrainingRates, r: E.TrainingRatesResult)
    -- Apply saved overrides after the map's stack experience defaults.
    training.rates(e, r)
    r.custom = true
    local rate = r.rates
    if e.choice >= 1 and e.choice <= 6 then
        rate.army, rate.garrison, rate.base = training.preset(e.choice - 2)
        rate.human = 100
        return
    end
    if e.choice ~= 7 or not e.custom then return end
    rate.army = saved(e.saved[0], rate.army)
    rate.garrison = saved(e.saved[1], rate.garrison)
    rate.base = saved(e.saved[2], rate.base)
    rate.human = saved(e.saved[3], rate.human)
end

local function menu(e: E.TrainingMenu, r: E.TrainingMenuResult)
    local text = T.army_training
    local box = r.box
    box.kind = "radio"
    box.text = text.chooseTraining()
    box.rows[0] = text.mapDifficulty()
    box.rows[1] = text.noDrills()
    box.rows[2] = text.normal()
    for i = 3, 6 do
        local field, garrison, base = training.preset(i - 2)
        box.rows[i] = text.preset({base = base, field = field, garrison = garrison})
    end
    box.rows[7] = text.custom({base = e.values[2], field = e.values[0], garrison = e.values[1], human = e.values[3]})
    box.count = 8
    r.title = text.columns()
    r.prompts[0] = text.enterRates()
    r.wrong = text.invalidRates()
end

return table.freeze({options = options, rates = rates, menu = menu})
