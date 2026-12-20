--!strict
-- Quick Savings, using the English release's slot names.
local api = require("./api")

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

return { onSave = choose }
