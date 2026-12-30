--!strict
-- What a blow can bring over a stack. Ask whether it is open to that before
-- any die is cast, so that nothing is drawn against the immune.
local C = require("../api/catalog")
local W = require("../api/world")
local Contact = require("./contact")
local spell, trait = C.spell, C.trait

export type Affliction = {read spell: number, read rounds: number, read living: boolean, read mind: boolean}
local paralysis: Affliction = {spell = spell.paralyze, rounds = 2, living = false, mind = false}
local petrification: Affliction = {spell = spell.stoneGaze, rounds = 2, living = false, mind = false}
local poison: Affliction = {spell = spell.poison, rounds = 4, living = true, mind = false}
local madness: Affliction = {spell = spell.berserk, rounds = 2, living = false, mind = true}

local function open(stack: W.Stack, one: Affliction): boolean
    return stack.alive and not stack:is(trait.machine) and not (one.living and not stack:is(trait.living))
        and not (one.mind and stack:is(trait.mindImmune)) and stack:accepts(one.spell, 1 - stack.control)
end

local function lay(stack: W.Stack, one: Affliction)
    stack:affect(one.spell, one.rounds, 1)
end

-- A stunned stack loses the rest of its round: its turn and its answers.
local function conscious(stack: W.Stack): boolean
    return stack.alive and not stack:is(trait.machine) and (not stack:is(trait.done) or stack.replies > 0)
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
