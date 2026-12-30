--!strict
-- Resistance turns some upgraded stacks of a wandering band into their
-- basic creatures for one battle.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")

local gold = C.resource.gold

-- By place in the band: the number of the upgraded creature and one, or
-- `C.saved.none`.
local stripped: {State.Saved<W.Hero>} = {}
for place = 1, 7 do stripped[place] = State.hero("disarm.place." .. tostring(place)) end

-- The basic form of an upgrade, if it is cheaper. When several creatures
-- have the same upgrade, the first one counts.
local function basics(): {[C.Creature]: W.Creature}
    local found: {[C.Creature]: W.Creature} = {}
    for id = C.creature.first, C.creature.dracolich do
        local base = W.game:creature(id)
        local up = base and base.upgrade
        if base and up and up.id ~= id and not found[up.id] and (up:cost(gold) or 0) > (base:cost(gold) or 0) then
            found[up.id] = base
        end
    end
    return found
end

type Downgrade = {troop: W.Troop, base: C.Creature, high: number, low: number}

local function strip(e: E.HeroFights, _: E.HeroFightsResult)
    local hero, band = e.hero, e.object
    if not band or band.kind ~= C.object.monster then return end
    for _, field in ipairs(stripped) do field:set(hero, C.saved.none) end
    local rank = hero:skill(C.skill.magicResistance)
    if rank < C.mastery.basic then return end
    local basic = basics()
    local order: {Downgrade} = {}
    for _, troop in ipairs(e.foe.troops) do
        local base, unit = basic[troop.creature], W.game:creature(troop.creature)
        if not base or not unit then continue end
        -- Compare the entire lost gold value even for very large armies.
        local high, low = N.divideProduct(troop.count, (unit:cost(gold) or 0) - (base:cost(gold) or 0), 65536, 0)
        table.insert(order, {troop = troop, base = base.id, high = high, low = low})
    end
    if #order == 0 then return end
    -- The cheapest upgrades go first. The order of the band settles ties.
    table.sort(order, function(a: Downgrade, b: Downgrade): boolean
        if a.high ~= b.high then return a.high < b.high end
        if a.low ~= b.low then return a.low < b.low end
        return a.troop.slot < b.troop.slot
    end)
    for i = 1, G.measure("limit", 0, {rank = rank, high = #order}) do
        local troop = order[i].troop
        local original = troop.creature
        if troop:become(order[i].base) then stripped[troop.slot]:set(hero, original + 1) end
    end
end

local function reveal(e: E.BattleStarted, _: E.BattleStartedResult)
    local battle = e.battle
    local hero = battle:hero(C.side.attacker)
    if not hero or battle.quick then return end
    local reduced: {number} = {}
    for _, stack in ipairs(battle:stacks(C.side.defender)) do
        if stack.alive and stack.slot > C.row.none and stripped[stack.slot]:get(hero) > C.saved.none then
            table.insert(reduced, stack.id)
        end
    end
    if #reduced == 0 then return end
    W.ui:sound("Resurect.wav")
    battle:show(C.effect.landMineExplosion, reduced)
    local defender = battle:hero(C.side.defender)
    W.ui:log(if defender
        then T.disarm.enemyArmy({defender = defender.name, hero = hero.name})
        else T.disarm.wanderingMonsters({hero = hero.name}))
end

-- The survivors get their training back before the map counts them.
local function restore(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    for _, troop in ipairs(e.foe.troops) do
        local original = stripped[troop.slot]:get(hero) - 1
        local unit = W.game:creature(troop.creature)
        local up = unit and unit.upgrade
        if original >= C.creature.first and up and up.id == original then troop:become(original) end
    end
    for _, field in ipairs(stripped) do
        if field:get(hero) > C.saved.none then field:set(hero, C.saved.none) end
    end
end

return table.freeze({strip = strip, reveal = reveal, restore = restore})
