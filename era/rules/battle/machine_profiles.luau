--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local commander = require("../heroes/commander_traits")

-- Slots match equipment order, which differs from the creature catalogue.
export type Machine = "ballista" | "cart" | "tent" | "catapult"
local slots = table.freeze({ballista = 0, cart = 1, tent = 2, catapult = 3})
local kinds: {[number]: Machine} = {
    [C.creature.ballista] = "ballista", [C.creature.ammoCart] = "cart",
    [C.creature.firstAidTent] = "tent", [C.creature.catapult] = "catapult",
}
local creatures: {[Machine]: number} = {
    ballista = C.creature.ballista, cart = C.creature.ammoCart,
    tent = C.creature.firstAidTent, catapult = C.creature.catapult,
}
local proficiency: {[Machine]: number} = {
    ballista = C.skill.artillery, cart = C.skill.firstAid,
    tent = C.skill.firstAid, catapult = C.skill.ballistics,
}

-- Levels bought beyond the first. They stay with a hero who loses the
-- machine. The shop and the equipment panel use the same names in C++.
local bought: {[Machine]: State.Saved<W.Hero>} = {
    ballista = State.hero("machine_upgrades.ballista"),
    cart = State.hero("machine_upgrades.cart"),
    tent = State.hero("machine_upgrades.tent"),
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

local function rules(_e: E.MachineRules, r: E.MachineRulesResult)
    r.skills[slots.ballista] = C.skill.artillery
    r.skills[slots.cart] = C.skill.firstAid
    r.skills[slots.tent] = C.skill.firstAid
    r.skills[slots.catapult] = C.skill.ballistics
    if G.enabled("machine_upgrades") then
        r.levels = true
        r.dailyLimit = 3
    end
    local field = G.enabled("field_artillery")
    if field then
        r.field = true
        r.landMovement[slots.cart] = 10
        r.extraLimit = 1
    end
    if G.enabled("machine_stock") then
        r.numbers = true
        r.firstDelivery = 1
        r.interval = 7
        r.prices[slots.ballista] = 1500
        r.prices[slots.cart] = 750
        r.prices[slots.tent] = 750
    elseif field then
        local price = G.measure("cost", 0, {of = "field_artillery", high = 1000000})
        for i = 0, #r.prices - 1 do r.prices[i] = price end
    end
end

local function weapons(e: E.Creature, r: E.CreatureResult)
    if e.id == C.creature.ballista then
        r.minDamage = 4
        r.maxDamage = 6
    elseif e.id == C.creature.ammoCart or e.id == C.creature.firstAidTent then
        r.hitPoints = 150
    end
end

local function fieldHint(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "creature" then return end
    if e.id == C.creature.catapult then
        r.text = T.field_artillery.catapult()
    elseif e.id == C.creature.firstAidTent then
        r.text = T.field_artillery.tent()
    elseif e.id == C.creature.ammoCart then
        r.text = T.field_artillery.cart()
    end
end

-- The workshop quote, equipment panel and battle use the same profile.
local function efficiency(rank: number, level: number): number
    return G.measure("power", 100, {of = "machine_upgrades", rank = rank, level = level, low = 100, high = N.maximum // 4})
end

local function health(machine: Machine, level: number, hero: number, rank: number): number
    if machine == "ballista" then return 200 + level * 50 end
    if machine == "cart" then return 90 + level * 10 end
    if machine == "tent" then return 125 + level * 25 end
    if G.enabled("field_artillery") then return 250 end
    return G.measure("health", 450, {of = "machine_upgrades", rank = rank, level = hero, low = 1})
end

local function ammunition(rank: number): number
    return if G.enabled("machine_upgrades") and rank > 0 then bit32.lshift(1, rank) else 24
end

local function strength(machine: Machine, level: number, hero: number, rank: number): string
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

local function note(e: E.MachineNote, r: E.MachineNoteResult)
    if (e.kind == "question" or e.kind == "popup") and not e.equipped then
        local supplied = (e.machine == "tent" and e.commander == commander.class.hierophant)
            or (e.machine == "ballista" and e.commander == commander.class.ogre)
        if not supplied then return end
    end
    local level = if e.machine == "catapult" then e.skill else e.level
    local hint = T.machine_upgrades
    local title = hint.title({level = level, machine = e.title})
    if e.kind == "hint" then
        r.text = title
    elseif e.kind == "question" then
        local ask = if e.disabled then hint.deploy({hero = e.name, machine = e.title})
            else hint.leave({hero = e.name, machine = e.title})
        r.text = title .. "\n\n" .. ask
    else
        local text = if e.kind == "popup" then title .. "\n\n" elseif e.old ~= "" then e.old .. "\n" else ""
        text ..= strength(e.machine, e.level, e.heroLevel, e.skill)
        if e.kind == "stack" and e.machine == "cart" then
            text ..= " " .. hint.manaLimit({mana = math.min(e.mana, e.maximum)})
        end
        r.text = text
    end
end

local function counts(e: E.MachineCount, r: E.MachineCountResult)
    local text = T.machine_stock
    r.text = if e.kind == "kingdom" then text.title({hero = e.name})
        else text.inventory({count = e.count, hero = e.name, machine = e.title})
end

return table.freeze({
    slots = slots,
    kinds = kinds,
    creatures = creatures,
    proficiency = proficiency,
    level = level,
    absent = absent,
    rules = rules,
    weapons = weapons,
    fieldHint = fieldHint,
    efficiency = efficiency,
    health = health,
    ammunition = ammunition,
    strength = strength,
    note = note,
    counts = counts,
})
