--!strict
-- WoG 104. Trade up to 30 points at a time. Artifact bonuses are excluded.
local api = require("./api")
local names = {"Attack","Defense","Power","Knowledge"}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 9 then
        r.name = "Arcane Tower"
        r.hint = "Redistribute primary skill points once a week."
    end
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 9 then return end
    if e.phase == 0 or e.phase == 30 then
        if e.phase == 0 and e.state[0] == e.week then r.prompt = "The tower is closed for the week."; return end
        if not e.human then
            r.experience, r.state[0] = 1000, e.week
            return
        end
        r.prompt = "Which primary skill should improve?"
        for i = 0, 3 do r.choices[i] = names[i+1] end
        r.action, r.phase = "menu", 1
    elseif e.phase == 1 then
        r.prompt = "Which skill will pay for " .. names[e.choice+1] .. "?"
        local n = 0
        for i = 0, 3 do
            if i ~= e.choice then r.choices[n] = names[i+1]; n += 1 end
        end
        r.action, r.phase = "menu", 2 + e.choice
    elseif e.phase < 6 then
        local gain = e.phase - 2
        local loss = if e.choice >= gain then e.choice+1 else e.choice
        local limit = math.min(30, 99-e.power[gain], e.base[loss] - (if loss > 1 then 1 else 0))
        if limit < 1 then r.prompt = "There are no points to trade."; return end
        r.prompt = "Trade " .. names[loss+1] .. " for " .. names[gain+1] .. "."
        r.action, r.maximum, r.phase = "amount", limit, 10 + gain*4 + loss
    elseif e.phase < 26 then
        local gain, loss = (e.phase-10) // 4, (e.phase-10) % 4
        r.power[gain], r.power[loss] = e.value, -e.value
        r.state[0] = e.week
        r.action, r.phase = "again", 26
    elseif e.phase == 26 then
        r.prompt, r.choices[0] = "Trade complete. Make another exchange?", "Trade again"
        r.action, r.phase = "menu", 30
    end
end
return {onLandmark=register, onVisit=visit}
