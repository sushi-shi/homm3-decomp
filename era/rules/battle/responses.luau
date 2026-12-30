--!strict
local G = require("../api/game")
local E = require("../api/events")
local Combat = require("../api/combat")
local W = require("../api/world")
local C = require("../api/catalog")
local text = require("../api/text")

local function has(unit: number, tag: string): boolean
    return G.trait(unit, tag) ~= 0
end

-- A granted response spends an ordinary retaliation. The host checks both
-- formations again before carrying it out.
local function defend(e: E.BattleStrike, r: E.BattleStrikeResult)
    if e.stage ~= "response" or r.response ~= "keep" then return end
    local source, target = e.impact.source, e.impact.target
    if source.stack.life ~= "alive" or target.stack.life ~= "alive"
        or target.disabled or target.retaliations <= 0 then return end
    if e.impact.ranged then
        if has(target.stack.unit, "returnShot") and (not source.freeAttack or target.hero >= 0) then
            r.response = "grant"
        end
    elseif has(target.stack.unit, "firstStrike") and not has(source.stack.unit, "firstStrike")
        and not source.freeAttack and not source.siege then
        r.response = "grant"
    end
end


-- Only damage can be dodged. Slow or Curse still work on such a stack.
local function sidestep(e: E.Damaging, r: E.DamagingResult)
    if r.amount <= 0 or not has(e.target.creature, "avoidArea") then return end
    r.amount = 0
    W.ui:log(text.elusive_halflings.dodgeSpell())
    e.target:show(C.effect.partialBlock)
end

local function dodges(hit: E.DamageContext): boolean
    return hit.step == "impact" and not hit.impact.direct and has(hit.impact.target.stack.unit, "avoidArea")
end

local evasion = Combat.damage(function(hit: E.DamageContext, current: number): number
    return if dodges(hit) then 0 else current
end, function(_hit: E.DamageContext, cue: E.BattleCue)
    cue.message = text.elusive_halflings.dodgeBlow()
end)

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
    defend = defend, sidestep = sidestep, reduce = evasion.apply,
    forecast = evasion.estimate, describe = describe,
})
