--!strict
--@option 785
-- ERA Scripts 785 by Algor. A button of the town screen lists the stacks of the
-- garrison, or of the visiting hero without a garrison, and all that are marked
-- go to work for good.
-- A hero must keep at least one stack. The host checks a whole selection
-- against the live army before accepting any of its wages.
local api = require("./api")
local economy = require("./economy")
local peasant = require("./ids").creature.peasant
local say = require("./text_es785").say
local button = require("./text_buttons").say

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.workers = true
end

local function buttons(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "town" then return end
    local one = r.items[r.count]
    one.name, one.sprite = "Peons", "peons.def"
    one.hint, one.help = button("es.785.button"), button("es.785.button")
    one.x, one.y, one.width, one.height = 214, 434, 18, 18
    r.count += 1
end

local function press(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.button == "Peons" and e.device == "left" and not e.down then r.action, r.panel = "panel", "peons" end
end

local function occupied(army: api.WorkerArmy): boolean
    for i = 0, 6 do
        if army.slots[i].count > 0 then return true end
    end
    return false
end

local function work(e: api.Workforce, r: api.WorkforceResult)
    local defenders = occupied(e.defenders)
    local army = if defenders then e.defenders else e.visitor
    local ready = false
    for slot = 0, 6 do
        local stack = army.slots[slot]
        if stack.count <= 0 then continue end
        local factor = if stack.unit == peasant then 5 else 1
        local wage = economy.wages(stack.count, army.fight[slot], factor, 2147483647 - e.current)
        if wage == nil then continue end
        local offer = r.offers[slot]
        offer.wage = wage
        offer.label = say("es.785.opt", {num = stack.count, mon = army.names[slot], gold = wage})
        ready = true
    end
    if ready then
        r.source = if defenders then "defenders" else "visitor"
        r.title = say("es.785.dlg1", {gold = e.current})
    else
        r.source = "empty"
        r.title = say("es.785.dlg2", {gold = e.current})
    end
end

local function income(e: api.TownIncome, r: api.TownIncomeResult)
    economy.income(r, e.workers)
end

return { onScenario = setup, onScreenControls = buttons, onScreenCommand = press, onWorkforce = work,
    onTownIncome = api.at(300, income) }
