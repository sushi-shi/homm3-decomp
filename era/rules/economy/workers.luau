--!strict
-- Troops whom a hero retires in the field work for the kingdom from then on.
-- Unlike the workers of a town they never change hands.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").workforce

local wages = State.player("workforce.pension")
local limit = 1000000

local function atHome(hero: W.Hero, owner: W.Player): boolean
    for _, town in ipairs(owner.towns) do
        if town.visitor == hero or town.garrison == hero
            or (town.x == hero.x and town.y == hero.y and town.z == hero.z) then return true end
    end
    return false
end

type Group = {read creature: C.Creature, read count: number, read pay: number}

-- All troops of a kind retire together. Those with a banner cannot, and
-- somebody has to stay.
local function groups(hero: W.Hero, owner: W.Player): {Group}
    local found: {Group} = {}
    if atHome(hero, owner) then return found end
    local army, now = hero.army, wages:get(owner)
    local troops, kinds: {C.Creature} = army.troops, {}
    for _, troop in ipairs(troops) do
        if not table.find(kinds, troop.creature) then table.insert(kinds, troop.creature) end
    end
    table.sort(kinds)
    for _, id in ipairs(kinds) do
        local creature = W.game:creature(id)
        if not creature or not creature.ordinary then continue end
        local stacks, free = 0, true
        for _, troop in ipairs(troops) do
            if troop.creature ~= id then continue end
            stacks += 1
            if not troop.free then free = false end
        end
        if not free or stacks == #troops then continue end
        local count = army:count(id)
        local pay = count * (if id == C.creature.peasant then 5 else 1)
        if now + pay <= limit then table.insert(found, {creature = id, count = count, pay = pay}) end
    end
    return found
end

local function troopName(group: Group): string
    return G.name(if group.count == 1 then "unit" else "units", group.creature)
end

local function announce(e: E.HeroServices, r: E.HeroServicesResult)
    local hero = assert(e.hero)
    local owner = hero.owner
    if owner and #groups(hero, owner) > 0 then r.title = words.retire() end
end

local function retire(e: E.ServiceChosen, _: E.ServiceChosenResult)
    local hero, ui = assert(e.hero), W.ui
    local owner = hero.owner
    if not owner then return end
    local found, rows: {string} = groups(hero, owner), {}
    if #found == 0 then return end
    for i, group in ipairs(found) do
        rows[i] = words.retirement({count = group.count, troops = troopName(group)})
    end
    local now = wages:get(owner)
    local choice = ui:pick(words.pensions({hero = hero.name, wages = now}), rows)
    if not choice then return end
    local group = found[choice]
    if not ui:ask(words.confirmPension({
        hero = hero.name, wages = now, count = group.count, troops = troopName(group), raised = now + group.pay,
    })) then return end
    for _, troop in ipairs(hero.army.troops) do
        if troop.creature == group.creature then troop.count = 0 end
    end
    wages:set(owner, now + group.pay)
    ui:refresh()
end

local function payday(e: E.TurnStarted, _: E.TurnStartedResult)
    local owner = e.player
    local pay = if owner then wages:get(owner) else 0
    if owner and pay > 0 then owner:give(C.resource.gold, pay) end
end

return table.freeze({announce = announce, retire = retire, payday = payday})
