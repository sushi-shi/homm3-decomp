--!strict
local api = require("./api")

-- A higher priority declaration must not reserve a real control's name
-- without a matching command handler of its own.
local function controls(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "options" then return end
    local row = r.items[0]
    row.name, row.caption = "entry", "Inert"
    r.count = 1
end

return { onScreenControls = api.at(700, controls) }
