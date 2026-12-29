--!strict
--@script 53
--@option 183
-- WoG 183. A visitor can write a new text on a sign, and a right click shows a sign again that
-- the player has already read.
local api = require("./api")
local say = require("./text_wog_53").say

local function sign(_: api.SignPost, r: api.SignPostResult)
    r.ask = say(125031)
    r.title = say(125032)
end

return { onSignPost = sign }
