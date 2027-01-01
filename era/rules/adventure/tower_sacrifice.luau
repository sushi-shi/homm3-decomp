--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").emerald_tower
local Lines = require("../battle/rank_lines")
local Ranks = require("../battle/stack_ranks")

local creature, resource, trait = C.creature, C.resource, C.trait
local mithril = resource.mithril
local largest = 2147483647

-- The numbers of `Creature.improve`.
local attack, defense, minDamage, maxDamage = C.boost.attack, C.boost.defense, C.boost.minDamage, C.boost.maxDamage
local health, speed, growth = C.boost.health, C.boost.speed, C.boost.growth
local shots, casts, worth = C.boost.shots, C.boost.casts, C.boost.worth

type Option = "attack" | "defense" | "damage" | "health" | "speed" | "growth" | "shots" | "charges" | "ability"
local options: {Option} = {"attack", "defense", "damage", "health", "speed", "growth", "shots", "charges", "ability"}
-- What the wizard asks for besides seven gems.
local fees: {[Option]: {id: C.Resource, amount: number}} = {
    attack = {id = resource.sulfur, amount = 15}, defense = {id = resource.ore, amount = 30},
    damage = {id = resource.gems, amount = 25}, health = {id = resource.crystal, amount = 25},
    speed = {id = resource.mercury, amount = 20}, growth = {id = resource.wood, amount = 75},
    shots = {id = resource.gold, amount = 1000}, charges = {id = mithril, amount = 0},
    ability = {id = mithril, amount = 0},
}

type Ability = {read name: string, read trait: C.Trait, read price: number, read major: boolean}
local abilities: {Ability} = {
    {name = "Flight", trait = trait.flyingArmy, price = 15, major = true},
    {name = "Breath attack", trait = trait.hasExtendedAttack, price = 15, major = true},
    {name = "Undeath", trait = trait.undead, price = 10, major = false},
    {name = "Life", trait = trait.alive, price = 10, major = false},
    {name = "No morale", trait = trait.noMorale, price = 5, major = false},
    {name = "Two attacks", trait = trait.twoAttacks, price = 25, major = true},
    {name = "Attack all adjacent enemies", trait = trait.multiHeaded, price = 30, major = true},
    {name = "No enemy retaliation", trait = trait.freeAttack, price = 20, major = true},
    {name = "Immune to mind spells", trait = trait.immuneToMindSpells, price = 10, major = false},
    {name = "Immune to fire spells", trait = trait.immuneToFireSpells, price = 10, major = false},
    {name = "No melee penalty", trait = trait.noMeleePenalty, price = 10, major = false},
}
-- Their places in this list, which the saved game keeps.
export type Lesson = number
local lesson = table.freeze({
    none = 0, flight = 1, breath = 2, undeath = 3, life = 4, noMorale = 5, twoAttacks = 6, attackAll = 7,
    noRetaliation = 8, mindImmunity = 9, fireImmunity = 10, noMeleePenalty = 11,
})

-- Four titles per improvement, followed by four per special ability.
local titles = {
    "Fierce", "Mighty", "Savage", "Ruthless", "Armored", "Iron", "Steel", "Unyielding",
    "Vicious", "Lethal", "Brutal", "Merciless", "Stalwart", "Tough", "Hardy", "Enduring",
    "Swift", "Fleet", "Hasty", "Quick", "Abundant", "Legion", "Numerous", "Swarming",
    "Keen", "Watchful", "Vigilant", "Eagle-eyed", "Mystic", "Arcane", "Enchanted", "Runic",
    "Winged", "Soaring", "Airborne", "Skyborn", "Scorching", "Blazing", "Fiery", "Smoldering",
    "Undead", "Risen", "Haunted", "Deathless", "Reborn", "Radiant", "Revived", "Restored",
    "Fearless", "Stoic", "Resolute", "Steadfast", "Relentless", "Furious", "Raging", "Reckless",
    "Whirling", "Ravaging", "Rampaging", "Sweeping", "Elusive", "Cunning", "Agile", "Nimble",
    "Lucid", "Warded", "Focused", "Adamant", "Ashen", "Fireproof", "Flameborn", "Ember",
    "Veteran", "Seasoned", "Trained", "Elite",
}

