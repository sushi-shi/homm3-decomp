--!strict
-- WoG Scripts 187
local api = require("./api")

local function prompt(e: api.Rename, dialog: api.RenameResult)
    if e.kind == "hero" and e.owner == e.player then
        dialog.title = "Rename hero " .. e.name .. "."
        dialog.prompt = "What name do you wish this hero to be known by?"
    end
end

return { onRename = prompt }
