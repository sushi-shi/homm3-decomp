--!strict
-- WoG 16
local api = require("./api")
local util = require("./visits")
local school = require("./academies")
local martial = {1,6,9,10,19,20,22,23}
local weapons = {7,8,9,10,11,18,19,20,21,22,31,38,39,40,60,91,146,147,148,152,154}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 32 then
        r.name = "Battle Academy"
        r.hint = "Train for battle or buy the weapon of the day."
    end
end
local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 32 then return end
    local option = if e.human then e.choice else e.roll[0]%4
    if school.study(e,r,0,martial[e.daily%8+1],option) then return end
    local valid: {number} = {}
    for _, id in weapons do if e.prices[id] >= 0 then table.insert(valid,id) end end
    if #valid < 3 then return end
    local item = valid[e.daily//8 % #valid+1]
    local cost = if item >= 146 then 15000 else 3*e.prices[item]
    if option < 0 then
        r.prompt = "Choose one lesson or purchase today."
        r.choices[3] = util.item[item] .. "  (" .. tostring(cost) .. " gold)"
    elseif school.charge(e,r,cost) then r.artifact = item end
end
return {onLandmark=register, onVisit=visit}
