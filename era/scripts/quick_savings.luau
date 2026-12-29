--!strict
--@option -
-- Quick Savings. The names come from the selected language.
local api = require("./api")
local tags = require("./text").tags
local say = require("./text_saves_era_quick_savings").say

local function input(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen ~= "adventure" or e.device ~= "keyboard" or not e.down
        or e.alt or e.ctrl or e.shift then return end
    if e.key == "S" then r.action, r.save = "save", "S"
    elseif e.key == "F5" then r.action, r.save = "save", "F5" end
end

local function choose(event: api.Save, result: api.SaveResult)
    if event.key == "F5" then
        result.slot = say("eqs.quicksave_name")
        result.notice = tags("{~w}" .. say("eqs.quicksaved_msg") .. "{~}")
    elseif event.key == "S" then
        result.slot = say("eqs.this_day_savegame_name", {day=event.weekday})
        result.notice = tags("{~w}" .. say("eqs.saved_msg") .. "{~}")
    else
        result.slot = say("eqs.end_turn_autosave_name", {day=event.weekday})
        result.notice = ""
    end
end

return { onSave = choose, onScreenCommand = input }
