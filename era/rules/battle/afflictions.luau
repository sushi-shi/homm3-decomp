--!strict
-- What a blow can bring over a stack. Ask whether it is open to that before
-- any die is cast, so that nothing is drawn against the immune.
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local spell, trait = C.spell, C.trait

export type Affliction = {read spell: C.Spell, read rounds: C.Amount, read living: boolean, read mind: boolean}
local paralysis: Affliction = {spell = spell.paralyze, rounds = 2, living = false, mind = false}
local petrification: Affliction = {spell = spell.stoneGaze, rounds = 2, living = false, mind = false}
local poison: Affliction = {spell = spell.poison, rounds = 4, living = true, mind = false}
local madness: Affliction = {spell = spell.berserk, rounds = 2, living = false, mind = true}

local function open(stack: W.Stack, one: Affliction): boolean
    return stack.alive and not stack:is(trait.siegeWeapon) and not (one.living and not stack:is(trait.alive))
        and not (one.mind and stack:is(trait.immuneToMindSpells)) and stack:accepts(one.spell, Combat.enemy(stack.control))
end

local function lay(stack: W.Stack, one: Affliction)
    stack:affect(one.spell, one.rounds, C.mastery.basic)
end

-- A stunned stack loses the rest of its round: its turn and its answers.
local function conscious(stack: W.Stack): boolean
    return stack.alive and not stack:is(trait.siegeWeapon) and (not stack:is(trait.done) or stack.replies > 0)
end

local function stun(stack: W.Stack)
    stack:mark(trait.done, true)
    stack:mark(trait.morale, false)
    stack:mark(trait.waiting, false)
    stack.replies = 0
end

return table.freeze({
    paralysis = paralysis, petrification = petrification, poison = poison, madness = madness,
    open = open, lay = lay, conscious = conscious, stun = stun,
})
