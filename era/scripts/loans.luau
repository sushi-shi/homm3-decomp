--!strict
--@library
-- Daily service and signed offers for seven independent credit lines.
local api = require("./api")
local changes = require("./changes")
local GOLD, MAX = 6, 2147483647

local function credit(e: api.Account): {[number]: number}
    local limits: {[number]: number} = {}
    for i = 0, 6 do
        local multiplier = if i == 0 or i == 2 or i == 6 then 2 else 4
        limits[i] = e.day // 14 + 8 - e.difficulty + 2 * e.mines[i] + multiplier * e.producers[i]
    end
    local f = e.silos
    local common = f[0] + f[4] + f[6] + f[7]
    local rare = 5 * e.items[9]
    limits[0] += common + e.items[5] * 2
    limits[1] += 2 * (f[3] + f[8]) + e.items[2] * 4 + rare
    limits[2] += common + e.items[3] * 2
    limits[3] += 2 * f[5] + e.items[4] * 4 + rare
    limits[4] += 2 * f[1] + e.items[0] * 4 + rare
    limits[5] += 2 * f[2] + e.items[1] * 4 + rare
    limits[6] += e.halls[0]*2 + e.halls[1]*2 + e.halls[2]*4 + e.halls[3]*8 + e.grails*20
    limits[6] += e.estates + e.items[6]*8 + e.items[7]*6 + e.items[8]*4
    limits[0] *= 2
    limits[2] *= 2
    limits[6] *= 500
    return limits
end

-- Wood through gems are charged before gold. A fine spends the gold
-- available at this step, leaving the rest for later installments.
local function collect(e: api.Account, r: api.AccountResult)
    if e.lender ~= "bank" then return end
    local limits = credit(e)
    local function available(i: number): number
        return math.max(0, e.wallet.resources[i] + r.payment.change[i])
    end
    for i = 0, 6 do
        local prior, nextLine = e.lines[i], r.lines[i]
        nextLine.limit = limits[i]
        nextLine.divisor = if prior.divisor > 0 then prior.divisor else 6 - e.difficulty
        local owed = math.min(prior.debt, prior.due)
        nextLine.pay = math.min(owed, available(i))
        if not changes.pay(e.wallet, r.payment, i, nextLine.pay) then return end
        local missed = owed - nextLine.pay
        if missed > 0 then
            local fine = missed * (if i == 0 or i == 2 then 50 else 100)
            nextLine.fine = math.min(fine, available(6))
            if not changes.pay(e.wallet, r.payment, 6, nextLine.fine) then return end
            if nextLine.fine < fine then nextLine.divisor = math.max(1, nextLine.divisor - 1) end
        end
    end
    r.post = true
end

-- Build a complete row or leave the empty offer untouched. All products
-- here are at most 6 * (2^31 - 1), within Luau's exact integer range.
local function quote(e: api.LoanBook, term: api.MutableLoanQuote, resource: number,
                     principal: number, emergency: boolean): boolean
    local line = e.lines[resource]
    local stock = e.wallet.resources[resource]
    if principal <= 0 or principal > MAX - stock or line.divisor <= 0 then return false end
    local interest = math.ceil(principal * (if emergency then 2 else 1) / line.divisor)
    local owe = principal + interest
    local daily = math.ceil(owe / 10)
    if owe > MAX - line.debt or (line.debt > 0 and daily > MAX - line.due) then return false end
    term.receive, term.owe, term.daily = principal, owe, daily
    return true
end

local function cash(e: api.LoanBook, resource: number, offers: api.MutableCashOffers)
    local line = e.lines[resource]
    local available = line.limit - line.debt
    if line.debt > 0 and e.wallet.resources[resource] >= line.debt then
        local improvement = if available <= line.debt then 1 else 0
        offers.payoff = math.min(100000, line.divisor + improvement)
    end
    local step = if resource == GOLD then 1 else line.divisor
    local scale = if resource == GOLD then 500 else 1
    local units = available // scale
    if units <= 0 or step <= 0 then return end
    for i = 0, 6 do
        local principal = (i + 1) * step
        if units > 7 * step then
            principal = (units - step) * i // 6 + step
        elseif principal - units >= step then
            break
        end
        quote(e, offers.rows[i], resource, math.min(units, principal) * scale, false)
    end
end

local function project(e: api.LoanBook, target: api.MutableTargetOffer, first: number, last: number, stride: number)
    for id = first, last, stride do
        local order = e.projects[id]
        if order.built then continue end
        if not order.available then return end
        local needed = false
        for i = 0, 6 do
            local principal = order.cost[i] - e.wallet.resources[i]
            if principal <= 0 then continue end
            if principal > e.lines[i].limit - e.lines[i].debt then return end
            if not quote(e, target.rows[i], i, principal, false) then return end
            needed = true
        end
        target.ready, target.building = needed, id
        return
    end
end

local function offers(e: api.LoanBook, r: api.MutableLoanBookResult)
    for i = 0, 6 do cash(e, i, r.cash[i]) end
    project(e, r.targets[0], 10, 13, 1) -- halls
    project(e, r.targets[1], 7, 9, 1) -- fort through castle
    project(e, r.targets[2], 36, 43, 7) -- level seven and its upgrade
    project(e, r.targets[4], 0, 4, 1) -- guilds
    local gold, emergency = e.lines[GOLD], r.targets[3]
    emergency.building = -1
    local principal = (2 * gold.limit - gold.debt) // 500 * 500
    emergency.ready = quote(e, emergency.rows[GOLD], GOLD, principal, true)
end

return table.freeze({collect = collect, offers = offers})
