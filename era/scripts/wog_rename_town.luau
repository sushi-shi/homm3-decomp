--!strict
-- WoG Scripts 169
local api = require("./api")

local function prompt(e: api.Rename, dialog: api.RenameResult)
    if e.kind == "town" and e.owner == e.player then
        dialog.title = "Rename town " .. e.name .. "."
        dialog.prompt = "What name do you wish this town to be known by?"
        dialog.hint = "Town's name. {([Click] - rename this town)}"
    end
end

return { onRename = prompt }
