--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").mysterious_dwelling
local Origins = require("../heroes/hero_origins")

local gold = C.resource.gold
local largest = 2147483647
local bought = State.hero("mysterious_dwelling.bought")
-- The seven groups offered to a hero: one plus the dwelling, 7 added for
-- its upgrade. The hero finds them again after declining or reloading.
local groups: {State.Saved<W.Hero, C.Saved>} = {}
for i = 1, 7 do groups[i] = State.hero("mysterious_dwelling.group" .. tostring(i)) end

local function home(hero: W.Hero, dwelling: number): W.Creature?
    return W.game.rules:bred(Origins.home(hero), dwelling)
end

local function draw(hero: W.Hero): boolean
    local day = W.game.day
    local level = G.measure("limit", 0, {level = hero.level})
    local age = day // 14
    local best = math.clamp(math.max(level, age), 0, 6)
    local elite = if level < age then (day // 7) % 2 ~= 0 else level % 3 ~= 0
    local chosen: {number} = {}
    for i = 1, 7 do
        local tier = G.roll(0, best)
        local upgraded = (tier < best or elite) and G.roll(0, 1) == 1
        chosen[i] = tier + (if upgraded then 7 else 0)
        if not home(hero, chosen[i]) then return false end
    end
    for i, dwelling in ipairs(chosen) do groups[i]:set(hero, 1 + dwelling) end
    return true
end

-- Every group needs a stack of its kind or a free place.
local function fits(army: W.Army, order: {{unit: W.Creature, count: number}}): boolean
    local present: {[number]: boolean} = {}
    local free = 7
    for _, troop in ipairs(army.troops) do
        present[troop.creature] = true
        free -= 1
    end
    for _, group in ipairs(order) do
        if not present[group.unit.id] then
            present[group.unit.id] = true
            free -= 1
        end
    end
    return free >= 0
end

local function spent(hero: W.Hero, _: W.Object): string?
    return if bought:on(hero) then words.purchased() else nil
end

local function worth(hero: W.Hero, _: W.Object): number
    local owner = hero.owner
    return if owner and owner:resource(gold) > 0 then 1500 else 0
end

local function visit(hero: W.Hero, _: W.Object, owner: W.Player): boolean
    if bought:on(hero) then return Site.refuse(words.alreadyBought()) end
    if groups[1]:get(hero) == 0 and not draw(hero) then return Site.refuse(words.cannotSupply()) end

    local price = 0
    local order: {{unit: W.Creature, count: number}} = {}
    local lines: {string} = {}
    for i = 1, 7 do
        local dwelling = groups[i]:get(hero) - 1
        local unit = if dwelling >= 0 then home(hero, dwelling) else nil
        if not unit then return Site.refuse(words.unavailable()) end
        -- Each upgraded group has one less recruit.
        local count = G.measure("growth", 0, {rank = 1 + dwelling % 7, low = 2, high = largest // 7}) - dwelling // 7
        price += unit:cost(gold) * count
        table.insert(order, {unit = unit, count = count})
        table.insert(lines, words.group({count = count, troops = unit.plural}))
    end
    if price > largest then return Site.refuse(words.tooCostly()) end
    local quote = words.quote({army = table.concat(lines, "\n"), gold = price})
    local army = hero.army
    if not army or not fits(army, order) then return Site.refuse(words.noRoom({quote = quote})) end
    if owner:resource(gold) < price then return Site.refuse(words.shortOfGold({quote = quote})) end
    if owner.human and not W.ui:ask(words.buy({quote = quote})) then return true end
    if not owner:take(gold, price) then return false end
    for _, group in ipairs(order) do army:add(group.unit.id, group.count) end
    bought:mark(hero, true)
    for i = 1, 7 do groups[i]:set(hero, 0) end
    return true
end

return Site.define("mysterious_dwelling", {{
    subtype = C.landmark.dwelling, name = words.name, hint = words.hint,
    spent = spent, worth = worth, visit = visit,
}})
