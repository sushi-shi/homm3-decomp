--!strict
-- The same lender handles cash, construction shortfalls and early repayment.
-- Each resource has independent terms, even after its balance returns to zero.
local G = require("../api/game")
local Id = require("../api/ids")
export type Line = {read owed: number, read due: number, read divisor: number, read nextDay: number}
export type Book = {read [Id.Resource]: Line?}
export type Choice = "project" | "cash" | "emergency" | "wood" | "mercury" | "ore" | "sulfur" | "crystal" | "gems"
    | "repayGold" | "repayWood" | "repayMercury" | "repayOre" | "repaySulfur" | "repayCrystal" | "repayGems"
local currencies: {Id.Resource} = {"wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold"}
local repayments: {[string]: Id.Resource?} = {
    repayGold = "gold", repayWood = "wood", repayMercury = "mercury", repayOre = "ore",
    repaySulfur = "sulfur", repayCrystal = "crystal", repayGems = "gems",
}

local function limit(q: G.Day, id: Id.Resource): number
    return (if id == "gold" then 3000 else 6) + 2 * (q.income[id] or 0)
end

local function lend(q: G.Use<Choice>, prior: Book): G.Step<Book, G.World>?
    local updated: {[Id.Resource]: Line} = {}
    local effects: {G.Resource} = {}
    local repay = repayments[q.choice]
    if q.choice == "project" and (q.price.mithril or 0) > (q.funds.mithril or 0) then return nil end
    for _, id in ipairs(currencies) do
        local old = prior[id]
        local funds = q.funds[id] or 0
        if repay == id then
            if q.quantity ~= 1 or not old or old.owed == 0 or funds < old.owed then return nil end
            -- Clearing at least half the normal line earns better future terms.
            local divisor = old.divisor
            if old.owed * 2 >= limit(q, id) then divisor = math.min(100000, divisor + 1) end
            if divisor ~= 4 then updated[id] = {owed = 0, due = 0, divisor = divisor, nextDay = 0} end
            effects[#effects + 1] = {op = "resource", id = id, delta = -old.owed}
            continue
        end
        local principal = if q.choice == "project" then (q.price[id] or 0) - funds
            elseif q.choice == id or (id == "gold" and (q.choice == "cash" or q.choice == "emergency")) then q.quantity else 0
        if principal <= 0 then
            if old then updated[id] = old end
            continue
        end
        local line: Line = old or {owed = 0, due = 0, divisor = 4, nextDay = 0}
        -- An additional loan may never defer an installment already due.
        if line.owed > 0 and line.nextDay <= q.day then return nil end
        local factor = if q.choice == "emergency" then 2 else 1
        if principal + line.owed > factor * limit(q, id) or principal > 2147483647 - funds then return nil end
        local interest = (principal * factor + line.divisor - 1) // line.divisor
        local owed = principal + interest
        local daily = (owed + 9) // 10
        if line.owed > 2147483647 - owed or line.due > 2147483647 - daily then return nil end
        updated[id] = {
            owed = line.owed + owed, due = line.due + daily, divisor = line.divisor,
            nextDay = if line.owed > 0 then line.nextDay else q.day + 1,
        }
        effects[#effects + 1] = {op = "resource", id = id, delta = principal}
    end
    if #effects == 0 then return nil end
    return {save = updated, effects = effects}
end

local function collect(q: G.Day, prior: Book): G.Step<Book, G.World>?
    local updated: {[Id.Resource]: Line} = {}
    local effects: {G.Resource} = {}
    local gold = q.funds.gold or 0
    local open = false
    -- Material shortages use available gold first. Only the remainder
    -- can service the gold line, and the treasury sees a single gold debit.
    for _, id in ipairs(currencies) do
        local old = prior[id]
        if not old then continue end
        if old.owed == 0 or q.day < old.nextDay then
            updated[id] = old
            continue
        end
        open = true
        local owed = math.min(old.owed, old.due)
        local paid = math.min(owed, if id == "gold" then gold else q.funds[id] or 0)
        local left = old.owed - paid
        if id == "gold" then gold -= paid
        elseif paid > 0 then effects[#effects + 1] = {op = "resource", id = id, delta = -paid} end
        local divisor = old.divisor
        if paid < owed then
            local fine = (owed - paid) * (if id == "wood" or id == "ore" then 50 else 100)
            if gold < fine then divisor = math.max(1, divisor - 1) end
            gold = math.max(0, gold - fine)
        end
        if left > 0 or divisor ~= 4 then
            updated[id] = {
                owed = left, due = math.min(left, old.due), divisor = divisor,
                nextDay = if left > 0 then q.day + 1 else 0,
            }
        end
    end
    if not open then return nil end
    local spent = (q.funds.gold or 0) - gold
    if spent > 0 then effects[#effects + 1] = {op = "resource", id = "gold", delta = -spent} end
    return {save = updated, effects = effects}
end

local book: G.Rule<Book, Choice> = {initial = {}, use = lend, dawn = collect}
return book
