--!strict
local E = require("../api/events")
local C = require("../api/catalog")

local function room(wallet: E.Wallet, resource: number): number
    return 2147483647 - math.max(0, wallet.resources[resource])
end

local function dailyProduction(resource: number): number
    if resource == C.resource.gold then return 1000 end
    if resource == C.resource.wood or resource == C.resource.ore then return 2 end
    return 1
end

local function supply(grant: E.Bonus, common: number, rare: number, gold: number)
    grant.wood = common
    grant.ore = common
    grant.mercury = rare
    grant.sulfur = rare
    grant.crystal = rare
    grant.gems = rare
    grant.gold = gold
end

return table.freeze({room = room, dailyProduction = dailyProduction, supply = supply})
