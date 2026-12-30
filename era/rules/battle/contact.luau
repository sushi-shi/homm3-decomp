--!strict
-- Who meets whom in a blow or a shot, and what their heroes bring along.
local E = require("../api/events")
local C = require("../api/catalog")
local W = require("../api/world")
local trait = C.trait

-- Two enemies. A mirror image has no blood to lose.
local function enemies(e: E.Struck): boolean
    return e.source.alive and e.source.control ~= e.target.control and not e.target:is(trait.clone)
end

-- A blow at the stack that the order named. Neither an answer nor what a
-- breath does to the stack behind counts.
local function byOrder(e: E.Struck): boolean
    return not e.ranged and not e.beside and e.role == "attack" and enemies(e)
end

local function living(stack: W.Stack): boolean
    return stack:is(trait.alive) and not stack:is(trait.undead) and not stack:is(trait.siegeWeapon)
end

-- The leader of a band serves no player and lends the troops nothing.
local function serving(hero: W.Hero?): W.Hero?
    return if hero and hero.owner then hero else nil
end

-- Whether the hero who commands a stack wears an artifact. An assembled one
-- does not count for its parts.
local function gear(stack: W.Stack, artifact: C.Item): boolean
    local hero = serving(stack.hero)
    return hero ~= nil and hero:equipped(artifact) > 0
end

local function rank(hero: W.Hero?, skill: C.Skill): C.Mastery
    local leader = serving(hero)
    return if leader then leader:rank(skill) else 0
end

return table.freeze({enemies = enemies, byOrder = byOrder, living = living, gear = gear, rank = rank})
