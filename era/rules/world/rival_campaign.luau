--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local G = require("../api/game")
local W = require("../api/world")
local State = require("../api/state")
local Lending = require("../economy/lending")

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
    if owner and not owner.human or not gate or not player:sees(gate) then return end
    r.value += if owner then 5000000 else 500000
end

-- Every Monday the computer learns what lies around these towns.
local function scout(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or W.game.weekday ~= C.weekday.monday or not G.enabled("town_intelligence") then return end
    for _, town in ipairs(W.game.towns) do
        local owner, gate = town.owner, town.square
        if owner and not owner.human or not gate then continue end
        for color = 0, 7 do
            local player = W.game:player(color)
            if player and rival(player, town) then player:reveal(gate, 5) end
        end
    end
end

-- When the turn of a computer is over and the next player has the income of
-- the morning, it tops up the first ally who needs help. It gives only what
-- it can spare, so the next ally cannot send the same supplies back.
local reserve = {20, 10, 20, 10, 10, 10, 5000, 10}
local giver = State.game("team_funds.giver") :: State.Global<C.Saved> -- the color plus one
local function finished(e: E.TurnEnded, _: E.TurnEndedResult)
    giver:set(if e.player then e.player.color + 1 else 0)
end

-- `morning` is the day on which the giver's debts fall due next.
local function help(from: W.Player, ally: W.Player, morning: number): boolean
    local gave, debts = false, Lending.due(from, morning)
    for i, minimum in ipairs(reserve) do
        local id = i - 1
        local missing = minimum - ally:resource(id)
        local surplus = from:resource(id) - math.max(minimum, debts[id] or 0)
        if missing <= 0 or surplus <= 0 then continue end
        local amount = math.min(missing, surplus)
        if from:take(id, amount) then
            ally:give(id, amount)
            gave = true
        end
    end
    return gave
end

local function share(e: E.TurnStarted, _: E.TurnStartedResult)
    local from = W.game:player(giver:get() - 1)
    giver:set(0)
    if not from or not from.alive or from.human or from.team < 0 then return end
    -- After the last player of a day it is the morning of the next one already.
    local morning = if e.first then W.game.day else W.game.day + 1
    for step = 1, 7 do
        local ally = W.game:player((from.color + step) % 8)
        if ally and ally.alive and not ally.human and ally:allied(from) and help(from, ally, morning) then return end
    end
end

return table.freeze({veterans = veterans, covet = covet, scout = scout, finished = finished, share = share})
