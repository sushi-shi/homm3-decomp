--!strict
--@script 169
--@option everywhere 169
-- WoG 169. A click on the name of your own town renames it.
-- The status bar offers this for every town, as the original does not ask whose it is.
local api = require("./api")
local say = require("./text_wog_169").say

local function prompt(e: api.Rename, dialog: api.RenameResult)
    if e.kind ~= "town" then return end
    dialog.hint = say("wog.169.hint")
    if e.owner == e.player then
        dialog.title = say("wog.169.line1", {name = e.name})
        dialog.prompt = say("wog.169.line2")
    end
end

return { onRename = prompt }
