--!strict
local G = require("../api/game")
local E = require("../api/events")
local W = require("../api/world")
local C = require("../api/catalog")
local text = require("../api/text")

local function has(unit: number, tag: string): boolean
    return G.trait(unit, tag) ~= 0
end

-- An answer before the blow or to a shot spends an ordinary retaliation.
local function answer(e: E.StackNumber, r: E.StackNumberResult)
    local stack, other = e.stack, e.other
    if not other then return end
    local free = other:is(C.trait.freeAttack)
    if e.ranged then
        if has(stack.creature, "returnShot") and (not free or stack.hero) then r.value = 1 end
    elseif has(stack.creature, "firstStrike") and not has(other.creature, "firstStrike")
        and not free and not other:is(C.trait.machine) then
        r.value = 2
    end
end

-- Only damage can be dodged. Slow or Curse still work on such a stack.
local function sidestep(e: E.Damaging, r: E.DamagingResult)
    if r.amount <= 0 or not has(e.target.creature, "avoidArea") then return end
    r.amount = 0
    W.ui:log(if e.magic then text.elusive_halflings.dodgeSpell() else text.elusive_halflings.dodgeBlow())
    if e.magic then e.target:show(C.effect.partialBlock) end
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "creature" then return end
    if e.id == C.creature.ballista and G.enabled("quiet_shots") then r.text ..= " " .. text.quiet_shots.hint() end
    if has(e.id, "firstStrike") then r.text ..= " " .. text.first_strike.hint() end
    if has(e.id, "returnShot") then r.text ..= " " .. text.return_fire.hint() end
    if has(e.id, "avoidArea") then r.text ..= " " .. text.elusive_halflings.hint() end
    if has(e.id, "returnAfterAttack") then r.text ..= " " .. text.berserker_flies.returns() end
    if has(e.id, "freeAttack") then r.text ..= " " .. text.berserker_flies.free() end
end

return table.freeze({
    answer = answer, sidestep = sidestep, describe = describe,
})