-- The day a tower was last used.
local used = State.object("emerald_tower.day")
-- For every species: how often the wizard has improved it, its title, and
-- the abilities in the order in which they were bought.
local times = State.creature("emerald_tower.times")
local title = State.creature("emerald_tower.title")
local bought: {State.Saved<W.Creature, Lesson>} = {}
for i = 1, #abilities do bought[i] = State.creature("emerald_tower.ability" .. tostring(i)) end
-- A later lesson adds as much as the first one did, although the species
-- has grown since.
local steps = {
    damage = State.creature("emerald_tower.damage"), health = State.creature("emerald_tower.health"),
    speed = State.creature("emerald_tower.speed"), growth = State.creature("emerald_tower.growth"),
    bars = State.creature("emerald_tower.bars"),
}
type Steps = {read damage: number, read health: number, read speed: number, read growth: number, read bars: number}

local function lessons(kind: W.Creature): {Lesson}
    local list: {Lesson} = {}
    for _, field in ipairs(bought) do
        local id = field:get(kind)
        if id == 0 then break end
        table.insert(list, id)
    end
    return list
end

-- The title before the name of the species and its new abilities below its
-- description.
local function label(kind: W.Creature)
    local note = ""
    for _, id in ipairs(lessons(kind)) do
        if note == "" then note = "\n\n{" .. words.name() .. "}\n" end
        note ..= (if id == lesson.twoAttacks and kind.ranged then words.shootTwice() else abilities[id].name) .. ". "
    end
    kind:entitle(titles[title:get(kind)] or "", note)
end

local function ready(_: E.Ready, _: E.ReadyResult)
    for id = 0, creature.sacredPhoenix do
        local kind = W.game:creature(id)
        if kind and times:get(kind) > 0 then label(kind) end
    end
end

local function teleports(id: C.Creature): boolean
    return C.creatures.devil(id)
end

-- A stack that teleports cannot use wings, whoever gave them.
local function ground(e: E.StackTurn, _: E.StackTurnResult)
    if teleports(e.stack.creature) and e.stack:is(trait.flyingArmy) then e.stack:mark(trait.flyingArmy, false) end
end

local function canLearn(kind: W.Creature, id: Lesson): boolean
    local known = lessons(kind)
    if kind:is(abilities[id].trait) or table.find(known, id) then return false end
    if id == lesson.flight then return not teleports(kind.id) end
    if id == lesson.breath then return not kind:is(trait.multiHeaded) end
    if id == lesson.undeath or id == lesson.life then
        return not table.find(known, lesson.undeath) and not table.find(known, lesson.life)
    end
    if id == lesson.attackAll then
        return not kind:is(trait.hasExtendedAttack) and not C.creatures.drainsLife(kind.id)
    end
    return id ~= lesson.noMeleePenalty or kind.ranged
end

