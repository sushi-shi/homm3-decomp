--!strict
-- ERA Scripts 774
local api = require("./api")
local scholar = require("./ids").skill.scholar
local text = require("./english").es774
local format = require("./messages").format
local explanations = {text.desc1, text.desc2, text.desc3}

local function level(e: api.LevelUp, r: api.LevelUpResult)
    r.lessons += e.level * 25 * e.scholar
end

local function share(e: api.ShareExperience, r: api.ShareExperienceResult)
    local rate = e.mastery * (if e.human then 1 else 2)
    if rate == 0 then return end
    r.experience = math.clamp(math.min(e.movement, e.available) * rate, 0, e.credit)
    r.cost = r.experience // rate
    if e.human and r.experience > 0 then
        r.prompt = format(if e.female then text.femaleDlg else text.maleDlg,
            {hero1=e.teacher, hero2=e.student, movement=r.cost, exp=r.experience})
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == scholar and e.rank > 0 then
        r.text ..= explanations[e.rank]
    end
end
return { onLevelUp = level, onShareExperience = share, onDescription = describe }
