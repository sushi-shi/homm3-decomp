--!strict
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local roster = require("./rival_roster")

-- The computer's first heroes arrive with experience.
local function veterans(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or W.game.day ~= 1 then return end
    for _, hero in ipairs(W.game.heroes) do
        local owner = hero.owner
        if not owner or owner.human or not owner.alive then continue end
        local gain = G.measure("reward", 0, {rank = W.game.difficulty, level = hero.level, high = 1000000})
        if gain > 0 then hero:addExperience(gain) end
    end
end

-- The computer goes for towns without an owner and for those of a person.
local function rival(player: W.Player, town: W.Town): boolean
    local owner = town.owner
    return player.alive and not player.human and (not owner or not owner:allied(player))
end

local function covet(e: E.TownNumber, r: E.TownNumberResult)
    if e.what ~= "conquest" or not G.enabled("hostile_ai") then return end
    local town, hero = e.town, W.game:hero(e.id)
    local player = if hero then hero.owner else nil
    if not town or not player or not rival(player, town) then return end
    local owner, gate = town.owner, town.square
    if owner and not owner.human or not gate or not gate:seen(player) then return end
    r.value += if owner then 5000000 else 500000
end

-- Every Monday the computer learns what lies around these towns.
local function scout(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or W.game.weekday ~= 1 or not G.enabled("town_intelligence") then return end
    for _, town in ipairs(W.game.towns) do
        local owner, gate = town.owner, town.square
        if owner and not owner.human or not gate then continue end
        for color = 0, 7 do
            local player = W.game:player(color)
            if player and rival(player, town) then player:reveal(gate, 5) end
        end
    end
end

-- Top up the first ally who needs help. A player can give only its
-- surplus, so the next ally cannot send the same supplies back.
local reserve = {20, 10, 20, 10, 10, 10, 5000, 10}
local function share(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "settle" or e.subject ~= "summary" or not roster.computer(e) then return end
    local team = e.players[e.player].team
    if team < 0 then return end
    for step = 1, #e.players - 1 do
        local id = (e.player + step) % #e.players
        local ally = e.players[id]
        if not ally.alive or ally.human or ally.team ~= team then continue end
        for i, minimum in ipairs(reserve) do
            local stock = 2147483647 - ally.capacity[i - 1]
            local surplus = e.wallet.resources[i - 1] - minimum
            if stock >= minimum or surplus <= 0 then continue end
            r.transfer.amount[i - 1] = math.min(minimum - stock, surplus)
            r.transfer.enabled = true
            r.transfer.to = id
        end
        if r.transfer.enabled then return end
    end
end

return table.freeze({veterans = veterans, covet = covet, scout = scout, share = share})
