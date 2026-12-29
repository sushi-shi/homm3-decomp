--!strict
--@setting 1
-- WoG Scripts 105. Transfers are also available without the loan option.
-- The Leprechaun bank owns lending when both modules are enabled.
local api = require("./api")
local function setup(_: api.Scenario, r: api.ScenarioResult, loans: number)
    r.transfers, r.smallLoans = true, loans ~= 0
end

local function transact(e: api.Lending, r: api.LendingResult)
    r.debt = e.debt
    if e.kind == "send" then
        r.send = math.min(e.amount, e.stock)
    elseif e.kind == "collect" then
        r.pay = math.min(e.stock // 2, e.debt)
        r.debt -= r.pay
    elseif e.debt == 0 then
        r.maximum = if e.resource == 6 then (e.day + 49) * 100 else e.day // 14 + 5
        if e.amount > 0 and e.amount <= r.maximum then
            r.receive = e.amount
            r.debt = e.amount + e.amount * 30 // 100
        end
    end
end
return { onScenario = setup, onLending = transact }
