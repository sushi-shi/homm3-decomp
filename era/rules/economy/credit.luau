--!strict
-- The same lender handles cash, construction shortfalls and early repayment.
-- Each resource has a line of its own, whose rate lasts when nothing is owed.
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")
local Loans = require("./loan_terms")
local Tally = require("./tally")
local words = require("../api/text").project_credit

local R, most = C.resource, Loans.most
local usual = 4

-- The interest is one part in `divisor`.
type Line = {read owed: number, read due: number, read divisor: number, read nextDay: C.Saved}
type Lines = {[C.Resource]: Line}

local debt: {State.Saved<W.Player>}, installment: {State.Saved<W.Player>} = {}, {}
-- The rate stays unwritten as long as it is the usual one.
local rate: {State.Saved<W.Player, C.Saved>}, payday: {State.Saved<W.Player, C.Saved>} = {}, {}
for id = R.first, R.gold do
    debt[id + 1] = State.player("project_credit.debt" .. tostring(id))
    installment[id + 1] = State.player("project_credit.installment" .. tostring(id))
    rate[id + 1] = State.player("project_credit.rate" .. tostring(id))
    payday[id + 1] = State.player("project_credit.payday" .. tostring(id))
end

local function lineOf(owner: W.Player, id: C.Resource): Line
    local divisor = rate[id + 1]:get(owner)
    return {
        owed = debt[id + 1]:get(owner), due = installment[id + 1]:get(owner),
        divisor = if divisor == C.saved.none then usual else divisor, nextDay = payday[id + 1]:get(owner),
    }
end

local function keep(owner: W.Player, lines: Lines)
    for id = R.first, R.gold do
        local line = lines[id]
        if not line then continue end
        debt[id + 1]:set(owner, line.owed)
        installment[id + 1]:set(owner, line.due)
        rate[id + 1]:set(owner, if line.divisor == usual then C.saved.none else line.divisor)
        payday[id + 1]:set(owner, line.nextDay)
    end
end

local shown: {C.Resource} = {R.crystal, R.gems, R.gold, R.mercury, R.ore, R.sulfur, R.wood}
-- With `changed` in place of the lines that are saved.
local function describe(owner: W.Player, changed: Lines): string
    local rows: {string} = {}
    for _, id in ipairs(shown) do
        local line = changed[id] or lineOf(owner, id)
        if line.owed == 0 and line.divisor == usual then continue end
        table.insert(rows, words.line({
            asset = Loans.names[id], due = line.due, owed = line.owed, day = line.nextDay, divisor = line.divisor,
        }))
    end
    return table.concat(rows, "\n")
end

local function account(owner: W.Player): string
    return describe(owner, {})
end

local function limit(owner: W.Player, id: C.Resource): number
    return (if id == R.gold then 3000 else 6) + 2 * owner:income(id)
end

-- The line after another loan, or nothing if the lender refuses. An emergency
-- doubles the limit and the interest.
local function extend(owner: W.Player, id: C.Resource, principal: number, urgent: boolean): Line?
    local old, today = lineOf(owner, id), W.game.day
    -- An additional loan may never defer an installment already due.
    if old.owed > 0 and old.nextDay <= today then return nil end
    local factor = if urgent then 2 else 1
    if principal + old.owed > factor * limit(owner, id) or principal > most - owner:resource(id) then return nil end
    local owed = principal + (principal * factor + old.divisor - 1) // old.divisor
    local daily = (owed + 9) // 10
    if old.owed > most - owed or old.due > most - daily then return nil end
    return {
        owed = old.owed + owed, due = old.due + daily, divisor = old.divisor,
        nextDay = if old.owed > 0 then old.nextDay else today + 1,
    }
end

local function borrow(owner: W.Player, id: C.Resource, urgent: boolean, label: string): Loans.Order
    local room = (if urgent then 2 else 1) * limit(owner, id) - lineOf(owner, id).owed
    local function quote(amount: number): Loans.Terms?
        local line = extend(owner, id, amount, urgent)
        if not line then return nil end
        local lines: Lines = {[id] = line}
        return {goods = {[id] = amount}, account = describe(owner, lines), sign = function()
            if owner:give(id, amount) then keep(owner, lines) end
        end}
    end
    return {label = label, most = math.min(room, most - owner:resource(id)), quote = quote}
end

local function repay(owner: W.Player, id: C.Resource, label: string): Loans.Order
    local function quote(_: number): Loans.Terms?
        local old = lineOf(owner, id)
        if old.owed == 0 or owner:resource(id) < old.owed then return nil end
        -- Clearing at least half the normal line earns better future terms.
        local divisor = if old.owed * 2 >= limit(owner, id) then math.min(100000, old.divisor + 1) else old.divisor
        local lines: Lines = {[id] = {owed = 0, due = 0, divisor = divisor, nextDay = C.saved.none}}
        return {goods = {[id] = -old.owed}, account = describe(owner, lines), sign = function()
            if owner:take(id, old.owed) then keep(owner, lines) end
        end}
    end
    return {label = label, most = 1, quote = quote}
end

-- Only ordinary projects with a price. The Grail, boats and the buildings that
-- come with others have needs of their own.
local function ordinary(building: C.Building): boolean
    return building ~= C.building.shipyard and (building <= C.building.blacksmith or building >= C.building.dwelling0)
