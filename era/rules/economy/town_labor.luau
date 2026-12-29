--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")

local function open(_e: E.Scenario, r: E.ScenarioResult)
    r.workers = true
end

local function button(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "town" or r.count >= #r.items then return end
    local control = r.items[r.count]
    control.name = "Labor"
    control.sprite = "peons.def"
    control.hint = T.workforce.hint()
    control.help = T.workforce.help()
    control.x = 214
    control.y = 434
    control.width = 18
    control.height = 18
    control.optional = true
    r.count += 1
end

local function manage(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "town" then return end
    local clicked = e.device == "left" and not e.down and e.button == "Labor"
    local shortcut = e.device == "keyboard" and e.down and e.key == "P" and e.shift and not e.ctrl and not e.alt
    if clicked or shortcut then
        r.action = "panel"
        r.panel = "peons"
    end
end

local function groups(army: E.WorkerArmy): number
    local count = 0
    for i = 0, #army.slots - 1 do
        if army.slots[i].count > 0 then count += 1 end
    end
    return count
end

local function hire(e: E.Workforce, r: E.WorkforceResult)
    -- The visitor can offer troops only when the defending army is empty.
    local defending = groups(e.defenders)
    local own = defending > 0
    local army = if own then e.defenders else e.visitor
    local count = if own then defending else groups(army)
    local text = T.workforce
    r.source = "empty"
    if count >= 2 or army.hero < 0 then
        for i = 0, #army.slots - 1 do
            local stack = army.slots[i]
            if stack.count <= 0 or army.fight[i] <= 0 or stack.banners > 0 then continue end
            local earned = G.measure("reward", army.fight[i], {creature = stack.unit, quantity = stack.count})
            if earned < 1 or earned > 2147483647 - e.current then continue end
            local option = r.offers[i]
            option.wage = earned
            option.label = text.offer({count = stack.count, units = army.names[i], wages = earned})
            r.source = if own then "defenders" else "visitor"
        end
    end
    r.title = if r.source == "empty" then text.noGroup({wages = e.current}) else text.confirm({wages = e.current})
end

local function surplus(e: E.CityCapacity, r: E.CityCapacityResult)
    if not G.enabled("dwelling_limits") or not e.computer or e.population <= r.limit or e.fight <= 0 then return end
    r.wages = G.measure("growth", e.fight, {rank = e.difficulty, quantity = e.population - r.limit})
end

local function income(e: E.TownIncome, r: E.TownIncomeResult)
    -- The stored wage includes any surplus recruits already put to work.
    r.total = math.min(2147483647, r.total + math.max(0, e.workers))
end

return table.freeze({
    open = open, button = button, manage = manage, hire = hire, income = income, surplus = surplus,
})
