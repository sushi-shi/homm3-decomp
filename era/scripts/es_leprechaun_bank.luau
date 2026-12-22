--!strict
-- ERA Scripts 724. Each resource has its own credit limit, rate and payment.
local api = require("./api")

local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.bank = true
end

local function credit(e: api.CreditLimit, r: api.CreditLimitResult)
    r.divisor = 6 - e.difficulty
    for i = 0, 6 do
        local multiplier = if i == 0 or i == 2 or i == 6 then 2 else 4
        r.limit[i] = e.day // 14 + 8 - e.difficulty + 2 * e.mines[i] + multiplier * e.producers[i]
    end
    local f = e.silos
    local common = f[0] + f[4] + f[6] + f[7]
    local rare = 5 * e.items[9]
    r.limit[0] += common + e.items[5] * 2
    r.limit[1] += 2 * (f[3] + f[8]) + e.items[2] * 4 + rare
    r.limit[2] += common + e.items[3] * 2
    r.limit[3] += 2 * f[5] + e.items[4] * 4 + rare
    r.limit[4] += 2 * f[1] + e.items[0] * 4 + rare
    r.limit[5] += 2 * f[2] + e.items[1] * 4 + rare
    r.limit[6] += e.halls[0]*2 + e.halls[1]*2 + e.halls[2]*4 + e.halls[3]*8 + e.grails*20
    r.limit[6] += e.estates + e.items[6]*8 + e.items[7]*6 + e.items[8]*4
    r.limit[0] *= 2
    r.limit[2] *= 2
    r.limit[6] *= 500
end

local function collect(e: api.Installment, r: api.InstallmentResult)
    local payment = math.min(e.debt, e.due)
    r.divisor = e.divisor
    r.pay = math.min(payment, e.stock)
    local missed = payment - r.pay
    if missed > 0 then
        local penalty = missed * (if e.resource == 0 or e.resource == 2 then 50 else 100)
        r.penalty = math.min(penalty, if e.resource == 6 then e.gold - r.pay else e.gold)
        if r.penalty < penalty then r.divisor = math.max(1, e.divisor - 1) end
    end
end

local function loan(e: api.Loan, r: api.LoanResult)
    r.divisor = e.divisor
    local available = e.limit - e.debt
    local principal = 0
    if e.kind == "payoff" then
        if e.stock >= e.debt and e.debt > 0 then
            r.repay = e.debt
            if available <= e.debt then r.divisor = math.min(100000, e.divisor + 1) end
        end
        return
    elseif e.kind == "construction" then
        principal = math.max(0, e.cost - e.stock)
        if principal > available then return end
    elseif e.kind == "emergency" then
        if e.resource ~= 6 then return end
        principal = (2 * e.limit - e.debt) // 500 * 500
    else
        local gold = e.resource == 6
        local step = if gold then 1 else e.divisor
        local scale = if gold then 500 else 1
        local units = available // scale
        if units <= 0 then return end
        if units <= 7 * step then
            principal = (e.offer + 1) * step
            if principal - units >= step then return end
            principal = math.min(units, principal)
        else
            principal = (units - step) * e.offer // 6 + step
        end
        principal *= scale
    end
    if principal <= 0 then return end
    local interest = if e.kind == "emergency" then 2 else 1
    r.receive = principal
    r.owe = principal + math.ceil(principal * interest / e.divisor)
    r.daily = math.ceil(r.owe / 10)
end
return { onScenario = setup, onCreditLimit = credit, onInstallment = collect, onLoan = loan }
