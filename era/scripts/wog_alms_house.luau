--!strict
--@script 60
--@option 18
-- WoG 18. Once per hero, a gift for each thing the hero has none of.
local api = require("./api")
local actions = require("./visit_actions")
local say = require("./text_wog_60").say
local experienceIcon = 17

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 24 then r.name = say(118000) end
end

-- One message for each gift: 1-7 the resources, 8-11 the primary skills, 12 and
-- 13 the experience, which follows its message. memo[0] counts the gifts.
local function visit(e: api.Visit, r: api.VisitResult)
    if e.phase == 0 then
        if e.personal[0] > 0 then
            r.prompt = say(118002, {Z120 = e.heroName})
            return
        end
        if e.movement == 0 then r.prompt = say(118001); return end
        r.prompt, r.action, r.phase = say(118003), "again", 1
        return
    end
    for step = e.phase, 12 do
        local text: string? = nil
        if step <= 7 then
            local resource = step - 1
            if e.wallet.resources[resource] == 0 then
                local amount = if resource == 6 then 100 else 1
                r.payment.change[resource] = amount
                r.pictures[0].kind, r.pictures[0].id = resource, amount
                text = say(118003 + step)
            end
        elseif step <= 11 then
            local skill = step - 8
            if e.power[skill] == (if skill < 2 then 0 else 1) then
                r.power[skill] = 1
                r.pictures[0].kind, r.pictures[0].id = 31 + skill, 1
                text = say(118003 + step)
            end
        elseif e.experience < 200 then
            r.pictures[0].kind, r.pictures[0].id = experienceIcon, 1000
            text = say(118015)
        end
        if text then
            r.prompt, r.action, r.phase = text, "again", step + 1
            r.memo[0] = e.memo[0] + 1
            return
        end
    end
    if e.phase == 13 then
        r.experience, r.action, r.phase = 1000, "again", 14
        return
    end
    r.personal[0] = 1
    if e.memo[0] > 0 then r.movement = 0 end
    r.prompt = say(if e.memo[0] == 0 then 118016 elseif e.memo[0] < 4 then 118017 else 118018)
end
return {onLandmark=register, onVisit=actions.site(24, visit)}
