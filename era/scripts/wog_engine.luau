--!strict
--@library
-- The options that WoG's own program reads (setup window, "Hard-Coded Options").
-- Without the module wog_options they have the values of the original's defaults.
local api = require("./api")

local option = table.freeze({
    normalDwellings=0, towers=1, leaveTroops=2, demolition=4, everyMap=5, gatherCreatures=7,
    gatherGuards=8, centaurs=9, rejoin=10, leaveArtifacts=902, noCheats=903,
})
local defaults = 3638

-- Bits 0 to 10 are the options of these numbers, bits 11 and 12 options 902 and 903.
local function on(number: number): boolean
    local bit = if number >= 902 then number - 902 + 11 else number
    return bit32.btest(api.profile.wog_options or defaults, bit32.lshift(1, bit))
end

return table.freeze({option=option, on=on})
