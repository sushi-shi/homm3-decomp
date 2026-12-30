--!strict
-- The computer looks for better heroes: at the start of a random map among
-- those of its faction, and later in its taverns.
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Buildings = require("../economy/building_kinds")
local Tyranny = require("../economy/tyranny")
local Ranks = require("./rival_ranks")
local Origins = require("../heroes/hero_origins")

local game = W.game
local heroCost, packRoom, rosterRoom = 2500, 64, 20
local tavern = C.building.tavern
local spellBook, catapult = C.item.spellbook, C.item.catapult

-- A hero with a poor specialty gives way to the best one of the faction that
-- is still free.
local function founders(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or game.day ~= 1 or not game.generated then return end
    for _, player in ipairs(game.players) do
        if player.human or Tyranny.leads(player.color) then continue end
        for _, hero in ipairs(player.heroes) do
            if Ranks.specialty(hero) >= 100 then continue end
            local choices: {W.Hero} = {}
            local first, last = Origins.heroesOf(Origins.home(hero))
            for id = first, last do
                local other = game:hero(id)
                if other and not other.owner and other.available and Ranks.specialty(other) > 99 then
                    table.insert(choices, other)
                end
            end
            table.sort(choices, function(a: W.Hero, b: W.Hero): boolean
                local one, two = Ranks.specialty(a), Ranks.specialty(b)
                return if one ~= two then one > two else a.id < b.id
            end)
            for _, other in ipairs(choices) do
                if hero:giveWay(other) then break end
            end
        end
    end
end

-- A safe town with many dwellings is the best place for a new hero.
local function gate(player: W.Player): W.Town?
    local best: W.Town?, most = nil, -1
    for _, town in ipairs(player.towns) do
        if town.visitor or not town:built(tavern) then continue end
        local points = if town.threatened then 0 else 16
        for dwelling = C.townDwelling.tier1, C.townDwelling.upgraded7 do
            if town:has(Buildings.dwelling(dwelling)) then points += 1 end
        end
        if points > most then best, most = town, points end
    end
    return best
end

-- The weakest hero who walks on the map can make room on a random map. A
-- map's own characters are never sent away.
local function weakest(heroes: {W.Hero}): W.Hero?
    for i = #heroes, 1, -1 do
        local hero = heroes[i]
        local square = hero.square
        if hero.row > 0 and square and not square.water then return hero end
    end
    return nil
end

local function release(old: W.Hero, new: W.Hero): boolean
    local army = old.army
    for _, troop in ipairs(if army then army.troops else {}) do
        if not troop.free then return false end
    end
    local goods: {W.Piece} = {}
    for _, list in ipairs({old.worn, old.pack}) do
        for _, piece in ipairs(list) do
            if piece.artifact ~= spellBook and piece.artifact ~= catapult then table.insert(goods, piece) end
        end
    end
    if #new.worn + #new.pack + #goods > packRoom then return false end
    for _, piece in ipairs(goods) do
        if not piece:pass(new) then return false end
    end
    return old:dismiss() == true
end

local lastHire = State.player("rival_recruitment.day")
local function draft(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or player.human or game.day <= 1 or lastHire:get(player) == game.day
        or Tyranny.leads(player.color) then return end
    local town = gate(player)
    local cost = if G.enabled("sponsored_draft") then 0 else heroCost
    if not town or game.maxHeroes < 1 or (player:resource(C.resource.gold) or 0) < cost then return end
    local best: W.Hero?, value = nil, -1
    for _, hero in ipairs(player.tavern) do
        local points = Ranks.score(hero)
        if points > value then best, value = hero, points end
    end
    if not best then return end
    local heroes = Ranks.list(player)
    if #player.heroes >= math.min(8, game.maxHeroes, 2 + game.difficulty) or #heroes >= rosterRoom then
        local last = if game.generated then weakest(heroes) else nil
        if not last or value <= Ranks.score(last) or not release(last, best) then return end
    end
    if town:hireHero(best, cost) then lastHire:set(player, game.day) end
end

return table.freeze({founders = founders, draft = draft})
