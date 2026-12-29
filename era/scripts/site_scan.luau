--!strict
--@library
-- Select at most four kinds in one map pass. The host interleaves their
-- entrances with every other participating rule in row order.
local api = require("./api")

local function only(stage: string, kinds: {number}): api.Handler<api.MapScan, api.MapScanResult>
    assert(#kinds > 0 and #kinds <= 4, "select one to four site kinds")
    return function(e: api.MapScan, r: api.MapScanResult, _: number)
        if e.stage ~= stage then return end
        r.count = #kinds
        for i, kind in kinds do r.kinds[i - 1] = kind end
    end
end

return { only = only }
