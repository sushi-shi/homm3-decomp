--!strict
-- WoG 32. The stones can move one entire stack or recruit a town's stock.
local api = require("./api")
local names = require("./visits").unit

local function register(e: api.Landmark,r: api.LandmarkResult)
    if e.id==21 then r.name,r.hint="Summoning Stones","Summon one type of creature per day from an owned town." end
end
local function visit(e: api.Visit,r: api.VisitResult)
    if e.site~=21 then return end
    if e.state[0]==e.day then r.prompt="These stones have already been used today."; return end
    if e.phase==0 and e.human then
        r.prompt,r.action,r.phase="Where should the summoned troops come from?","menu",1
        r.choices[0],r.choices[1]="Town dwellings","Town garrison"
    else
        r.action,r.phase="summon",if e.human and e.choice==1 then 1 else 0
    end
end

local function order(e: api.TownOrders,r: api.TownOrdersResult)
    for i=6,0,-1 do
        local t=e.offers[i]
        if t.unit<0 or t.count==0 then continue end
        local canPay=true
        for k=0,6 do if t.price[k]>e.funds[k] then canPay=false end end
        local name=names[t.unit] or tostring(t.unit)
        local label=tostring(t.count).." "..name
        if not e.garrison then label..="  "..tostring(t.price[6]).." gold" end
        r.labels[i]=label
        if not e.human and canPay and e.capacity[i] then r.selected=i; return end
        if e.choice~=i then continue end
        if not e.capacity[i] then r.message="Make space in your army first."
        elseif not canPay then r.message="You do not have enough resources."
        else r.selected=i end
    end
end

return {onLandmark=register,onVisit=visit,onTownOrders=order}
