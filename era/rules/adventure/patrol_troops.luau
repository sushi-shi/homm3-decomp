--!strict
local C = require("../api/catalog")
local W = require("../api/world")

local function strength(troop: W.Troop): number
    local creature = W.game:creature(troop.creature)
    return if creature then troop.count * math.max(0, creature.fightValue) else 0
end

local function power(hero: W.Hero): number
    local total = 0
    for _, troop in ipairs(hero.army.troops) do total = math.min(9007199254740992, total + strength(troop)) end
    return total
end

-- The troops that somebody looks for in an army.
export type Group = number
local group = table.freeze({all = 0, walking = 1, shooting = 2, flying = 3, living = 4})
-- By what the stacks are compared: the level, the fight value of one creature or
-- of all of them, their number or their training.
export type Order = number
local order = table.freeze({level = 0, value = 1, number = 2, strength = 3, training = 4})

local function eligible(creature: W.Creature, kind: Group): boolean
    if kind == group.walking then return not creature.ranged and not creature:is(C.trait.flyingArmy) end
    if kind == group.shooting then return creature.ranged end
    if kind == group.flying then return creature:is(C.trait.flyingArmy) end
    if kind == group.living then return creature.living end
    return true
end

-- The stack with the most or the least of something, the earliest among equals.
local function select(hero: W.Hero, kind: Group, by: Order, least: boolean, training: (W.Troop) -> number): W.Troop?
    local chosen: W.Troop? = nil
    local best = 0
    for _, troop in ipairs(hero.army.troops) do
        local creature = W.game:creature(troop.creature)
        if not creature or not eligible(creature, kind) then continue end
        local value = if by == order.level then creature.tier elseif by == order.value then creature.fightValue
            elseif by == order.number then troop.count
            elseif by == order.strength then strength(troop) else training(troop)
        if not chosen or (if least then value < best else value > best) then chosen, best = troop, value end
    end
    return chosen
end

-- A free place for new troops, or that of a stack with less than a third of
-- their strength. False if there is none.
local function house(hero: W.Hero, unit: C.Creature, count: number, force: number): boolean
    local used: {[number]: boolean} = {}
    for _, troop in ipairs(hero.army.troops) do used[troop.slot] = true end
    for slot = 1, 7 do
        if not used[slot] then return hero.army:set(slot, unit, count) end
    end
    local weakest = select(hero, group.all, order.strength, true, function(_: W.Troop) return 0 end)
    if not weakest or strength(weakest) >= force // 3 then return false end
    local slot = weakest.slot
    hero.army:set(slot, 0, 0)
    return hero.army:set(slot, unit, count)
end

return table.freeze({group = group, order = order, strength = strength, power = power, select = select, house = house})
