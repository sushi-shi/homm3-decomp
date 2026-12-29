--!strict
--@option 789
-- ERA Scripts 789. The executable rule uses 5/10/15 for the components.
local api = require("./api")
local ids = require("./ids")
local say = require("./text_es789").say

local equipment = require("./battle_damage").equipment
local artifact = ids.artifact
local bonuses: {[number]: number} = {
    [artifact.collarOfConjuring] = 5,
    [artifact.ringOfConjuring] = 10,
    [artifact.capeOfConjuring] = 15,
    [artifact.ringOfTheMagi] = 50,
}

local function damage(e: api.BattleDamage, r: api.BattleDamageResult)
    if e.hit.step ~= "magic" then return end
    local h = e.hit.caster
    if h.hero < 0 or r.damage <= 0 then return end
    local chance = 10 * h.skills[ids.skill.sorcery] + equipment(h, bonuses)
    if h.specialty == ids.skill.sorcery then chance += 10 end
    if api.draw(0, 99) < chance then
        r.damage = math.min(2147483647, r.damage * 3 // 2)
        r.cue.effect, r.cue.delay = 82, 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    local percent = 0
    if e.kind == "skill" and e.id == ids.skill.sorcery and e.rank > 0 then
        percent = e.rank * 10
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == ids.skill.sorcery then
        r.text = say("es.789.spec")
    elseif e.kind == "artifact" then
        percent = bonuses[e.id] or 0
    end
    if percent > 0 then
        r.text ..= say("es.789.desc", {percent=percent})
    end
end

return { onBattleDamage = damage, onDescription = describe }
