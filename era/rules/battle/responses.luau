--!strict
local G = require("../api/game")
local E = require("../api/events")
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

local function quiet(e: E.FiringEffect, r: E.FiringEffectResult)
    if e.hero >= 0 and e.blind > 0 and has(e.unit, "quietShot") then r.preserveBlind = true end
end

local function sidestep(e: E.AvoidSpell, r: E.AvoidSpellResult)
    if e.indirect and has(e.creature, "avoidArea") then
        r.evade = true
        r.log = text.elusive_halflings.dodgeSpell()
    end
end

local function dodges(hit: E.DamageContext): boolean
    return hit.step == "impact" and not hit.impact.direct and has(hit.impact.target.stack.unit, "avoidArea")
end

local function reduce(e: E.BattleDamage, r: E.BattleDamageResult)
    if dodges(e.hit) then
        r.damage = 0
        r.cue.message = text.elusive_halflings.dodgeBlow()
    end
end

local function forecast(e: E.BattleEstimate, r: E.BattleEstimateResult)
    if dodges(e.hit) then r.damage = 0 end
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "creature" then return end
    if has(e.id, "quietShot") then r.text ..= " " .. text.quiet_shots.hint() end
    if has(e.id, "firstStrike") then r.text ..= " " .. text.first_strike.hint() end
    if has(e.id, "returnShot") then r.text ..= " " .. text.return_fire.hint() end
    if has(e.id, "avoidArea") then r.text ..= " " .. text.elusive_halflings.hint() end
    if has(e.id, "returnAfterAttack") then r.text ..= " " .. text.berserker_flies.returns() end
    if has(e.id, "freeAttack") then r.text ..= " " .. text.berserker_flies.free() end
end

return table.freeze({
    defend = defend, quiet = quiet, sidestep = sidestep, reduce = reduce,
    forecast = forecast, describe = describe,
})
