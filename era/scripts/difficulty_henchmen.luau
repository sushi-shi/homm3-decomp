--!strict
-- Difficulty Mod. Changes take effect only when accepted.
local api = require("./api")
local names = {"Base battle experience","Random battle experience","Hero experience %",
    "Per hero level","Daily experience","AI gain %","Stack experience","Free banner","Revive anywhere"}
local function display(e: api.HenchOptions, r: api.HenchOptionsResult)
    local s,i,v = r.settings,e.option,e.value
    if not e.settings.enhanced then return end
    local limits = {s.maximum,s.maximum,100,1000,1000,1000}
    if i>=0 and i<6 then
        r.maximum=limits[i+1]
        if v>=0 then
            v=math.min(v,r.maximum)
            if i==0 then s.base=v elseif i==1 then s.random=v elseif i==2 then s.battlePercent=v
            elseif i==3 then s.level=v elseif i==4 then s.daily=v else s.ai=v end
        end
    elseif i==6 then
        s.ranks=not s.ranks
        s.banners=s.ranks
        if not s.ranks then s.free=false end
    elseif i==7 and s.ranks then s.free=not s.free
    elseif i==8 then s.revive=not s.revive end
    local values = {s.base,s.random,s.battlePercent,s.level,s.daily,s.ai}
    for j,value in values do r.labels[j-1]=names[j].."  "..tostring(value) end
    for j,enabled in {s.ranks,s.free,s.revive} do
        r.labels[j+5]=names[j+6]..(if enabled then "  on" else "  off")
    end
end
return {onHenchOptions=display}