end

type Loan = {read price: Tally.Bundle, read credit: Tally.Bundle, read lines: Lines}

-- What the owner lacks for a building, if the lender covers all of it.
local function shortfall(town: W.Town, owner: W.Player, building: C.Building): Loan?
    if not ordinary(building) or not town:ready(building) then return nil end
    local price: Tally.Bundle, credit: Tally.Bundle, lines: Lines = {}, {}, {}
    local short = false
    for id = R.first, R.gold do
        price[id] = town:price(building, id)
        local missing = price[id] - owner:resource(id)
        if missing <= 0 then continue end
        local line = extend(owner, id, missing, false)
        if not line then return nil end
        lines[id], credit[id] = line, missing
        short = true
    end
    return if short then {price = price, credit = credit, lines = lines} else nil
end

local function lend(owner: W.Player, loan: Loan)
    for id = R.first, R.gold do
        if (loan.credit[id] or 0) > 0 then owner:give(id, loan.credit[id]) end
    end
end

local function project(town: W.Town, owner: W.Player, building: C.Building): Loans.Order?
    local function quote(_: number): Loans.Terms?
        local loan = shortfall(town, owner, building)
        if not loan then return nil end
        local goods: Tally.Bundle = {}
        for id = R.first, R.gold do goods[id] = -math.min(owner:resource(id), loan.price[id]) end
        return {
            goods = goods, price = loan.price, credit = loan.credit, account = describe(owner, loan.lines),
            sign = function()
                lend(owner, loan)
                if town:buy(building) then
                    keep(owner, loan.lines)
                    return
                end
                for id = R.first, R.gold do
                    if (loan.credit[id] or 0) > 0 then owner:take(id, loan.credit[id]) end
                end
            end,
        }
    end
    if not shortfall(town, owner, building) then return nil end
    return {label = words.finance({building = town:title(building)}), most = 1, quote = quote}
end

local function orders(town: W.Town, owner: W.Player): {Loans.Order}
    local list: {Loans.Order} = {}
    for building = C.building.first, C.building.dwelling6Upg do
        local order = project(town, owner, building)
        if order then table.insert(list, order) end
    end
    for _, order in ipairs({
        borrow(owner, R.gold, false, words.cash()),
        borrow(owner, R.crystal, false, words.crystal()),
        borrow(owner, R.gold, true, words.emergency()),
        borrow(owner, R.gems, false, words.gems()),
        borrow(owner, R.mercury, false, words.mercury()),
        borrow(owner, R.ore, false, words.ore()),
        repay(owner, R.crystal, words.repayCrystal()),
        repay(owner, R.gems, words.repayGems()),
        repay(owner, R.gold, words.repayGold()),
        repay(owner, R.mercury, words.repayMercury()),
        repay(owner, R.ore, words.repayOre()),
        repay(owner, R.sulfur, words.repaySulfur()),
        repay(owner, R.wood, words.repayWood()),
        borrow(owner, R.sulfur, false, words.sulfur()),
        borrow(owner, R.wood, false, words.wood()),
    }) do
        if order.most > 0 and order.quote(1) then table.insert(list, order) end
    end
    return list
end

-- What a morning takes, and the lines after it. Material shortages use
-- available gold first. Only the remainder can service the gold line.
local function morning(owner: W.Player, day: number): (Tally.Bundle, Lines)
    local payment: Tally.Bundle, lines: Lines = {}, {}
    local stock = owner:resource(R.gold)
    local gold = stock
    for id = R.first, R.gold do
        local old = lineOf(owner, id)
        if old.owed == 0 or day < old.nextDay then continue end
        local due = math.min(old.owed, old.due)
        local paid = math.min(due, if id == R.gold then gold else owner:resource(id))
        local left, divisor = old.owed - paid, old.divisor
        if id == R.gold then gold -= paid else payment[id] = paid end
        if paid < due then
            local fine = (due - paid) * (if id == R.wood or id == R.ore then 50 else 100)
            if gold < fine then divisor = math.max(1, divisor - 1) end
            gold = math.max(0, gold - fine)
        end
        lines[id] = {
            owed = left, due = math.min(left, old.due), divisor = divisor,
            nextDay = if left > 0 then day + 1 else C.saved.none,
        }
    end
    payment[R.gold] = stock - gold
    return payment, lines
end

local function due(owner: W.Player, day: number): Tally.Bundle
    local payment = morning(owner, day)
    return payment
end

local function collect(e: E.TurnStarted, _: E.TurnStartedResult)
    local owner = e.player
    if not owner then return end
    local payment, lines = morning(owner, W.game.day)
    for id = R.first, R.gold do
        if (payment[id] or 0) > 0 then owner:take(id, payment[id]) end
    end
    keep(owner, lines)
end

-- A computer borrows what it lacks for a building.
local function finance(e: E.Constructing, _: E.ConstructingResult)
    local town, current = e.town, W.game.current
    local owner = town.owner
    if not owner or owner.human or not current or owner.color ~= current.color
        or not town:has(C.building.marketplace) then return end
    local loan = shortfall(town, owner, e.building)
    if not loan then return end
    lend(owner, loan)
    keep(owner, loan.lines)
end

return table.freeze({account = account, orders = orders, due = due, collect = collect, finance = finance})
