--!strict
--@setting 0
-- Optional 2.306 view example. 0 original troop estimate, 1 exact original
-- count, 2 exact mixed roster. Map hints stay fuzzy.
local api = require("./api")
local f = require("./framework")

local function view(e:api.MixView,r:api.MixViewResult,setting:number)
    if e.hint or r.hide then return end
    r.exact,r.single=setting~=0,setting~=2
    if r.single then
        local count=math.clamp(e.count*e.scale//100,1,2147483647)
        r.text=(if r.exact then tostring(count) else f.fuzzy(count,"words")).." "..e.name
    else
        local lines={"{"..e.name.."}",""}
        for i=0,6 do
            if e.counts[i]>0 then table.insert(lines,tostring(e.counts[i]).." "..e.names[i]) end
        end
        r.text=table.concat(lines,"\n")
    end
end

return {onMixView=view}
