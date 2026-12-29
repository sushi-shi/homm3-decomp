--!strict
--@setting 0
-- Upgrade mode 0 only promote donations to the existing type, 1 promote
-- either side, 2 pay the price difference. Add 4 to allow visible heroes.
local api = require("./api")
local function transfer(e:api.AILink,r:api.AILinkResult)
    local keep=if e.level<=2 or (e.hero and e.last) then 1 else 0
    local available=e.count-keep
    if available<=0 then return end
    local free=-1
    for i=0,6 do
        local unit=e.targets[i]
        if unit<0 then
            if free<0 then free=i end
        elseif unit==e.unit or unit==e.upgrade or (e.upgrades>0 and unit==e.base) then
            r.unit=if unit==e.base then e.unit else unit
            r.count=math.min(2147483647-e.size[i],available)
            r.slot,r.pay=i,e.upgrades==2
            return
        end
    end
    if free>=0 then r.unit,r.count,r.slot=e.unit,available,free end
end
return {onAILink=transfer}
