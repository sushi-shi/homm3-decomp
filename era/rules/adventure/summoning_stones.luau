--!strict
local C = require("../api/catalog")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local Names = require("./landmark_sites")
local words = require("../api/text").summoning_stones

local gold = C.resource.gold
-- How far behind a dwelling of a town its upgrade comes.
local upgraded = C.townDwelling.upgraded1
-- The day of the last order at each set of stones.
local used = State.object("summoning_stones.day")

type Offer = {read text: string, read affordable: boolean, read take: () -> boolean}

-- The upgraded recruits of a dwelling come first. Both lines share the
-- creatures that wait.
local function recruits(hero: W.Hero, owner: W.Player, town: W.Town): {Offer}
    local offers: {Offer} = {}
    local army = hero.army
    for level = 0, 6 do
        local dwelling = if (town:recruits(level + upgraded) or 0) > 0 then level + upgraded else level
        local count = town:recruits(dwelling) or 0
        local unit = W.game:creature(town:unit(dwelling) or C.creature.none)
        if not army or not unit or count < 1 or not army:room(unit.id) then continue end
        local text = words.troops({count = count, troops = if count == 1 then unit.name else unit.plural})
        local affordable = true
        local price: {{id: C.Resource, amount: number}} = {}
        for id = gold, 0, -1 do
            local amount = unit:cost(id) * count
            if amount == 0 then continue end
            if amount > owner:resource(id) then affordable = false end
            table.insert(price, {id = id, amount = amount})
            text ..= "  " .. words.price({amount = amount, resource = Names.goods[id + 1]})
        end
        table.insert(offers, {text = text, affordable = affordable, take = function(): boolean
            if not army:add(unit.id, count) then return false end
            for _, part in ipairs(price) do owner:take(part.id, part.amount) end
            for _, line in ipairs({level, level + upgraded}) do
                town:setRecruits(line, math.max(0, (town:recruits(line) or 0) - count))
            end
            return true
        end})
    end
    return offers
end

local function garrison(hero: W.Hero, town: W.Town): {Offer}
    local offers: {Offer} = {}
    local army, guard = hero.army, town.garrison
    local source = if guard then guard.army else town.army
    if not army or not source or guard == hero then return offers end
    local troops = source.troops
    if guard and #troops <= 1 then return offers end
    for _, troop in ipairs(troops) do
        local unit = W.game:creature(troop.creature)
        if not unit or not army:room(unit.id) then continue end
        local count = troop.count
        table.insert(offers, {
            text = words.troops({count = count, troops = if count == 1 then unit.name else unit.plural}),
            affordable = true,
            take = function(): boolean return troop:moveTo(army) end,
        })
    end
    return offers
end

local function find(hero: W.Hero, owner: W.Player, town: W.Town, transfer: boolean): {Offer}
    return if transfer then garrison(hero, town) else recruits(hero, owner, town)
end

local function towns(owner: W.Player): {W.Town}
    local list = table.clone(owner.towns)
    table.sort(list, function(a: W.Town, b: W.Town): boolean
        if a.z ~= b.z then return a.z < b.z end
        return if a.y ~= b.y then a.y < b.y else a.x < b.x
    end)
    return list
end

-- The computer takes the first town with a stack it can pay for and the
-- highest of its stacks. It empties a garrison only if it can buy nothing.
local function order(hero: W.Hero, owner: W.Player): boolean
    for _, transfer in ipairs({false, true}) do
        for _, town in ipairs(towns(owner)) do
            local offers = find(hero, owner, town, transfer)
            for i = #offers, 1, -1 do
                if offers[i].affordable then return offers[i].take() end
            end
        end
    end
    return false
end

local function spent(_: W.Hero, stones: W.Object): string?
    return if used:get(stones) == W.game.day then words.visited() else nil
end

-- Where the troops for the hero come from.
export type Service = number
local service = table.freeze({recruits = 1, garrison = 2})

local function visit(hero: W.Hero, stones: W.Object, owner: W.Player): boolean
    local ui, today = W.ui, W.game.day
    if used:get(stones) == today then return Site.refuse(words.alreadyUsed()) end
    if #owner.towns == 0 then return Site.refuse(words.noTown()) end
    if not owner.human then
        if not order(hero, owner) then return false end
        used:set(stones, today)
        return true
    end

    local way: Service? = ui:pick(words.summon(), {words.buy(), words.transfer()})
    if not way then return true end
    local transfer = way == service.garrison
    local sources: {W.Town} = {}
    local labels: {string} = {}
    for _, town in ipairs(towns(owner)) do
        if #find(hero, owner, town, transfer) > 0 then
            table.insert(sources, town)
            table.insert(labels, words.town({faction = Names.towns[town.faction + 1], name = town.name}))
        end
    end
    if #sources == 0 then return Site.refuse(words.nothing()) end
    local chosen = ui:pick(words.chooseTown(), labels)
    if not chosen then return true end

    local town = sources[chosen]
    local offers = find(hero, owner, town, transfer)
    labels = {}
    for _, offer in ipairs(offers) do
        table.insert(labels, if offer.affordable then offer.text else words.unaffordable({quote = offer.text}))
    end
    local title = if transfer then words.transferFrom({town = town.name}) else words.recruitFrom({town = town.name})
    local row = ui:pick(title, labels)
    if not row then return true end
    if not offers[row].affordable then return Site.refuse(words.cannotAfford()) end
    if offers[row].take() then used:set(stones, today) end
    return true
end

return Site.define("summoning_stones", {{
    subtype = C.landmark.stones, name = words.name, hint = words.hint, spent = spent, visit = visit,
    worth = function(_: W.Hero, _: W.Object): number return 1000 end,
}})
