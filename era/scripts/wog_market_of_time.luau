--!strict
-- WoG 109. The option constants set 2,000 gold and 500 movement per skill.
local api = require("./api")
local util = require("./visits")

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 51 then
        r.name = "Market of Time"
        r.hint = "Forget a skill for 2,000 gold and 500 movement."
    end
end

local function replace(e: api.Placement, r: api.PlacementResult)
    if e.available[51] and e.roll < 10 and (e.object == 23 or e.object == 64 or
        (e.object == 16 and (e.subtype == 2 or e.subtype == 3))) then r.landmark = 51 end
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 51 or not e.human then return end
    if e.movement < 500 then r.prompt = "You need 500 movement points."; return end
    local list = util.skills(e.mastery, e.warfare)
    if #list == 0 then r.prompt = "You have no secondary skill to forget."; return end
    if e.phase >= 100 then
        if e.funds[6] < 2000 then r.prompt = "You need 2,000 gold."; return end
        r.skill, r.rank = e.phase-100, 0
        r.funds[6], r.movement = -2000, e.movement-500
    elseif e.phase == 0 or e.choice == 7 then
        local labels: {string} = {}
        for _, skill in list do
            table.insert(labels, if e.warfare == skill and skill > 0 then "Warfare" else util.skill[skill])
        end
        r.prompt = "Select a skill to forget for 2,000 gold."
        util.page(r, labels, e.phase * 7 + 1, e.phase + 1)
    else
        local id = list[(e.phase-1)*7 + e.choice + 1]
        r.action, r.phase = "menu", 100 + id
        r.prompt, r.choices[0] = "This costs 2,000 gold and 500 movement.", "Forget " .. util.skill[id]
    end
end
return {onLandmark=register, onPlacement=replace, onVisit=visit}
