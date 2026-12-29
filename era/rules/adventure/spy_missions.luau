--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Operations = require("./spy_operations")
local words = T.espionage

local function train(e: E.HeroLevel, r: E.HeroLevelResult)
    if e.phase == "enter" and e.ranks[C.skill.scouting] > 0 and not e.trained then
        r.action = "recruit"
    end
end

local function orders(e: E.HeroCommand, r: E.HeroCommandResult)
    if e.view == "hero" and e.control == "skill" and e.part == "icon" and e.phase == "start"
        and e.down and not e.right and not e.alt and not e.ctrl and not e.shift
        and e.skill == C.skill.scouting and e.mastery > 0 and e.held < 0
        and e.owner >= 0 and e.owner == e.viewer then
        r.action = "assignment"
    end
end

-- Menu keys remain stable when unavailable missions are omitted.
type Job = "post" | "guard" | "withdraw" | "report" | "resource" | "scroll" | "garrison" | "dwelling" | "sabotage"
local jobs: {Job} = {"post", "guard", "withdraw", "report", "resource", "scroll", "garrison", "dwelling", "sabotage"}
local DISPATCH, INFILTRATE, PROTECT, MISSION, THEFT, SCROLL, RAID_DWELLING = 1, 2, 3, 4, 5, 6, 7

local function travel(): number
    return G.measure("duration", 0, {low = 1})
end

local function remaining(e: E.HeroAssignment): number
    local days = if e.guarding then 1 else travel()
    return math.max(0, days - math.max(0, e.elapsed))
end

local function allowed(e: E.HeroAssignment, job: string): boolean
    if not e.trained or e.scouting == 0 or e.city < 0 then return false end
    if e.waiting then
        if job == "guard" then return e.home and e.scouting >= 3 and not e.occupied end
        return job == "post" and not e.home and e.revealed
    end
    if remaining(e) > 0 then return false end
    if job == "withdraw" then return true end
    if e.guarding or e.home then return false end
    if job == "report" then return true end
    if job == "resource" or job == "scroll" then return not e.neutral end
    if job == "sabotage" then return e.scouting >= 2 end
    return (job == "garrison" or job == "dwelling") and e.scouting >= 3
end

local function input(r: E.HeroAssignmentResult, step: number, prompt: string, title: string)
    r.step = step
    r.box.kind = "line"
    r.box.cancel = true
    r.box.text = prompt
    r.box.title = title
end

local function menu(r: E.HeroAssignmentResult, step: number, question: string)
    r.step = step
    r.box.kind = "radio"
    r.box.text = question
end

local function row(r: E.HeroAssignmentResult, key: number, text: string)
    local slot = r.box.count
    r.keys[slot] = key
    r.box.rows[slot] = text
    r.box.count = slot + 1
end

local function jobRow(r: E.HeroAssignmentResult, job: Job, text: string)
    row(r, assert(table.find(jobs, job)), text)
end

local missions: {{job: Job, label: () -> string}} = {
    {job = "report", label = words.requestReport},
    {job = "resource", label = words.steal},
    {job = "sabotage", label = words.sabotage},
    {job = "garrison", label = words.attackGarrison},
    {job = "dwelling", label = words.attackDwelling},
}

local function open(e: E.HeroAssignment, r: E.HeroAssignmentResult)
    if not e.trained then
        Operations.notice(r, words.recruit())
    elseif e.waiting then
        menu(r, DISPATCH, words.post())
        jobRow(r, "post", words.infiltrate())
        if e.scouting >= 3 then jobRow(r, "guard", words.protect()) end
    elseif remaining(e) > 0 then
        Operations.notice(r, words.enRoute({days = remaining(e), town = e.name}))
    elseif e.home and not e.guarding then
        r.task = "withdraw"
        Operations.notice(r, words.friendly({town = e.name}))
    else
        menu(r, MISSION, words.operations({count = e.success, town = e.name}))
        jobRow(r, "withdraw", words.withdraw())
        for _, mission in ipairs(missions) do
            if allowed(e, mission.job) then jobRow(r, mission.job, mission.label()) end
        end
    end
end

local function answer(e: E.HeroAssignment, r: E.HeroAssignmentResult)
    local reply = e.reply
    if e.step == DISPATCH then
        if jobs[reply] == "guard" then
            input(r, PROTECT, words.whichTown(), words.townName())
        elseif jobs[reply] == "post" then
            input(r, INFILTRATE, words.whichTarget(), words.townName())
        end
    elseif e.step == PROTECT or e.step == INFILTRATE then
        local job: Job = if e.step == PROTECT then "guard" else "post"
        if not allowed(e, job) then
            Operations.notice(r, if job == "guard" then words.invalidPost() else words.invalidTarget())
            return
        end
        r.task = job
        local days = if job == "guard" then 1 else travel()
        Operations.notice(r, if days == 1 then words.arriveTomorrow({town = e.name})
            else words.arriveLater({days = days, town = e.name}))
    elseif e.step == MISSION then
        if reply < 1 or reply > #jobs then return end
        local job = jobs[reply]
        if not allowed(e, job) then return end
        if job == "resource" then
            menu(r, THEFT, words.whichGoods())
            for i = 0, 7 do row(r, i + 1, Operations.resource(i)) end
            row(r, 9, words.scroll())
        elseif job == "dwelling" then
            menu(r, RAID_DWELLING, words.whichDwelling())
            for i = 1, 7 do row(r, i, words.level({level = i})) end
        else
            r.task = job
            if job == "withdraw" then Operations.notice(r, words.withdrawn({town = e.name})) end
        end
    elseif e.step == THEFT then
        if reply == 9 then
            input(r, SCROLL, words.whichSpell(), words.spellName())
        elseif reply >= 1 and reply <= 8 then
            r.task = "resource"
            r.index = reply - 1
        end
    elseif e.step == SCROLL then
        if e.spell < 0 then
            Operations.notice(r, words.unknownSpell())
        elseif not e.scrollSpace then
            Operations.notice(r, words.noRoom())
        else
            r.task = "scroll"
            r.index = e.spell
        end
    elseif e.step == RAID_DWELLING and reply >= 1 and reply <= 7 then
        r.task = "dwelling"
        r.index = reply - 1
    end
end

local function assignment(e: E.HeroAssignment, r: E.HeroAssignmentResult)
    if e.stage == "open" then
        open(e, r)
    elseif e.stage == "answer" then
        answer(e, r)
    elseif e.stage == "authorize" then
        r.accept = allowed(e, e.task)
    elseif e.stage == "resolve" then
        Operations.resolve(e, r)
    elseif e.stage == "survey" then
        Operations.report(e, r)
    end
    if r.box.kind == "radio" then
        r.box.start = r.box.count
        row(r, 0, words.cancel())
    end
end

return table.freeze({train = train, orders = orders, assignment = assignment})
