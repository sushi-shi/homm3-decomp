--!strict
--@option ?
-- "necromancy limit raising skeletons.erm", lines 46 to 66: an army of 800
-- Skeletons and more grows by a tenth of its size in one battle, a very large
-- one by a twentieth.
local api = require("./api")

local function limit(e: api.SkeletonGain, r: api.SkeletonGainResult)
    local start,finish=0,0
    for i=0,6 do
        start+=e.start[i]
        finish+=e.finish[i]
    end
    if start<800 then return end
    local allowed=start//(if start<15000 then 10 else 20)
    local excess=finish-start-allowed
    -- Charge each newly raised creature at most once, in army slot order.
    -- A surviving stack that did not grow never pays for a different stack.
    for i=0,6 do
        if excess<=0 then break end
        local cut=math.min(excess,math.max(0,e.finish[i]-e.start[i]))
        r.remove[i]=cut
        excess-=cut
    end
end
return {onSkeletonGain=limit}
