--!strict
--@setting 100
--@script 78
--@option 195[100]
-- WoG 195 with the replacement frequency in percent.
local api = require("./api")
local passes = require("./wogify_passes")

local function convert(e: api.ConversionPass, r: api.ConversionPassResult, frequency: number)
    passes.fill(e, r, frequency)
end

return {onConversionPass = convert}
