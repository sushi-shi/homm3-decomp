--!strict
-- War machines for sale. The smithy of a town and the Ballista Yard sell
-- one kind each, a War Machine Factory all three. Workshops of a town also
-- improve the machines of a hero.
local E = require("../api/events")
local W = require("../api/world")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local State = require("../api/state")
local M = require("./machine_profiles")
local game, gold = W.game, C.resource.gold

type Machine = M.Machine
local machines: {Machine} = {"ballista", "cart", "tent"}
local items: {[Machine]: number} = {
    ballista = C.item.ballista, cart = C.item.ammoCart, tent = C.item.firstAidTent,
}

-- A counter in a town. It keeps one more than its stock. Zero stands for a
-- counter that nobody has filled yet, as in a new town. It has one machine.
type Counter = {read machine: Machine, read building: C.Building, read shelf: State.Saved<W.Town, C.Saved>}
local smithies: {Machine} = {"ballista", "tent", "cart", "cart", "tent", "ballista", "cart", "tent", "ballista"}
local smithy = State.town("machine_stock.smithy") :: State.Saved<W.Town, C.Saved>
local yard = State.town("machine_stock.yard") :: State.Saved<W.Town, C.Saved>
local stronghold = C.faction.stronghold

local function counters(town: W.Town): {Counter}
    local list: {Counter} = {}
    for _, machine in ipairs(machines) do
        if machine == "ballista" and town.faction == stronghold then
            table.insert(list, {machine = machine, building = C.building.extra1, shelf = yard})
        elseif machine == smithies[town.faction + 1] then
            table.insert(list, {machine = machine, building = C.building.blacksmith, shelf = smithy})
        end
    end
    return list
end

local function stock(town: W.Town, counter: Counter): number
    local kept = counter.shelf:get(town)
    return if kept == C.saved.none then 1 else kept - 1
end

local function fill(town: W.Town, counter: Counter, count: number)
    counter.shelf:set(town, count + 1)
end

local halls = {C.building.villageHall, C.building.townHall, C.building.cityHall, C.building.capitolHall}
local function working(town: W.Town, counter: Counter): boolean
    if not town:has(counter.building) then return false end
    for _, hall in ipairs(halls) do
        if town:built(hall) then return true end
    end
    return false
end

-- A factory remembers the last visitor until its next delivery.
local shelves: {[Machine]: State.Saved<W.Object>} = {
    ballista = State.object("machine_stock.ballista"),
    cart = State.object("machine_stock.cart"),
    tent = State.object("machine_stock.tent"),
}
local customer = State.object("machine_stock.customer") :: State.Saved<W.Object, C.Saved>

-- Town stock carries forward. Factories receive a fresh batch.
local function batch(left: number): number
    local limit = G.measure("limit", 32767, {low = 1, high = 32767})
    return G.measure("growth", left, {high = limit})
end

local function monday(_e: E.DayStarted, _: E.DayStartedResult)
    if (game.day - 1) % 7 ~= 0 then return end
    for _, town in ipairs(game.towns) do
        for _, counter in ipairs(counters(town)) do
            fill(town, counter, if not working(town, counter) then 1
                elseif game.day == 1 then batch(0) else batch(stock(town, counter)))
        end
    end
    for _, factory in ipairs(game:objects(C.object.warMachineFactory)) do
        for _, machine in ipairs(machines) do shelves[machine]:set(factory, batch(0)) end
        customer:set(factory, C.saved.none)
    end
end

-- The hero pays and gets the machines. Nothing is sold to a hero who has
-- no place for them.
local function sell(hero: W.Hero, machine: Machine, count: number): boolean
    local owner, unit = hero.owner, game:machine(M.creatures[machine])
    if count <= 0 or not owner or not unit then return false end
    for resource = C.resource.first, C.resource.gold do
        if owner:resource(resource) < unit:cost(resource) * count then return false end
    end
    if not hero:setMachines(unit.id, hero:machines(unit.id) + count) then return false end
    for resource = C.resource.first, C.resource.gold do
        local price = unit:cost(resource) * count
        if price > 0 then owner:take(resource, price) end
    end
    return true
end

local function room(hero: W.Hero, machine: Machine): number
    local owned = hero:machines(M.creatures[machine])
    return if owned > 0 or hero:canWear(items[machine]) then game.rules.machines - owned else 0
end

