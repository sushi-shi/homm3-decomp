--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")

-- Slots match equipment order, which differs from the creature catalogue.
export type Machine = "ballista" | "cart" | "tent" | "catapult"
local kinds: {[C.Creature]: Machine} = {
    [C.creature.ballista] = "ballista", [C.creature.ammoCart] = "cart",
    [C.creature.firstAidTent] = "tent", [C.creature.catapult] = "catapult",
}
local creatures: {[Machine]: C.Creature} = {
    ballista = C.creature.ballista, cart = C.creature.ammoCart,
    tent = C.creature.firstAidTent, catapult = C.creature.catapult,
}
local items: {[Machine]: C.Item} = {
    ballista = C.item.ballista, cart = C.item.ammoCart, tent = C.item.firstAidTent, catapult = C.item.catapult,
}
local proficiency: {[Machine]: C.Skill} = {
    ballista = C.skill.battlefieldBallistics, cart = C.skill.firstAid,
    tent = C.skill.firstAid, catapult = C.skill.siegeBallistics,
}

-- Levels bought beyond the first. They stay with a hero who loses the
-- machine.
local bought: {[Machine]: State.Saved<W.Hero>} = {
    ballista = State.career("machine_upgrades.ballista"),
    cart = State.career("machine_upgrades.cart"),
    tent = State.career("machine_upgrades.tent"),
}
local away: {[Machine]: State.Saved<W.Hero>} = {
    ballista = State.hero("machine_upgrades.ballistaAway"),
    cart = State.hero("machine_upgrades.cartAway"),
    tent = State.hero("machine_upgrades.tentAway"),
    catapult = State.hero("machine_upgrades.catapultAway"),
}

local function level(hero: W.Hero, machine: Machine): number
    local field = bought[machine]
    return if field and G.enabled("machine_upgrades") then 1 + field:get(hero) else 1
end

local function absent(hero: W.Hero, machine: Machine): boolean
    return G.enabled("machine_upgrades") and away[machine]:on(hero)
end

local function raise(hero: W.Hero, machine: Machine)
    bought[machine]:set(hero, bought[machine]:get(hero) + 1)
end

-- Counted machines have prices of their own.
local function prices(_e: E.Configuring, _: E.ConfiguringResult)
    if G.enabled("machine_stock") then return end
    local rules, price = W.game.rules, G.measure("cost", 0, {of = "field_artillery", high = 1000000})
    rules.ballistaPrice = price
    rules.cartPrice = price
    rules.tentPrice = price
end

-- The cart pays back a part of each step on land, before it is paid.
local function haul(e: E.Stepping, _: E.SteppingResult)
    local hero, here = e.hero, e.here
    if hero and here and here.terrain ~= C.terrain.water and hero:machines(C.creature.ammoCart) > 0 then
        hero.movement += 10
    end
end

local function weapons(_: E.Configuring, _r: E.ConfiguringResult)
    local ballista = W.game:machine(C.creature.ballista)
    if ballista then
        ballista.minDamage = 4
        ballista.maxDamage = 6
    end
    for _, id in ipairs({C.creature.ammoCart, C.creature.firstAidTent}) do
        local machine = W.game:machine(id)
        if machine then machine.health = 150 end
    end
end

local function fieldHint(_: E.Configuring, _r: E.ConfiguringResult)
    local text = T.field_artillery
    local catapult = W.game:machine(C.creature.catapult)
    local tent, cart = W.game:machine(C.creature.firstAidTent), W.game:machine(C.creature.ammoCart)
    if catapult then catapult.ability = text.catapult() end
    if tent then tent.ability = text.tent() end
    if cart then cart.ability = text.cart() end
end

-- The workshop quote, equipment panel and battle use the same profile.
local function efficiency(rank: C.Mastery, level: number): number
    return G.measure("power", 100, {of = "machine_upgrades", rank = rank, level = level, low = 100, high = N.maximum // 4})
end

local function health(machine: Machine, level: number, hero: number, rank: C.Mastery): number
    if machine == "ballista" then return 200 + level * 50 end
    if machine == "cart" then return 90 + level * 10 end
    if machine == "tent" then return 125 + level * 25 end
    if G.enabled("field_artillery") then return 250 end
    return G.measure("health", 450, {of = "machine_upgrades", rank = rank, level = hero, low = 1})
end

local function ammunition(rank: C.Mastery): number
    return if G.enabled("machine_upgrades") and rank > 0 then bit32.lshift(1, rank) else 24
end

local function strength(machine: Machine, level: number, hero: number, rank: C.Mastery): string
    local hint = T.machine_upgrades
    if machine == "catapult" and rank == 0 then return hint.siege() end
    local text = hint.durability({health = health(machine, level, hero, rank)}) .. " "
    if machine == "ballista" then
        text ..= hint.damage({percent = efficiency(rank, level)})
        if rank > 0 then text ..= " " .. hint.slow({points = rank}) end
    elseif machine == "cart" then
        text ..= hint.cart({mana = level})
    elseif machine == "tent" then
        text ..= hint.tent({percent = efficiency(rank, level)})
    elseif machine == "catapult" then
        text ..= hint.catapult({shots = ammunition(rank)})
    end
    return text
end

return table.freeze({
    kinds = kinds,
    creatures = creatures,
    items = items,
    proficiency = proficiency,
    level = level,
    absent = absent,
    raise = raise,
    away = away,
    prices = prices,
    haul = haul,
    weapons = weapons,
    fieldHint = fieldHint,
    efficiency = efficiency,
    health = health,
    ammunition = ammunition,
    strength = strength,
})
