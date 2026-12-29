--!strict
--@setting 1
-- WoG 38. Set to 2 for Tougher Karmic Battles.
local api = require("./api")
local conf = require("./difficulty_options")
local rules = require("./karmic")

local function karma(e:api.Karma,r:api.KarmaResult,setting:number)
    rules.run(e,r,if bit32.btest(conf.guards(e.options),16) then 2 else setting)
end

return {onKarma=karma}
