--!strict
-- ERA Scripts, Disable Necromancy. Control-click on either hero screen.
local api = require("./api")
local skill = require("./ids").skill

local function click(e: api.SkillClick, r: api.SkillClickResult)
    if e.skill ~= skill.necromancy or e.mastery == 0 then return end
    r.disable = not e.disabled
    r.prompt = 'Skill "Necromancy"\n\n' .. (if e.disabled then "INACTIVE\n\n{Enable?}" else "ACTIVE\n\n{Disable?}")
end

return { onSkillClick = click }
