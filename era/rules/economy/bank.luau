--!strict
-- One account follows the player across all marketplaces. A transfer of
-- stock never moves the debt or postpones the next collection.
local G = require("../api/game")
local Id = require("../api/ids")

export type Account = "clear" | {read asset: Id.Resource, read owed: number, read nextDay: number}
type Choice = Id.Resource | "payoff"

local function borrow(q: G.Use<Choice>, account: Account): G.Step<Account, G.World>?
    local asset, amount = q.choice, q.quantity
    if asset == "payoff" then
        if amount ~= 1 or account == "clear" or (q.funds[account.asset] or 0) < account.owed then return nil end
        return {
            save = "clear",
            effects = {{op = "resource", id = account.asset, delta = -account.owed}},
        }
    end
    if account ~= "clear" then return nil end
    local funds = q.funds[asset]
    local limit = if asset == "gold" then (q.day + 49) * 100 else q.day // 14 + 5
    if funds == nil or amount > math.min(limit, 2147483647 - funds) then return nil end
    -- Round up so splitting off a small loan cannot avoid the interest.
    return {
        save = {asset = asset, owed = amount + (amount * 30 + 99) // 100, nextDay = q.day + 1},
        effects = {{op = "resource", id = asset, delta = amount}},
    }
end

local function collect(q: G.Day, account: Account): G.Step<Account, G.World>?
    if account == "clear" or q.day < account.nextDay then return nil end
    local asset = account.asset
    local due = math.min(account.owed, (q.funds[asset] or 0) // 2)
    if due == 0 then
        return {save = {asset = asset, owed = account.owed, nextDay = q.day + 1}}
    end
    return {
        save = if account.owed == due then "clear"
            else {asset = asset, owed = account.owed - due, nextDay = q.day + 1},
        effects = {{op = "resource", id = asset, delta = -due}},
    }
end

local rule: G.Rule<Account, Choice> = {initial = "clear", use = borrow, dawn = collect}
return rule
