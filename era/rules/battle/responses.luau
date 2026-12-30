--!strict
local G = require("../api/game")
local E = require("../api/events")
local W = require("../api/world")
local C = require("../api/catalog")
local text = require("../api/text")

local function has(unit: C.Creature, tag: string): boolean
    return G.trait(unit, tag) :: C.Flag ~= C.flag.no
end

-- An answer before the blow or to a shot spends an ordinary retaliation.
local function answer(e: E.StackNumber, r: E.StackNumberResult)
    local stack, other = e.stack, e.other
    if not other then return end
    local free = other:is(C.trait.freeAttack)
    if e.ranged then
        if has(stack.creature, "returnShot") and (not free or stack.hero) then r.value = C.reply.after end
    elseif has(stack.creature, "firstStrike") and not has(other.creature, "firstStrike")
        and not free and not other:is(C.trait.siegeWeapon) then
        r.value = C.reply.before
    end
end

-- Only damage can be dodged. Slow or Curse still work on such a stack.
local function sidestep(e: E.Damaging, r: E.DamagingResult)
    if r.amount <= 0 or not has(e.target.creature, "avoidArea") then return end
    r.amount = 0
    W.ui:log(if e.magic then text.elusive_halflings.dodgeSpell() else text.elusive_halflings.dodgeBlow())
    if e.magic then e.target:show(C.effect.partialBlock) end
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local ballista = W.game:machine(C.creature.ballista)
    if ballista and G.enabled("quiet_shots") then ballista.ability ..= " " .. text.quiet_shots.hint() end
    local function note(tag: string, hint: string)
        for id = C.creature.first, C.creature.dracolich do
            local creature = if has(id, tag) then W.game:creature(id) else nil
            if creature then creature.ability ..= " " .. hint end
        end
    end
    note("firstStrike", text.first_strike.hint())
    note("returnShot", text.return_fire.hint())
    note("avoidArea", text.elusive_halflings.hint())
    note("returnAfterAttack", text.berserker_flies.returns())
    note("freeAttack", text.berserker_flies.free())
end

return table.freeze({
    answer = answer, sidestep = sidestep, describe = describe,
})
