--!strict
--@library
-- The first claim owns the remaining choices of this visit. A fresh
-- snapshot follows each answer, so a handler needs no mutable cursor.
local api = require("./api")
local box = require("./box")
type Step = (api.Visit, api.VisitResult) -> ()

local function site(id: number, run: Step): api.Handler<api.Visit, api.VisitResult>
    return function(e: api.Visit, r: api.VisitResult, _setting: number)
        if e.site ~= id then return end
        r.reply = "claim"
        run(e, r)
    end
end

local function sites<T>(entries: {[number]: T}, run: Step): api.Handler<api.Visit, api.VisitResult>
    return function(e: api.Visit, r: api.VisitResult, _setting: number)
        if entries[e.site] == nil then return end
        r.reply = "claim"
        run(e, r)
    end
end

-- A hover or right-click is only a query. It cannot consume a draw,
-- make a purchase, or bind the next visit to this script.
local function hint(label: (api.LandmarkView) -> string?): api.Handler<api.AdventureQuery, api.AdventureQueryResult>
    return function(e: api.AdventureQuery, r: api.AdventureQueryResult, _setting: number)
        if (e.purpose ~= "hint" and e.purpose ~= "popup") or e.landmark.site == 0 then return end
        local text = label(e.landmark)
        if text then r.handled, r.hint = true, text end
    end
end

local function show(r: api.VisitResult, prompt: string, first: {number}?, second: {number}?)
    r.prompt = prompt
    if first then r.pictures[0].kind, r.pictures[0].id = first[1], first[2] end
    if second then r.pictures[1].kind, r.pictures[1].id = second[1], second[2] end
end

local function ask(r: api.VisitResult, phase: number, prompt: string, first: {number}?, second: {number}?)
    r.action, r.phase = "ask", phase
    show(r, prompt, first, second)
end

local function again(r: api.VisitResult, phase: number)
    r.action, r.phase = "again", phase
end

-- A filtered row names its original subject. A follow-up question can
-- check both the ID and the slot even when the displayed order changed.
local function key(r: api.VisitResult, row: number, id: number, slot: number?)
    r.keys[row].id, r.keys[row].slot = id + 1, slot or -1
end

local function picture(r: api.VisitResult, row: number, kind: number, display: number, id: number, slot: number?)
    box.picture(r.box, row, kind, display)
    key(r, row, id, slot)
end

local function selected(e: api.Visit): number
    return e.selection.id - 1
end

local function retrain(r: api.VisitResult, slot: number, unit: number, count: number)
    local stack = r.stacks[slot]
    stack.kind, stack.unit, stack.count = "retrain", unit, count
end

return table.freeze({site=site, sites=sites, hint=hint, retrain=retrain, show=show, ask=ask, again=again,
    key=key, picture=picture, selected=selected})
