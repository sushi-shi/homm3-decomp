--!strict
-- WoG 110. A temporary school of magic lasts through Sunday.
local api = require("./api")
local schools: {[number]: number} = {[14]=15,[18]=16,[23]=17,[29]=14}
local names: {[number]: string} = {[14]="Air",[18]="Water",[23]="Earth",[29]="Fire"}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if schools[e.id] then
        r.name = names[e.id] .. " Mushroom"
        r.hint = "Grants Expert " .. names[e.id] .. " Magic for the rest of the week."
    end
end

local function visit(e: api.Visit, r: api.VisitResult)
    local skill = schools[e.site]
    if not skill then return end
    if e.personal[0] == e.week then
        r.prompt = "The mushroom's effect is still active."
    elseif e.mastery[skill] == 3 then
        r.prompt = "You are already an expert in " .. names[e.site] .. " Magic."
    elseif e.mastery[skill] == 0 and e.freeSlots == 0 then
        r.prompt = "You have no free secondary skill slot."
    else
        r.skill, r.rank, r.temporary = skill, 3, true
        r.personal[0] = e.week
        r.prompt = "You now have Expert " .. names[e.site] .. " Magic until the end of the week."
    end
end
return {onLandmark=register, onVisit=visit}
