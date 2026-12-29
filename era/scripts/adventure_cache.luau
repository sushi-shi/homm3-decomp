--!strict
--@library
-- Cache awards use the same resource, mana, skill and experience changes as a lesson.
local api = require("./api")

local function give(r: api.AdventureUseResult)
    r.mode = "give"
    r.options[0].id = 1
    r.options[0].change.mark = "cache"
end

local function choose(r: api.AdventureUseResult, pick: number)
    r.mode, r.pick = "select", pick
    for i = 0, 1 do
        r.options[i].id = i + 1
        r.options[i].change.mark = "cache"
    end
end

local function icon(r: api.AdventureUseResult, index: number, kind: number, id: number)
    r.pictures[index].kind, r.pictures[index].id = kind, id
end

local function needRoom(e: api.AdventureCache, r: api.AdventureUseResult, slots: number): boolean
    if e.available >= slots then return false end
    r.mode, r.text = "refuse", e.full
    return true
end

return table.freeze({give=give, choose=choose, icon=icon, needRoom=needRoom})