local function measure(kind: W.Creature): Steps
    if times:get(kind) > 0 then
        return {damage = steps.damage:get(kind), health = steps.health:get(kind), speed = steps.speed:get(kind),
            growth = steps.growth:get(kind), bars = steps.bars:get(kind)}
    end
    local bars = 0
    if kind.casts > 0 and kind.casts <= 12 then
        local cap = math.clamp(kind.tier - 3, 1, 4) * 5
        bars = math.clamp(cap + 1 - kind.casts, math.max(2, cap - 5), cap)
    end
    return {damage = math.max(1, kind.maxDamage // 5), health = math.max(1, kind.health // 5),
        speed = math.max(1, kind.speed // 4), growth = math.max(1, kind.growth // 2), bars = bars}
end

local function offer(kind: W.Creature, step: Steps, option: Option): string?
    if option == "attack" then return words.attack()
    elseif option == "defense" then return words.defense()
    elseif option == "damage" then return words.damage({bonus = step.damage})
    elseif option == "health" then return words.health({bonus = step.health})
    elseif option == "speed" then return words.speed({bonus = step.speed})
    elseif option == "growth" then
        return if kind.id ~= creature.ghost then words.growth({bonus = step.growth}) else nil
    elseif option == "shots" then
        local shoots = (Ranks.lasting() and Lines.has(Lines.of(kind.id), "f", string.byte("S")))
            or (kind.shots > 0 and kind.id ~= creature.centaur and kind.id ~= creature.centaurCaptain)
        return if kind.shots < 24 and shoots then words.ammunition() else nil
    elseif not G.enabled("mithril") then return nil
    elseif option == "charges" then return if step.bars ~= 0 then words.charge() else nil end
    for id = 1, #abilities do
        if canLearn(kind, id) then return words.teach() end
    end
    return nil
end

local function sacrifice(kind: W.Creature): number
    return G.measure("cost", kind.growth, {low = 1, high = 1000000})
end

-- How many of a species can be given up. Stacks with banners stay, and so
-- does at least one creature of the army.
local function supply(hero: W.Hero, kind: W.Creature): number
    if kind.favored or times:get(kind) > 32767 or kind.growth < 0 or kind.growth > 1073741823
        or C.creatures.emissary(kind.id) then return 0 end
    local count, total = 0, 0
    for _, troop in ipairs(hero.army.troops) do
        total += troop.count
        if troop.creature == kind.id and troop.free then count += troop.count end
    end
    local cost = sacrifice(kind)
    return if count >= cost and total > cost then count else 0
end

local function bill(kind: W.Creature, step: Steps, option: Option, id: Lesson): {number}
    local price: {number} = {}
    for one = 0, mithril do
        local again = if one == resource.wood or one == resource.ore then 20 elseif C.resources.material(one) then 10 else 0
        local previous = times:get(kind)
        price[one + 1] = if previous == 0 or again == 0 then 0 else
            G.measure("cost", previous * again, {of = "emerald_surcharge", creature = kind.id,
                quantity = previous, resource = one, high = 1000000})
    end
    price[resource.gems + 1] += 7
    local fee = fees[option]
    price[fee.id + 1] += if option == "charges" then step.bars elseif option == "ability" then abilities[id].price
        else fee.amount
    return price
end

-- False if nothing came of it. "id" is the ability to teach.
local function buy(
    hero: W.Hero, tower: W.Object, owner: W.Player, kind: W.Creature, option: Option, id: Lesson
): boolean
    local ui = W.ui
    local step = measure(kind)
    local benefit = if option == "ability" and id > 0 then abilities[id].name else offer(kind, step, option)
    if not benefit or (option == "ability" and id == 0) then return false end
    local price = bill(kind, step, option, id)
    local parts: {string} = {}
    for one, amount in ipairs(price) do
        if amount > owner:resource(one - 1) then
            ui:message(words.unaffordable())
            return false
        end
        if amount > 0 then table.insert(parts, "-" .. amount .. " " .. W.game:resourceName(one - 1)) end
    end
    local toll = sacrifice(kind)
    if owner.human then
        local text = words.sacrifice({benefit = benefit, count = toll, species = kind.plural,
            troops = if toll == 1 then kind.name else kind.plural})
        if not ui:ask(text .. "\n" .. table.concat(parts, ", ") .. "\n\n" .. words.continue()) then return false end
    end

    for one, amount in ipairs(price) do owner:take(one - 1, amount) end
    for _, troop in ipairs(hero.army.troops) do
        if troop.creature ~= kind.id or not troop.free or toll == 0 then continue end
        local part = math.min(toll, troop.count)
        toll -= part
        troop.count -= part
    end
    local value = 0
    if option ~= "growth" and option ~= "shots" then
        value = math.min(largest - 1 - kind.worth, kind.worth // (if id > 0 and abilities[id].major then 10 else 20))
    end
    if option == "attack" then kind:improve(attack, 5)
    elseif option == "defense" then kind:improve(defense, 5)
    elseif option == "damage" then
        kind:improve(minDamage, step.damage)
        kind:improve(maxDamage, step.damage)
    elseif option == "health" then kind:improve(health, step.health)
    elseif option == "speed" then kind:improve(speed, step.speed)
    elseif option == "growth" then kind:improve(growth, step.growth)
    elseif option == "shots" then kind:improve(shots, 24 - kind.shots)
    elseif option == "charges" then kind:improve(casts, 1)
    else
        bought[#lessons(kind) + 1]:set(kind, id)
        kind:grant(abilities[id].trait, true)
        if id == lesson.undeath then
            kind:grant(trait.noMorale, true)
            kind:grant(trait.alive, false)
        elseif id == lesson.life then
            kind:grant(trait.undead, false)
            kind:grant(trait.noMorale, false)
        end
    end
    kind:improve(worth, value)
    local category = if option == "ability" then id + 7 else (table.find(options, option) or 1) - 1
    title:set(kind, category * 4 + 1 + (times:get(kind) + kind.id + hero.id) % 4)
    steps.damage:set(kind, step.damage)
    steps.health:set(kind, step.health)
    steps.speed:set(kind, step.speed)
    steps.growth:set(kind, step.growth)
    steps.bars:set(kind, step.bars)
    times:set(kind, times:get(kind) + 1)
    used:set(tower, W.game.day)
    label(kind)
    ui:refresh()
    return true
end

-- The species of the army that can be improved, from left to right.
local function species(hero: W.Hero): {W.Creature}
    local list: {W.Creature} = {}
    local seen: {[number]: boolean} = {}
    for _, troop in ipairs(hero.army.troops) do
        local kind = W.game:creature(troop.creature)
        if not kind or seen[kind.id] then continue end
        seen[kind.id] = true
        if supply(hero, kind) > 0 then table.insert(list, kind) end
    end
    return list
end

local function consult(hero: W.Hero, tower: W.Object, owner: W.Player, kinds: {W.Creature})
    local ui = W.ui
    local rows: {string} = {}
    for _, kind in ipairs(kinds) do table.insert(rows, words.cost({count = sacrifice(kind), species = kind.plural})) end
    local row = ui:pick(words.chooseSpecies(), rows)
    if not row then return end
    local kind = kinds[row]
    local step = measure(kind)
    local open: {Option} = {}
    rows = {}
    for _, option in ipairs(options) do
        local text = offer(kind, step, option)
        if text then
            table.insert(open, option)
            table.insert(rows, text)
        end
    end
    row = ui:pick(words.chooseImprovement({species = kind.plural}), rows)
    if not row then return end
    local option = open[row]
    if option ~= "ability" then
        buy(hero, tower, owner, kind, option, lesson.none)
        return
    end
    local teachable: {Lesson} = {}
    rows = {}
    for id, one in ipairs(abilities) do
        if canLearn(kind, id) then
            table.insert(teachable, id)
            table.insert(rows, words.price({ability = one.name, cost = one.price}))
        end
    end
    row = ui:pick(words.chooseAbility(), rows)
    if row then buy(hero, tower, owner, kind, "ability", teachable[row]) end
end

local function spent(_: W.Hero, tower: W.Object): string?
    local last = used:get(tower)
    if last <= 0 then return nil end
    local period = G.measure("duration", 28, {low = 1, high = 365})
    local day = W.game.day - 1
    if (last - 1) // period ~= day // period then return nil end
    if period == 28 then return words.unavailable() end
    local remaining = period - day % period
    return if remaining == 1 then words.tomorrow() else words.returnsIn({days = remaining})
end

local function visit(hero: W.Hero, tower: W.Object, owner: W.Player): boolean
    local reason = spent(hero, tower)
    if reason then return Site.refuse(reason) end
    local kinds = species(hero)
    if owner.human then
        if #kinds == 0 then
            W.ui:message(words.noTroops())
        else
            consult(hero, tower, owner, kinds)
        end
        return true
    end
    local best: W.Creature? = nil
    local value = 0
    for _, kind in ipairs(kinds) do
        local sum = supply(hero, kind) * kind.worth
        if sum > value then best, value = kind, sum end
    end
    return best ~= nil and buy(hero, tower, owner, best, options[1 + (hero.id + W.game.day) % 5], lesson.none)
end

local site = Site.define("emerald_tower", {{
    subtype = C.landmark.sacrifice, name = words.name, hint = words.hint, spent = spent, visit = visit,
    worth = function(_: W.Hero, _: W.Object): number return 1400 end,
}})
return table.freeze({look = site.look, weigh = site.weigh, visit = site.visit, ready = ready, ground = ground})
