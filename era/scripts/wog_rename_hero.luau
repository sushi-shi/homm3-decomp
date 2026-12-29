--!strict
--@script 187
--@option everywhere 187
-- WoG 187. A click on the name of your own hero renames them.
local api = require("./api")
local say = require("./text_wog_187").say

local function prompt(e: api.Rename, dialog: api.RenameResult)
    if e.kind == "hero" and e.owner == e.player then
        dialog.title = say("wog.187.line1", {name = e.name})
        dialog.prompt = say("wog.187.line2")
    end
end

return { onRename = prompt }
