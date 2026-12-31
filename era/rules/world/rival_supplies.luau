--!strict
-- Troops go to the stronger hero when two of the computer's heroes meet, and
-- from the garrison of a safe town to one of its two best heroes.
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Ranks = require("./rival_ranks")

local game = W.game
-- The day on which an enemy was last seen near a town.
local danger = State.town("rival_supplies.danger") :: State.Saved<W.Town, C.Saved>

-- What `count` creatures cost more after their training, or nothing if the
-- owner cannot pay.
local function bill(owner: W.Player, from: W.Creature, into: W.Creature, count: number): {number}?
    local cost: {number} = {}
    for resource = C.resource.wood, C.resource.gold do
        local price = math.max(0, (into:cost(resource) or 0) - (from:cost(resource) or 0)) * count
        if price > (owner:resource(resource) or 0) then return nil end
        cost[resource + 1] = price
    end
    return cost
end

local function pay(owner: W.Player, cost: {number})
    for i, price in ipairs(cost) do
        if price > 0 then owner:take(i - 1, price) end
    end
end

-- Stacks join their own kind for nothing. Next come the two forms of one
-- creature, where all of them end up as the better one.
local function join(troop: W.Troop, count: number, owner: W.Player, army: W.Army): boolean
    local kind = game:creature(troop.creature)
    if not kind then return false end
    local troops = army.troops
    for _, other in ipairs(troops) do
        if other.creature == kind.id and troop:join(other, count) then return true end
    end
    local free = G.enabled("sponsored_upgrades")
    local better = kind.upgrade
    for _, other in ipairs(troops) do
        local target = game:creature(other.creature)
        if not target or target.id == kind.id then continue end
        local next = target.upgrade
        if better and better.id == target.id then
            local cost = if free then {} else bill(owner, kind, target, count)
            if cost and troop:join(other, count) then
                pay(owner, cost)
                return true
            end
        elseif next and next.id == kind.id then
            local cost = if free then {} else bill(owner, target, kind, other.count)
            if cost and other:become(kind.id) and troop:join(other, count) then
                pay(owner, cost)
                return true
            end
        end
    end
    return false
end

-- One of each weaker creature stays behind, and an army never goes entirely.
local function send(from: W.Army, hero: W.Hero)
    local army, owner = hero.army, hero.owner
    if not army or not owner then return end
    local troops = from.troops
    local groups = #troops
    for _, troop in ipairs(troops) do
        local creature = game:creature(troop.creature)
        if not creature then continue end
        local stays = groups == 1 or creature.tier <= 3
        local count = troop.count - (if stays then 1 else 0)
        if count > 0 and join(troop, count, owner, army) and not stays then groups -= 1 end
    end
end

local function computer(hero: W.Hero): W.Player?
    local owner = hero.owner
    return if owner and not owner.human and owner.alive then owner else nil
end

local function meeting(e: E.HeroesMet, _: E.HeroesMetResult)
    local first, second = e.hero, e.other
    if not first or not second then return end
    local owner, other = computer(first), second.owner
    if not owner or not other or other.color ~= owner.color then return end
    for _, hero in ipairs(Ranks.list(owner)) do
        if hero.id ~= first.id and hero.id ~= second.id then continue end
        local army = if hero.id == first.id then second.army else first.army
        if army then send(army, hero) end
        return
    end
end

-- The garrison of a town that was in danger stays for another week.
local function visit(e: E.Visiting, _: E.VisitingResult)
    local hero = e.hero
    local town = if e.object then e.object.town else nil
    if not hero or not town then return end
    local owner, holder = computer(hero), town.owner
    if not owner or not holder or holder.color ~= owner.color then return end
    local rank = Ranks.position(hero)
    if rank < 1 or rank > 2 then return end
    if town.threatened then
        danger:set(town, game.day)
        return
    end
    local last = danger:get(town)
    if last > 0 and game.day - last <= 7 then return end
    danger:set(town, 0)
    local army = town.army
    if army then send(army, hero) end
end

return table.freeze({meeting = meeting, visit = visit})
