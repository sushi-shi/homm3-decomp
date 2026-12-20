--!strict
-- ERA Scripts 793
local api = require("./api")
local skill = require("./ids").skill.estates
local text = require("./english").es793
local levels = { text.desc1, text.desc2, text.desc3 }

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.townEstates = true
end

local function income(e: api.TownIncome, r: api.TownIncomeResult)
    r.percent += e.estates * 5
end

local function hint(e: api.EconomyHint, r: api.EconomyHintResult)
    local power = e.mastery + (if e.specialist then 1 else 0)
    r.details = string.gsub(text.currBonus, "@gold@", tostring(e.income * power // 20))
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill then
        local first = if e.rank == 0 then text.name else levels[e.rank]
        local tail = string.match(r.text, "\n(.*)$")
        r.text = if e.rank > 0 and tail then first .. "\n" .. tail else first
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == skill then
        r.text = text.spec
    end
end

return { onScenario = setup, onTownIncome = income, onEconomyHint = hint, onDescription = describe }
