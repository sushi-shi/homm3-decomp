--!strict
-- WoG 103. Level-up choices respect both Wisdom and the map's spell bans.
local api = require("./api")

local function setup(_: api.FactionSetup,r: api.FactionSetupResult)
    r.options.eagle = true
end

local function teach(e: api.Lesson,r: api.LessonResult)
    if e.weekly or not e.book or e.eagle==0 then return end
    local maxLevel = math.min(1+e.eagle,2+e.wisdom,4)
    local spells: {number} = {}
    for id=0,69 do
        if e.level[id]>0 and e.level[id]<=maxLevel then table.insert(spells,id) end
    end
    if #spells==0 then
        r.retire = api.profile.advanced_classes==nil and (e.wisdom>=2 or (e.wisdom==0 and not e.vacant))
    elseif #spells<=2 then
        r.first,r.second = spells[1],spells[#spells]
    else
        local first = 1+e.draw[0]%#spells
        r.first = spells[first]
        table.remove(spells,first)
        r.second = spells[1+e.draw[1]%#spells]
    end
end

return {onFactionSetup=setup,onLesson=teach}
