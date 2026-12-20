--!strict
-- ERA Scripts 785. The native town screen confirms each stack before dismissal.
local api = require("./api")
local peasant = require("./ids").creature.peasant
local text = require("./english").es785

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.workerButton = text.button
    r.workerEmpty = text.dlg2
end

local function work(e: api.Workers, r: api.WorkersResult)
    local factor = if e.creature == peasant then 5 else 1
    r.gold = e.fight * factor * e.count // 50
    local title = string.gsub(text.dlg1, "@gold@", "@current@")
    r.prompt = title .. "\n\n" .. text.opt
end

local function income(e: api.TownIncome, r: api.TownIncomeResult)
    r.extra += e.workers
end

return { onScenario = setup, onWorkers = work, onTownIncome = income }
