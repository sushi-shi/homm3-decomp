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

-- 1 for whoever walks and strikes, 2 for shooters, 3 for flyers, 4 for the living.
local function eligible(creature: W.Creature, kind: number): boolean
    if kind == 1 then return not creature.ranged and not creature:is(C.trait.flyingArmy) end
    if kind == 2 then return creature.ranged end
    if kind == 3 then return creature:is(C.trait.flyingArmy) end
    if kind == 4 then return creature.living end
    return true
end

-- The stack with the most or the least of something: 0 its level, 1 the
-- strength of one creature, 2 the number, 3 the strength of all, 4 the training.
-- The earliest among equals.
local function select(hero: W.Hero, kind: number, by: number, least: boolean, training: (W.Troop) -> number): W.Troop?
    local chosen: W.Troop? = nil
    local best = 0
    for _, troop in ipairs(hero.army.troops) do
        local creature = W.game:creature(troop.creature)
        if not creature or not eligible(creature, kind) then continue end
        local value = if by == 0 then creature.tier elseif by == 1 then creature.fightValue
            elseif by == 2 then troop.count elseif by == 3 then strength(troop) else training(troop)
        if not chosen or (if least then value < best else value > best) then chosen, best = troop, value end
    end
    return chosen
end

-- A free place for new troops, or that of a stack with less than a third of
-- their strength. False if there is none.
local function house(hero: W.Hero, unit: number, count: number, force: number): boolean
    local used: {[number]: boolean} = {}
    for _, troop in ipairs(hero.army.troops) do used[troop.slot] = true end
    for slot = 1, 7 do
        if not used[slot] then return hero.army:set(slot, unit, count) end
    end
    local weakest = select(hero, 0, 3, true, function(_: W.Troop) return 0 end)
    if not weakest or strength(weakest) >= force // 3 then return false end
    local slot = weakest.slot
    hero.army:set(slot, 0, 0)
    return hero.army:set(slot, unit, count)
end

return table.freeze({strength = strength, power = power, select = select, house = house})
