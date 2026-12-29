--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local W = require("../api/world")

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

-- A stock for somebody who enters the game.
local function endow(player: W.Player, common: number, rare: number, gold: number)
    local R = C.resource
    for _, id in ipairs({R.wood, R.ore}) do player:give(id, common) end
    for _, id in ipairs({R.mercury, R.sulfur, R.crystal, R.gems}) do player:give(id, rare) end
    player:give(R.gold, gold)
end

return table.freeze({endow = endow, room = room, dailyProduction = dailyProduction, supply = supply})
