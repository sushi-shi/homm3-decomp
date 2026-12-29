--!strict
--@library
-- WoG 58. The active hero owns one assignment. Only accepted answers
-- come back to this listener, with the original row's key and a fresh view.
local api = require("./api")
local box = require("./box")
local ids = require("./ids")
local say = require("./text_wog_20").say
local notice = require("./text").bind({
    ["wog.58.noRoom"] = "Make room for a scroll before asking the spy to copy a spell.",
})

local function click(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.view == "hero" and e.control == "skill" and e.part == "icon" and e.down and not e.right
        and e.skill == ids.skill.scouting and e.mastery > 0 and e.held < 0 and e.owner >= 0
        and e.owner == e.viewer and e.phase == "start" then
        r.action = "assignment"
    end
end

type Order = api.HeroAssignment
type Result = api.HeroAssignmentResult

local function delay(e: Order): number
    return math.clamp((if e.guarding then 1 else 3) - e.elapsed, 0, 3)
end

-- Apply the very same gates while composing the menu and again on commit.
-- A friendly town no longer needs a hostile spy. A counter-spy can still
-- be heading there, reserving the post without defending it until tomorrow.
local function allowed(e: Order, job: string, setting: number): boolean
    if not e.trained or e.scouting == 0 or e.city < 0 then return false end
    if e.waiting then
        if job == "guard" then return e.home and e.scouting == 3 and not e.occupied end
        return job == "post" and not e.home and e.revealed
    end
    if delay(e) > 0 then return false end
    if job == "withdraw" then return true end
    if e.guarding or e.home then return false end
    if job == "sabotage" then return setting == 1 and e.scouting >= 2 end
    if job == "garrison" or job == "dwelling" then return e.scouting == 3 end
    if job == "resource" or job == "scroll" then
        return not e.neutral and (e.scouting >= 2 or setting == 1)
    end
    return job == "report"
end

local function tell(r: Result, text: string)
    r.box.kind, r.box.text = "message", text
end

local function portrait(r: Result, text: string, place: number?)
    tell(r, text)
    r.caption = say(158025)
    box.picture(r.box, place or 0, 21, ids.creature.rogue)
end

local function choose(r: Result, step: number, labels: {number}, keys: {number}?)
    local rows: {string} = {}
    for i, id in labels do
        table.insert(rows, say(id))
        r.keys[i-1] = if keys then keys[i] else i
    end
    table.insert(rows, say("era.buttons.cancel"))
    box.radio(r.box, say(158000), rows, #labels)
    r.step = step
end

local function input(r: Result, step: number, text: string, title: string)
    r.box.kind, r.box.text, r.box.title, r.box.cancel = "line", text, title, true
    r.step = step
end

local dispatch, infiltrate, defend = 1, 2, 3
local recall, briefing, mission = 4, 5, 6
local theft, scroll, raid, dwelling = 7, 8, 9, 10

local function open(e: Order, r: Result)
    if not e.trained then
        portrait(r, say(158033), 2)
        box.picture(r.box, 0, 20, ids.skill.scouting * 3 + 3)
        box.picture(r.box, 1, 17, -1)
    elseif e.waiting then
        choose(r, dispatch, {158029, 158030})
    elseif e.city < 0 then
        return
    elseif delay(e) > 0 then
        tell(r, say(if e.guarding then 158032 else 158031, {Z200=e.name, Vp=delay(e)}))
    elseif e.guarding then
        r.box.kind, r.box.text, r.step = "question", say(158041, {Z200=e.name}), recall
    elseif e.home then
        r.task = "withdraw"
        portrait(r, say(158042, {Z200=e.name}), 1)
        box.picture(r.box, 0, 10, e.owner)
    else
        portrait(r, say(158044, {Z200=e.name}))
        r.caption = say(158043, {W55=e.success})
        r.box.kind, r.step = "question", briefing
    end
end

local function post(e: Order, r: Result, setting: number)
    local values: {[string]: string | number} = {Z1=e.line, Z200=e.line}
    if e.step == infiltrate then
        if allowed(e, "post", setting) then
            r.task = "post"
            portrait(r, say(158036, values))
        else
            tell(r, say(if e.home then 158034 else 158035, values))
        end
    elseif not e.home then
        tell(r, say(158038, values))
    elseif allowed(e, "guard", setting) then
        r.task = "guard"
        portrait(r, say(158040, values))
    else
        portrait(r, say(158039, values))
    end
end

local function briefingMenu(e: Order, r: Result, setting: number)
    local rows, keys = {158005, 158002}, {1, 2}
    -- Neutral towns still offer Theft, followed by a refusal on selection.
    if e.scouting >= 2 or setting == 1 then
        table.insert(rows, 158003)
        table.insert(keys, 4)
    end
    if allowed(e, "sabotage", setting) then
        table.insert(rows, 158004)
        table.insert(keys, 8)
    end
    if allowed(e, "garrison", setting) then
        table.insert(rows, 158001)
        table.insert(keys, 16)
    end
    choose(r, mission, rows, keys)
end

local function issue(e: Order, r: Result)
    if e.reply == 1 then
        r.task = "withdraw"
        portrait(r, say(158045, {Z200=e.name}))
    elseif e.reply == 2 then
        r.task = "report"
    elseif e.reply == 4 then
        if e.neutral then
            portrait(r, say(158046))
            box.picture(r.box, 1, 22 + e.town, 10)
        else
            choose(r, theft, {158008,158009,158010,158011,158012,158013,158014,158015,158026})
        end
    elseif e.reply == 8 then
        r.task = "sabotage"
    elseif e.reply == 16 then
        choose(r, raid, {158016, 158017})
    end
end

local function answer(e: Order, r: Result, setting: number)
    if e.step == dispatch then
        if e.reply == 1 then
            input(r, infiltrate, say(158006), say(158007))
        elseif e.reply == 2 then
            if e.scouting == 3 then
                input(r, defend, say("wog.58.counterSpyTitle"), say(158027))
            else
                tell(r, say(158037))
            end
        end
    elseif e.step == infiltrate or e.step == defend then
        if e.line ~= "" then post(e, r, setting) end
    elseif e.step == recall and e.reply == 1 then
        r.task = "withdraw"
    elseif e.step == briefing and e.reply == 1 then
        briefingMenu(e, r, setting)
    elseif e.step == mission then
        issue(e, r)
    elseif e.step == theft then
        if e.reply == 9 then
            input(r, scroll, say(158026), say(158028))
        elseif e.reply >= 1 and e.reply <= 8 then
            r.task, r.index = "resource", e.reply - 1
        end
    elseif e.step == scroll then
        if e.spell < 0 then tell(r, say(158085))
        elseif not e.scrollSpace then tell(r, notice("wog.58.noRoom"))
        else r.task, r.index = "scroll", e.spell end
    elseif e.step == raid then
        if e.reply == 1 then r.task = "garrison"
        elseif e.reply == 2 then choose(r, dwelling, {158018,158019,158020,158021,158022,158023,158024}) end
    elseif e.step == dwelling and e.reply >= 1 and e.reply <= 7 then
        r.task, r.index = "dwelling", e.reply - 1
    end
end

local function order(e: Order, r: Result, setting: number)
    if e.stage == "open" then open(e, r)
    elseif e.stage == "answer" then answer(e, r, setting)
    elseif e.stage == "authorize" then r.accept = allowed(e, e.task, setting) end
end

return { click = click, order = order }