-- The computer buys all it can pay for.
local function affordable(hero: W.Hero, machine: Machine, left: number): number
    local owner, unit = hero.owner, game:machine(M.creatures[machine])
    if not owner or not unit then return 0 end
    local count = math.min(left, room(hero, machine))
    for resource = C.resource.first, C.resource.gold do
        local price = unit:cost(resource)
        if price > 0 then count = math.min(count, owner:resource(resource) // price) end
    end
    return math.max(0, count)
end

-- The recruitment window with a page for every machine.
local function browse(hero: W.Hero, kinds: {Machine}, left: {number}): {number}
    local rows: {number} = {}
    for i, machine in ipairs(kinds) do
        table.insert(rows, M.creatures[machine])
        table.insert(rows, math.min(left[i], room(hero, machine)))
    end
    return W.ui:shop(hero, rows)
end

-- A hero of the computer looks at one building first and then at the others.
type Turn = number
local turn = table.freeze({chosen = 1, others = 2})
local function serve(town: W.Town, hero: W.Hero, first: C.Building)
    for pass: Turn = turn.chosen, turn.others do
        for _, counter in ipairs(counters(town)) do
            if (counter.building == first) ~= (pass == turn.chosen) or not working(town, counter) then continue end
            local left = stock(town, counter)
            local count = affordable(hero, counter.machine, left)
            if sell(hero, counter.machine, count) then fill(town, counter, left - count) end
        end
    end
end

-- An allied shop does not sell. An empty counter sells nothing either, not
-- even the machine that the game itself would offer.
local function trade(town: W.Town, hero: W.Hero, building: C.Building): boolean
    for _, counter in ipairs(counters(town)) do
        if counter.building ~= building then continue end
        if not town.owner or town.owner ~= hero.owner then return true end
        local count = browse(hero, {counter.machine}, {stock(town, counter)})[1] or 0
        if sell(hero, counter.machine, count) then fill(town, counter, stock(town, counter) - count) end
        W.ui:refresh()
        return true
    end
    return false
end

local deliveries: {Machine} = {"tent", "ballista", "cart"}
local function factory(e: E.Visiting, r: E.VisitingResult)
    local site, hero = e.object, e.hero
    if not site or not hero or site.site ~= C.object.warMachineFactory then return end
    r.handled = true
    local owner = hero.owner
    if not owner then return end
    if e.human then
        local left: {number} = {}
        for i, machine in ipairs(machines) do left[i] = shelves[machine]:get(site) end
        local chosen = browse(hero, machines, left)
        for i, machine in ipairs(machines) do
            local count = chosen[i] or 0
            if sell(hero, machine, count) then shelves[machine]:set(site, left[i] - count) end
        end
        W.ui:refresh()
    else
        for _, machine in ipairs(deliveries) do
            local left = shelves[machine]:get(site)
            local count = affordable(hero, machine, left)
            if sell(hero, machine, count) then shelves[machine]:set(site, left - count) end
        end
    end
    customer:set(site, owner.color + 1)
end

-- A right click tells the stock of a factory that the team has visited
-- since the last delivery.
local function inspect(e: E.Clicked, r: E.ClickedResult)
    local site, viewer = e.object, e.player
    if not site or not viewer or site.kind ~= C.object.warMachineFactory then return end
    local color = customer:get(site) - 1
    local last = if color >= C.color.first then game:player(color) else nil
    if not last or last.team ~= viewer.team then return end
    r.handled = true
    local pictures: {number}, numbers: {string} = {}, {}
    for _, machine in ipairs(machines) do
        table.insert(pictures, C.picture.artifact)
        table.insert(pictures, items[machine])
        table.insert(numbers, tostring(shelves[machine]:get(site)))
    end
    W.ui:popup(site.name, pictures, numbers)
end

-- ---------------------------------------------------------------- Workshops

-- A workshop improves three machines a day, for all heroes together.
local daily = 3
local workday = State.town("machine_upgrades.day")
local done = State.town("machine_upgrades.count")
local divisors: {[Machine]: number} = {ballista = 5, cart = 4, tent = 3}

local function used(town: W.Town): number
    return if workday:get(town) == game.day then done:get(town) else 0
end

local function price(unit: W.Creature, machine: Machine, level: number): number
    return math.min(N.maximum, unit:cost(gold) * level // divisors[machine])
end

local function improve(town: W.Town, hero: W.Hero, machine: Machine, cost: number): boolean
    local owner = hero.owner
    if not owner or not owner:take(gold, cost) then return false end
    M.raise(hero, machine)
    done:set(town, used(town) + 1)
    workday:set(town, game.day)
    return true
end

local function improveAll(town: W.Town, hero: W.Hero)
    local owner = hero.owner
    if not owner or town.owner ~= owner then return end
    for _, counter in ipairs(counters(town)) do
        local unit = game:machine(M.creatures[counter.machine])
        if not unit or not working(town, counter) or hero:machines(unit.id) == 0 then continue end
        while used(town) < daily and M.level(hero, counter.machine) < hero.level do
            local cost = price(unit, counter.machine, M.level(hero, counter.machine) + 1)
            if cost > owner:resource(gold) or not improve(town, hero, counter.machine, cost) then break end
        end
    end
end

-- Another quote follows every confirmed one until something is missing.
local function forge(town: W.Town, hero: W.Hero, building: C.Building): boolean
    if not town.owner or town.owner ~= hero.owner then return false end
    local text, first = T.machine_upgrades, true
    for _, counter in ipairs(counters(town)) do
        local machine = counter.machine
        local unit = game:machine(M.creatures[machine])
        if counter.building ~= building or not unit or hero:machines(unit.id) == 0 then continue end
        while true do
            local owner = hero.owner
            if not owner then return true end
            local level, left: C.Amount = M.level(hero, machine) + 1, math.max(0, daily - used(town))
            local cost = price(unit, machine, level)
            local reason = if left == 0 then text.dailyLimit()
                elseif level > hero.level then text.heroLimit()
                elseif owner:resource(gold) < cost then text.noGold()
                else ""
            if reason ~= "" and not first then return true end
            local title = text.nextLevel({level = level, machine = unit.name})
            local question = text.upgrade({
                building = town:title(building), gold = cost, hero = hero.name, level = level, machine = unit.name,
            }) .. "\n\n"
            local pictures = {C.picture.artifact, items[machine], C.picture.smallGold, cost}
            if reason ~= "" then
                W.ui:message(question .. reason, pictures, {title})
                return true
            end
            question ..= title .. "\n\n" .. M.strength(machine, level, hero.level, hero:skill(M.proficiency[machine]))
                .. "\n" .. text.remaining({upgrades = left})
            if not W.ui:ask(question, pictures, {title}) or not improve(town, hero, machine, cost) then return true end
            W.ui:refresh()
            first = false
        end
    end
    return false
end

-- Both deal at the same buildings, and only one handler can take a click.
-- So whoever hears of it first sends the hero to the shop and then to the
-- workshop.
local function counter(e: E.Clicked, r: E.ClickedResult)
    local town, hero = e.town, e.hero
    if not town or not hero then return end
    if G.enabled("machine_stock") and trade(town, hero, e.slot) then r.handled = true end
    if G.enabled("machine_upgrades") and forge(town, hero, e.slot) then r.handled = true end
end

-- ------------------------------------------------------------- The computer

local function residents(town: W.Town, first: W.Hero?, second: W.Hero?): {W.Hero}
    local list: {W.Hero} = {}
    if first and first.owner == town.owner then table.insert(list, first) end
    if second and second.owner == town.owner then table.insert(list, second) end
    return list
end

local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or player.human then return end
    for _, town in ipairs(game.towns) do
        if town.owner ~= player then continue end
        for _, hero in ipairs(residents(town, town.garrison, town.visitor)) do improveAll(town, hero) end
    end
end

-- Every third evening. A hero inside waits while another stands at the gate.
local function evening(e: E.TurnEnded, _: E.TurnEndedResult)
    local player = e.player
    if not player or player.human or game.day % 3 ~= 0 then return end
    for _, town in ipairs(player.towns) do
        local hero = residents(town, town.visitor, town.garrison)[1]
        if hero then serve(town, hero, C.building.extra1) end
    end
end

local function hometown(hero: W.Hero, site: W.Object): W.Town?
    local owner = hero.owner
    if not owner or site.site ~= C.object.town then return nil end
    for _, town in ipairs(owner.towns) do
        if town.visitor == hero or town.garrison == hero then return town end
    end
    return nil
end

local function supply(e: E.Visited, _: E.VisitedResult)
    local hero, site = e.hero, e.object
    local town = if hero and site then hometown(hero, site) else nil
    if hero and town then serve(town, hero, C.building.blacksmith) end
end

local function upgrade(e: E.Visited, _: E.VisitedResult)
    local hero, site = e.hero, e.object
    local town = if hero and site then hometown(hero, site) else nil
    if hero and town then improveAll(town, hero) end
end

return table.freeze({
    monday = monday, counter = counter, factory = factory, inspect = inspect, evening = evening, supply = supply,
    morning = morning, upgrade = upgrade,
})
