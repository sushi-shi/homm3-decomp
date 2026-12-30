--!strict
-- What single creatures of WoG do in a battle by their nature: spells that
-- come with a blow, the souls of a Ghost, the ice of a Santa Gremlin and the
-- rage of a Werewolf. Chances that the engine rolls itself, such as the life
-- that a Blood Dragon drains, are definitions in creature_talents.json.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local State = require("../api/state")
local game, ui, unit, spell, trait, effect = W.game, W.ui, C.creature, C.spell, C.trait, C.effect

local emissaries = {unit.emissaryOfWar, unit.emissaryOfPeace, unit.emissaryOfMana, unit.emissaryOfLore}

-- ------------------------------------------------- what comes with a blow

-- Half of the blows of these carry a spell. Who is blinded or turned to stone
-- does not strike back.
type Touch = {read spell: number, read living: boolean, read silence: boolean}
local touches: {[number]: Touch} = {
    [unit.bloodDragon] = {spell = spell.age, living = true, silence = false},
    [unit.diamondDragon] = {spell = spell.blind, living = false, silence = true},
    [unit.hellBaron] = {spell = spell.stoneGaze, living = false, silence = true},
}
local function touch(source: W.Stack, target: W.Stack): boolean
    local gift = touches[source.creature]
    if not gift or (gift.living and not target:is(trait.alive)) or G.roll(1, 40) > 20 then return false end
    return source:cast(gift.spell, target.hex, C.mastery.none, 3) and gift.silence
end

-- The health that a blow takes closes the wound of a Ghost first. Then new
-- Ghosts rise, no more than there were dead, and stay for good.
local drainOne, drainMany, riseOne, riseMany = C.phrase.lifeDrainOneFormat, C.phrase.lifeDrainManyFormat, C.phrase.lifeDrainRaiseOneSuffix, C.phrase.lifeDrainRaiseManySuffixFormat
local function devour(ghost: W.Stack, target: W.Stack, killed: number, lost: number)
    local kind, health = game:creature(ghost.creature), ghost.health
    if lost > 0 and kind and not target:is(trait.clone) and not target:is(trait.catapult)
        and target.creature ~= unit.ghost and not table.find(emissaries, target.creature) then
        local gained = math.min(lost, killed * health + ghost.wound)
        local rest = ghost.wound - gained
        local souls = if rest < 0 then 1 + (-rest - 1) // health else 0
        local before = ghost.count
        if souls > 0 then
            ghost.initial = math.max(ghost.initial, before + souls)
            ghost.count = before + souls
        end
        ghost.wound = rest + souls * health
        if gained > 0 then
            local prey = game:creature(target.creature)
            local victim = if not prey then target.name elseif target.count + killed == 1 then prey.name else prey.plural
            local text = game:phrase(if before == 1 then drainOne else drainMany,
                {if before == 1 then kind.name else kind.plural, tostring(gained), victim}) or ""
            if souls == 1 then
                text ..= game:phrase(riseOne, {}) or ""
            elseif souls > 1 then
                text ..= game:phrase(riseMany, {tostring(souls)}) or ""
            end
            ui:log(text)
            ui:sound("DrainLif.wav")
            ghost:show(effect.ghost)
        end
    end
    ghost.initial = ghost.count
end

-- True if the target cannot strike back at this blow.
local function struck(e: E.Attacked): boolean
    if e.ranged or not e.source.alive then return false end
    if e.source.creature == unit.ghost then devour(e.source, e.target, e.killed, e.lost) end
    return e.target.alive and touch(e.source, e.target)
end

-- A Commander who shoots strikes twice in melee as well. The game lets only
-- others do that.
local function again(e: E.StackNumber, r: E.StackNumberResult)
    local stack = e.stack
    if stack.creature >= unit.paladinA and stack.creature <= unit.astralSpiritD
        and stack:is(trait.shootingArmy) and stack:is(trait.twoAttacks) then r.value += 1 end
end

-- ------------------------------------------------------- a Santa Gremlin

-- Half of the Gremlins count for the power of the bolt. The odd one out may
-- help.
local function freeze(e: E.StackTurn, _: E.StackTurnResult)
    local stack = e.stack
    if stack.creature ~= unit.santaGremlin or stack.spell ~= spell.iceRay then return end
    local low, high = (stack.count - 1) // 2, stack.count // 2
    stack.spellPower = if low == high then low else G.roll(low, high)
end

-- Called whenever a stack is formed or has taken another shape.
local function arm(stack: W.Stack)
    if stack.creature == unit.santaGremlin then
        stack.spell = spell.iceRay
        stack.spellRank = C.mastery.none
        stack.spellPower = stack.count // 2
    elseif stack.spell == spell.iceRay then
        stack.spell = spell.none
    end
end

-- ------------------------------------------------------------ a Werewolf

-- A blow ends the Berserk of any stack. That of a Werewolf goes on, whether a
-- hero or the full moon caused it.
local fury = State.stack("talents.fury")
local function enrage(stack: W.Stack, rounds: number)
    if stack.creature == unit.werewolf then fury:set(stack, rounds) end
end

local function rage(e: E.Ordered, _: E.OrderedResult)
    local stack = e.stack
    if not stack or not fury:on(stack) then return end
    local rounds = fury:get(stack)
    fury:set(stack, 0)
    if stack.alive and stack:effect(spell.berserk) == 0 then stack:affect(spell.berserk, rounds, C.mastery.expert) end
end

return table.freeze({again = again, freeze = freeze, arm = arm, struck = struck, enrage = enrage, rage = rage})
