--!strict
-- ERA Scripts 782 by Algor. A specialty boosts a learned skill.
local api = require("./api")
local skill = require("./ids").skill
local text = require("./english").es782
local levels = { text.desc1, text.desc2, text.desc3 }

local function rank(level: number, specialist: boolean): number
    return level + (if specialist and level > 0 then 1 else 0)
end

local function health(e: api.Health, r: api.HealthResult)
    if e.living then r.medicine += rank(e.firstAid, e.specialist) end
end

local function heal(e: api.FirstAid, r: api.FirstAidResult)
    local bonus = 25 * rank(e.mastery, e.specialist)
    r.minHeal = (bonus + 1) * e.tents
    r.maxHeal = (bonus + 25) * e.tents
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill.firstAid then
        r.text = if e.rank == 0 then text.name else levels[e.rank]
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == skill.firstAid then
        r.text = text.spec
    end
end

return { onHealth = health, onFirstAid = heal, onDescription = describe }
