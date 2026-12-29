--!strict
-- WoG 211. Draw once a week from unknown and permitted spells.
local api = require("./api")

local function research(e: api.Lesson,r: api.LessonResult)
    if not e.weekly or not e.book or e.scholar==0 or e.draw[0]%100+10*(e.scholar-1)<=59 then return end
    local pool: {number} = {}
    for spell=0,69 do
        local level=e.level[spell]
        if level>0 and level<=2+e.wisdom and level<=1+e.scholar then table.insert(pool,spell) end
    end
    if #pool>0 then
        r.first=pool[1+e.draw[1]%#pool]
        r.second=r.first
    end
end

return {onLesson=research}
