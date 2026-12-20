--!strict
-- WoG 182. Show every learned skill, rotate the visible skills,
-- or exchange them with a page of hidden skills.
local api = require("./api")

local function order(e: api.SkillOrder,r: api.SkillOrderResult)
    local visible = math.min(8,e.count)
    if e.shift and visible > 1 then
        for i = 0, visible-1 do r.sequence[(i+1)%visible] = e.sequence[i] end
    elseif e.control and e.count > 8 then
        for i = 0,e.count-1 do r.sequence[i] = e.sequence[(i+8)%e.count] end
    else r.display = true end
end

return { onSkillOrder = order }
