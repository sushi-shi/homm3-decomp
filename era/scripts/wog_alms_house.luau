--!strict
-- WoG 18. Charity is available once per hero.
local api = require("./api")

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 24 then
        r.name, r.hint = "Alms House", "Aid for heroes in need."
    end
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 24 then return end
    if e.personal[0] > 0 then r.prompt = "You have already received what we can give."; return end
    if e.movement <= 0 then r.prompt = "Come back when your army has rested."; return end
    r.personal[0] = 1
    local gifts: {string} = {}
    local resources = {"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold"}
    local skills = {"Attack","Defense","Power","Knowledge"}
    for i = 0, 6 do
        if e.funds[i] == 0 then
            r.funds[i] = if i == 6 then 100 else 1
            table.insert(gifts, resources[i+1] .. " +" .. tostring(r.funds[i]))
        end
    end
    for i = 0, 3 do
        if e.power[i] == (if i < 2 then 0 else 1) then
            r.power[i] = 1
            table.insert(gifts, skills[i+1] .. " +1")
        end
    end
    if e.experience < 200 then
        r.experience = 1000
        table.insert(gifts, "Experience +1,000")
    end
    if #gifts > 0 then
        r.movement = 0
        r.prompt = "{Alms House}\n\n" .. table.concat(gifts, "\n")
    else
        r.prompt = "Others are in greater need."
    end
end
return {onLandmark=register, onVisit=visit}
