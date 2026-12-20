--!strict
-- ERA Scripts 789. The executable rule uses 5/10/15 for the components.
local api = require("./api")
local ids = require("./ids")
local text = require("./english").es789

local function rules(_e: api.Scenario, r: api.ScenarioResult)
    r.criticalMagic = true
end

local function damage(e: api.MagicDamage, r: api.MagicDamageResult)
    if not e.caster or r.damage <= 0 then return end
    local chance = 10 * e.sorcery
    if e.sorcerer then chance += 10 end
    if e.collar then chance += 5 end
    if e.ring then chance += 10 end
    if e.cape then chance += 15 end
    if e.magi then chance += 50 end
    if e.roll < chance then
        r.damage = r.damage * 3 // 2
        r.critical = true
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    local percent = 0
    if e.kind == "skill" and e.id == ids.skill.sorcery and e.rank > 0 then
        percent = e.rank * 10
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == ids.skill.sorcery then
        r.text = text.spec
    elseif e.kind == "artifact" then
        if e.id == ids.artifact.collarOfConjuring then percent = 5 end
        if e.id == ids.artifact.ringOfConjuring then percent = 10 end
        if e.id == ids.artifact.capeOfConjuring then percent = 15 end
        if e.id == ids.artifact.ringOfTheMagi then percent = 50 end
    end
    if percent > 0 then
        r.text ..= (string.gsub(text.desc, "@percent@", tostring(percent)))
    end
end

return { onScenario = rules, onMagicDamage = damage, onDescription = describe }
