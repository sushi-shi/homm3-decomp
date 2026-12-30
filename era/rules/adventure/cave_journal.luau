--!strict
-- What the chambers, the rogues and the battles of the Adventure Cave share.
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").adventure_cave

local largest = 2147483647

local function fields(name: string, count: number): {State.Saved<W.Hero>}
    local list: {State.Saved<W.Hero>} = {}
    for i = 1, count do list[i] = State.hero(name .. tostring(i)) end
    return list
end

-- What a hero has learned from the hermits, 0 to 3 in each discipline, and
-- the trade goods in the hero's bags.
local studied = fields("adventure_cave.studied", 4)
local cargo = fields("adventure_cave.cargo", 8)
-- What a hero can carry for a buyer.
export type Ware = number
local ware = table.freeze({
    rareBooks = 1, mandrakeRoots = 2, tulipBulbs = 3, toys = 4, wine = 5, dogArmor = 6, threeHandedSwords = 7,
    spentWands = 8,
})
local goods = table.freeze({
    "rare books", "mandrake roots", "tulip bulbs", "toys", "wine", "dog armor", "three-handed swords", "spent wands",
})
local lessons = table.freeze({"Wealth", "Combat", "Magic", "Voodoo"})
local mastery = table.freeze({
    "Double gold from treasure chests.", "Your troops can retaliate repeatedly.",
    "Cast twice in the first round.", "Melee attacks strip flight and shooting.",
})
-- What the hermits teach.
export type Discipline = number
local discipline = table.freeze({wealth = 1, combat = 2, magic = 3, voodoo = 4})

local function mastered(hero: W.Hero?, lesson: Discipline): boolean
    return hero ~= nil and studied[lesson]:get(hero) >= 3
end

-- The gifts of the pools and altars last until the week ends. Each is a bit.
local since = State.hero("adventure_cave.since")
local pools = State.hero("adventure_cave.pools") :: State.Saved<W.Hero, C.Saved>
local altars = State.hero("adventure_cave.altars") :: State.Saved<W.Hero, C.Saved>
-- A pool blesses the troops with the spell of the same place in this list.
local spells = table.freeze({C.spell.bless, C.spell.tailWind, C.spell.shield, C.spell.bloodLust})

local function monday(): number
    return W.game.day - (W.game.day - 1) % 7
end

local function active(hero: W.Hero, gifts: State.Saved<W.Hero, C.Saved>): C.Saved
    return if since:get(hero) == monday() then gifts:get(hero) else C.saved.none
end

local function receive(hero: W.Hero, gifts: State.Saved<W.Hero, C.Saved>, gift: number)
    if since:get(hero) ~= monday() then
        since:set(hero, monday())
        pools:set(hero, C.saved.none)
        altars:set(hero, C.saved.none)
    end
    gifts:set(hero, bit32.bor(gifts:get(hero), bit32.lshift(1, gift)))
end

local function load(hero: W.Hero, item: Ware)
    cargo[item]:set(hero, math.min(largest - 1, cargo[item]:get(hero)) + 1)
end

-- Pay as much as the treasury has room for. How much that was.
local function pay(owner: W.Player, resource: C.Resource, amount: C.Amount): number
    local gain = math.min(amount, largest - math.max(0, owner:resource(resource)))
    owner:give(resource, gain)
    return gain
end

-- An artifact that rogues trade in.
local function tradable(id: C.Item): boolean
    return id >= C.item.centaursAxe and id ~= C.item.artifactLock and id ~= C.item.highlightedSlot
end

local function permitted(id: C.Item): boolean
    local artifact = W.game:artifact(id)
    return tradable(id) and artifact ~= nil and not artifact.banned and not artifact.disabled
end

-- Each buyer takes all lots of one kind at once. A town only buys toys if it
-- has a marketplace.
local buyers: {[C.Object]: {item: Ware, price: number}} = {
    [C.object.shrine1] = {item = ware.rareBooks, price = 1000},
    [C.object.shrine2] = {item = ware.rareBooks, price = 2000},
    [C.object.shrine3] = {item = ware.rareBooks, price = 3000},
    [C.object.windmill] = {item = ware.tulipBulbs, price = 2000},
    [C.object.witchHut] = {item = ware.mandrakeRoots, price = 5000},
    [C.object.town] = {item = ware.toys, price = 1000},
    [C.object.tavern] = {item = ware.wine, price = 2000},
    [C.object.defenseTower] = {item = ware.dogArmor, price = 2000},
    [C.object.mercCamp] = {item = ware.threeHandedSwords, price = 2000},
    [C.object.magicSchool] = {item = ware.spentWands, price = 4000},
}

local function sell(e: E.Visiting, _: E.VisitingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner then return end
    local buyer = buyers[place.site]
    if not buyer then return end
    local town = place.town
    if place.site == C.object.town and not (town and town:has(C.building.marketplace)) then return end
    local count = cargo[buyer.item]:get(hero)
    local room = largest - math.max(0, owner:resource(C.resource.gold))
    if count < 1 or count > room // buyer.price then return end
    local price = count * buyer.price
    local ui = W.ui
    if e.human and not ui:ask(words.sellCargo({gold = price, goods = goods[buyer.item]})) then
        ui:message(words.keptGoods())
        return
    end
    cargo[buyer.item]:set(hero, 0)
    owner:give(C.resource.gold, price)
    if e.human then
        ui:message(words.payment(), {C.resource.gold, price})
        ui:refresh()
    end
end

-- A master of Wealth finds twice the gold in a chest.
local function take(e: E.Taking, _: E.TakingResult)
    local place = e.object
    if place and place.site == C.object.treasureChest and place.variant == C.chest.ordinary
        and place.artifact < C.item.first and mastered(e.hero, discipline.wealth) then
        place.amount = math.min(7500, 2 * place.amount)
    end
end

return table.freeze({
    studied = studied, lessons = lessons, mastery = mastery, mastered = mastered,
    discipline = discipline, ware = ware,
    pools = pools, altars = altars, spells = spells, active = active, receive = receive,
    goods = goods, load = load, pay = pay, permitted = permitted,
    sell = sell, take = take,
})
