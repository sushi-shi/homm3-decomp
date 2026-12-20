--!strict
-- Quick Savings, using the English release's slot names.
local api = require("./api")
local key = require("./keys")

local function input(e: api.ScreenInput, r: api.ScreenInputResult)
    if e.screen ~= "adventure" or e.device ~= "keyboard" or not e.down
        or e.alt or e.ctrl or e.shift then return end
    if e.key == key.S then r.action = "saveDay"
    elseif e.key == key.F5 then r.action = "quickSave" end
end

local function choose(event: api.Save, result: api.SaveResult)
    if event.key == "F5" then
        result.slot = "Quick"
        result.notice = "Quicksaved!"
    elseif event.key == "S" then
        result.slot = tostring(event.weekday)
        result.notice = "Saved!"
    else
        result.slot = tostring(event.weekday) .. "_End"
        result.notice = ""
    end
end

return { onSave = choose, onScreenInput = input }
