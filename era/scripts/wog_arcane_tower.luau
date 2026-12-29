--!strict
--@script 74
--@option 104
-- WoG 104. One point of a primary skill for one of another, up to 30 for each pair,
-- as often as the hero likes on one visit in a week.
local api = require("./api")
local actions = require("./visit_actions")
local wog = require("./wog")
local box = require("./box")
local say = require("./text_wog_74").say
local primary = 31

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 9 then r.name, r.weekly = say(104000), true end
end

local function hint(e: api.LandmarkView): string?
    if e.site == 9 then return wog.siteHint(104, e.seen, e.state[0] == e.week) end
    return nil
end

-- memo: the skill that grows, the skill that pays, trades left, trades made.
local function trade(r: api.VisitResult, gain: number, loss: number, left: number, made: number)
    r.power[gain], r.power[loss] = 1, -1
    r.memo[0], r.memo[1], r.memo[2], r.memo[3] = gain, loss, left, made
    r.action, r.phase = "again", 4
end

local function chooseGain(r: api.VisitResult)
    box.pick(r.box, say(104004))
    for i = 0, 3 do box.picture(r.box, i, primary + i, 0) end
    r.action, r.phase = "box", 2
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.phase == 0 then
        r.seen = true
        if e.state[0] == e.week then r.prompt = say("wog.104.visited"); return end
        if not e.human then
            r.experience, r.state[0], r.closed = 1000, e.week, true
            return
        end
        r.prompt = say(104001) .. "\n\n" .. say(104002)
        r.action, r.phase = "ask", 1
    elseif e.phase == 1 then
        if e.choice == 0 then r.prompt = say(104003); return end
        chooseGain(r)
    elseif e.phase == 2 then
        if e.choice < 0 then r.prompt = say(104003); return end
        r.memo[0] = e.choice
        box.pick(r.box, say("wog.104.pay"))
        local n = 0
        for i = 0, 3 do
            if i ~= e.choice then
                actions.picture(r, n, primary + i, 0, i)
                n += 1
            end
        end
        r.action, r.phase = "box", 3
    elseif e.phase == 3 then
        if e.choice < 0 then r.prompt = say(104003); return end
        local gain = e.memo[0]
        local loss = actions.selected(e)
        if loss < 0 or loss > 3 or loss == gain then r.reply = "refuse"; return end
        -- Artifacts do not count, and one point of Power and Knowledge stays.
        local count = e.base[loss] - (if loss > 1 then 1 else 0)
        if count < 1 or count > 249 then r.prompt = say(104012); return end
        trade(r, gain, loss, count-1, 1)
    elseif e.phase == 4 then
        r.pictures[0].kind, r.pictures[0].id = primary + e.memo[0], 1
        r.pictures[1].kind, r.pictures[1].id = primary + e.memo[1], 0
        if e.memo[2] == 0 then
            r.prompt, r.action, r.phase = say(104014), "again", 6
        else
            r.prompt, r.action, r.phase = say(104015), "ask", 5
        end
    elseif e.phase == 5 and e.choice == 1 and e.memo[3] < 30 then
        local loss = e.memo[1]
        local left = e.base[loss] - (if loss > 1 then 1 else 0)
        if left <= 0 then
            r.state[0], r.closed = e.week, true
            actions.again(r, 7)
            return
        end
        trade(r, e.memo[0], loss, math.min(left, e.memo[2])-1, e.memo[3]+1)
    elseif e.phase == 5 or e.phase == 6 then
        r.state[0], r.closed = e.week, true
        r.action, r.phase = "again", 7
    elseif e.phase == 7 then
        r.prompt = say(104013) .. "\n\n" .. say("wog.104.anotherTrade")
        r.action, r.phase = "ask", 8
    elseif e.choice == 1 then
        chooseGain(r)
    else
        r.prompt = say("wog.104.rest")
    end
end
return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.site(9, visit)}
