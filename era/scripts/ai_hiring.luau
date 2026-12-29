--!strict
--@setting 0
-- Maximum number of roaming heroes after the free daily tavern draft.
local api=require("./api")
local function hire(e:api.AIRecruit,r:api.AIRecruitResult,setting:number)
    local limit=math.clamp(setting,0,e.limit)
    if e.day<=1 or limit==0 or e.count>limit then return end
    local best=if e.tavern[0]>=e.tavern[1] then 0 else 1
    if e.tavern[best]<0 or (e.count>=limit and e.tavern[best]<=e.worst) then return end
    r.slot,r.release=best,e.count==limit
end
return {onAIRecruit=hire}
