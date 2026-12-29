--!strict
--@script 62
--@option 16
-- WoG 16 (script 62). A lesson in Attack, Defense or the secondary skill of the
-- day, or the artifact of the day. One purchase a day for every hero.
local api = require("./api")
local actions = require("./visit_actions")
local school = require("./academies")
local say = require("./text_wog_62").say
local martial = {1,6,9,10,19,20,22,23}
local weapons = {7,8,9,10,11,18,19,20,21,22,31,38,39,40,60,91,146,147,148,152,154}
local GOLD = 6
local tutoring = {
    say=say, poor=116037, no=116034, tutor=116017, expert=116023, fresh=116020, basic=116019, advanced=116018,
    done=116022, title=116016, improve=116015, skill=116038, quiet=false, loss=false,
}
local lessons = {
    [0]={free=116024, low=116025, good=116026, high=116027, done=116028},
    [1]={free=116029, low=116030, good=116031, high=116032, done=116033},
}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 32 then r.name = say(116000) end
end

-- Line 275.
local function lesson(e: api.Lessons, r: api.LessonsResult)
    if e.site ~= 32 then return end
    local skill = martial[1+api.draw(0,7)]
    local list: {number} = {}
    for _, id in weapons do if e.prices[id] >= 0 then table.insert(list,id) end end
    local item = 0
    if #list > 0 then item = list[1+api.draw(0,#list-1)] end
    -- With fewer than four artifacts left the academy only teaches.
    r.today = skill + 32*item + (if #list > 3 then 32768 else 0)
end

local function visit(e: api.Visit, r: api.VisitResult)
    local skill, item, both = e.daily%32, e.daily//32%1024, e.daily >= 32768
    local price = if item >= 146 then 15000 else 3*e.prices[item]
    if not e.human then
        if e.personal[0] == e.day then return end
        -- FU3612 and FU3613 explicitly waive the computer's primary lesson fee.
        local offers: {number} = {}
        if school.canStudy(e, skill) then table.insert(offers, 0) end
        if school.canTrain(e.base[0]) then table.insert(offers, 1) end
        if school.canTrain(e.base[1]) then table.insert(offers, 2) end
        if both and item > 0 and e.prices[item] >= 0 and e.wallet.resources[GOLD] >= price then table.insert(offers, 3) end
        if #offers == 0 then return end
        local pick = offers[1 + api.draw(0, #offers-1)]
        if pick == 0 then
            school.study(e, r, skill)
        elseif pick < 3 then
            r.power[pick-1], r.personal[0] = 1, e.day
        elseif school.pay(e, r, price, "") then
            r.artifact = item
        end
    elseif e.phase == 0 then
        if e.personal[0] == e.day then r.prompt = say(116001); return end
        school.ask(r, 1, say(if both then 116002 else 116039))
    elseif e.phase == 1 or e.phase == 2 and e.choice == 0 then
        if e.phase == 1 and e.choice == 0 then r.prompt = say(116003); return end
        r.action = "pick"
        if both and e.phase == 1 then
            r.phase = 2
            school.show(r, say(116008), {8,128}, {8,91})
            r.choices[0], r.choices[1], r.choices[3], r.choices[4] = say(116004), say(116005), say(116006), say(116007)
        else
            r.phase = 3
            school.show(r, say(116013), {20,71}, {20,62})
            r.choices[0], r.choices[1], r.choices[3], r.choices[4] = say(116009), say(116011), say(116010), say(116012)
        end
    elseif e.phase == 2 then
        if e.choice < 0 then return end
        if not both or item == 0 or e.prices[item] < 0 then r.reply = "refuse"; return end
        r.memo[0], r.memo[1] = item, price
        school.ask(r, 6, say(116035,{Z1=api.name("artifact", item), V383=price}), {8,item}, {GOLD,price})
    elseif e.phase == 3 then
        if e.choice == 0 then
            r.action, r.phase = "pick", 5
            school.show(r, say(116014), {31,1}, {32,1})
        elseif e.choice == 1 then
            school.tutor(e, r, skill, tutoring)
        end
    elseif e.phase == 4 or e.phase == 5 and e.choice >= 0 then
        local stat = if e.phase == 4 then e.memo[0] else e.choice
        school.train(e, r, stat, lessons[stat], tutoring)
    elseif e.phase == 6 then
        if e.choice == 0 then r.prompt = say(116003); return end
        if not both or e.memo[0] ~= item or e.memo[1] ~= price or e.prices[item] < 0 or e.personal[0] == e.day then
            r.reply = "refuse"
            return
        end
        if not school.pay(e, r, price, say(116037)) then return end
        r.artifact = item
        school.show(r, say(116036,{Z1=api.name("artifact", item)}), {8,item})
    else
        school.tutor(e, r, skill, tutoring)
    end
end
return {onLandmark=register, onLessons=lesson, onVisit=actions.site(32, visit),
    onAdventureQuery=school.estimate(32, 0)}
