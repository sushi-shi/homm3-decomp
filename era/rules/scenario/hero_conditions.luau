--!strict
local E = require("../api/events")
local T = require("../api/text")

-- Use the installed language's names, durations and blessing descriptions.
-- The two cups share a sprite sheet, with a frame for each emissary.
local function details(e: E.HeroSheet, r: E.HeroSheetResult)
    if e.view ~= "details" then return end
    local condition, note = e.detail, r.detail
    if condition.topic == "blessing" then
        note.cup = if condition.subject < 0 then 6 else condition.subject
        note.text = condition.base
    elseif condition.topic == "curses" then
        note.cup = 5
        note.showFates = condition.amount > 0
        note.text = condition.base
    elseif condition.topic == "fate" then
        note.text = T.foundation.fate({name = condition.name, duration = condition.base})
    end
end

return table.freeze({details = details})
