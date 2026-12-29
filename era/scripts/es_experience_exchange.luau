--!strict
--@option 774
-- ERA Scripts 774
local api = require("./api")
local scholar = require("./ids").skill.scholar
local say = require("./text_es774").say

local function level(e: api.HeroLevel, r: api.HeroLevelResult)
    if e.phase ~= "award" or e.scholar == 0 then return end
    r.action = "grant"
    r.lessons = e.level * 25 * e.scholar
end

local function share(e: api.ShareExperience, r: api.ShareExperienceResult)
    local rate = e.mastery * (if e.human then 1 else 2)
    if rate == 0 then return end
    r.experience = math.clamp(math.min(e.movement, e.available) * rate, 0, e.credit)
    r.cost = r.experience // rate
    if e.human and r.experience > 0 then
        r.prompt = say(if e.female then "es.774.femaleDlg" else "es.774.maleDlg",
            {hero1=e.teacher, hero2=e.student, movement=r.cost, exp=r.experience})
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == scholar and e.rank > 0 then
        r.text ..= say("es.774.desc" .. e.rank)
    end
end
return { onHeroLevel = api.at(440, level), onShareExperience = share, onDescription = describe }
