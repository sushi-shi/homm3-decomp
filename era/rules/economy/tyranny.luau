--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Origins = require("../heroes/hero_origins")
local R, O = C.resource, C.object

-- The color of the Tyrant plus one, zero without one.
local seat = State.game("tyrant.color") :: State.Global<C.Saved>

-- Other rules leave the Tyrant alone. It neither trades nor retrains.
local function leads(color: C.Color): boolean
    return color >= 0 and seat:get() == color + 1
end

-- Neutral towns whose gate is free.
local function holdings(): {W.Town}
    local free: {W.Town} = {}
    for _, town in ipairs(W.game.towns) do
        if town.owner or town.garrison or town.visitor then continue end
        local gate = W.game:object(town.x, town.y, town.z)
        if gate and gate.kind == O.town then table.insert(free, town) end
    end
    return free
end

local function tavern(town: W.Town): boolean
    return town:has(C.building.tavern) or town:allowed(C.building.tavern)
end

-- Heroes of the extensions come first. A map without them can still
-- support the new faction using ordinary heroes legal for that seat.
local function recruits(ruler: W.Player): ({W.Hero}, number)
    local queue: {W.Hero}, special: {W.Hero} = {}, {}
    for _, hero in ipairs(W.game.heroes) do
        if hero.unused then
            table.insert(special, hero)
        elseif hero:recruitable(ruler) then
            table.insert(if Origins.ofCampaign(hero.id) then special else queue, hero)
        end
    end
    local common = #queue
    for _, hero in ipairs(special) do table.insert(queue, hero) end
    return queue, common
end

local function endow(ruler: W.Player, towns: number)
    local rank = W.game.difficulty + towns
    local function share(base: number): number
        return G.measure("reward", base, {rank = rank, high = 1000000})
    end
    local supplies, scarce = share(5), share(3)
    ruler:give(R.wood, supplies)
    ruler:give(R.ore, supplies)
    for _, id in ipairs({R.mercury, R.sulfur, R.crystal, R.gems}) do ruler:give(id, scarce) end
    ruler:give(R.gold, share(10000))
end

local function unite(_: E.MapPrepared, _: E.MapPreparedResult)
    local game = W.game
    local ruler, towns = game.vacancy, holdings()
    if not ruler or #towns == 0 or #towns > 72 then return end
    local hosts = false
    for _, town in ipairs(towns) do hosts = hosts or tavern(town) end
    local queue, common = recruits(ruler)
    if not hosts or #queue == 0 or not ruler:enter(C.deadline.usual) then return end
    seat:set(ruler.color + 1)
    endow(ruler, #towns)

    local limit = G.measure("limit", 0, {rank = game.difficulty, low = 1, high = game.maxHeroes})
    for _, town in ipairs(towns) do
        town:capture(ruler)
        if not town:has(C.building.tavern) and not (tavern(town) and town:build(C.building.tavern)) then continue end
        if #ruler.heroes >= limit or #queue == 0 then continue end
        local pick = G.roll(if #queue > common then common + 1 else 1, #queue)
        local hero = queue[pick]
        queue[pick] = queue[#queue]
        table.remove(queue)
        town:station(hero)
    end
    for _, mine in ipairs(game:objects(O.mine)) do
        local guards = mine.guards
        if not mine.owner and mine.resource >= 0 and (not guards or #guards.troops == 0) then mine:claim(ruler) end
    end
    for _, kind in ipairs({O.creatureGenerator1, O.creatureGenerator4}) do
        for _, home in ipairs(game:objects(kind)) do
            local guards = home.guards
            if not home.owner and (not guards or #guards.troops == 0) then home:claim(ruler) end
        end
    end
    -- The rest of the special heroes wait in the taverns of the Tyrant.
    for _, hero in ipairs(game.heroes) do
        if hero.unused then hero:offer(ruler) end
    end
end

local function proclaim(e: E.TurnStarted, _: E.TurnStartedResult)
    local player, ruler = e.player, W.game:player(seat:get() - 1)
    if not player or not player.human or not ruler or W.game.day ~= 1 then return end
    W.ui:sound("Graveyard.wav")
    W.ui:message(T.tyrant.united({color = ruler.colorName}), {C.picture.color, ruler.color})
end

return table.freeze({unite = unite, proclaim = proclaim, leads = leads})
