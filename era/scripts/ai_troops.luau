--!strict
--@setting 0
--@option always
-- Mode 0 joins identical creatures. Mode 1 also upgrades the basic
-- stack for free, mode 2 charges for it. Add 4 to allow visible heroes.
local api = require("./api")
local function match(e:api.AILink,r:api.AILinkResult)
    if e.target==e.unit then
        r.join=true
    elseif e.upgrades>0 and e.target>=0 and (e.target==e.base or e.target==e.upgrade) then
        -- improve selects a promotion of the receiving stack. Otherwise
        -- only the creatures actually sent by the donor need upgrading.
        r.join,r.improve,r.pay=true,e.target==e.base,e.upgrades==2
    end
end
return {onAILink=match}
