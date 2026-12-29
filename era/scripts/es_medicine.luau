--!strict
--@option 782
-- ERA Scripts 782 by Algor. A specialty boosts a learned skill.
local api = require("./api")
local skill = require("./ids").skill
local say = require("./text_es782").say
local wog = require("./text_wog_3").say

local function rank(level: number, specialist: boolean): number
    return level + (if specialist and level > 0 then 1 else 0)
end

local function health(e: api.Health, r: api.HealthResult)
    -- The shared hook of options 743 and 782 also takes the health of rings and
    -- vials away from creatures that do not live.
    if e.living then r.medicine += rank(e.firstAid, e.specialist)
    else r.extra, r.percent = 0, 0 end
end

local function heal(e: api.FirstAid, r: api.FirstAidResult)
    local bonus = 25 * rank(e.mastery, e.specialist)
    r.minHeal = (bonus + 1) * e.tents
    r.maxHeal = (bonus + 25) * e.tents
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill.firstAid then
        r.text = say(if e.rank == 0 then "es.782.name" else "es.782.desc" .. e.rank)
        -- 17 to 31. What WoG's options 204 and 190 add to the skill.
        if e.rank > 0 and api.profile.wog_first_aid ~= nil then r.text ..= wog(175256 + e.rank) end
        if e.rank > 0 and api.profile.wog_field_hospital ~= nil then r.text ..= wog(175259 + e.rank) end
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == skill.firstAid then
        r.text = say("es.782.spec")
    end
end

return { onHealth = health, onFirstAid = heal, onDescription = describe }
