--!strict
-- WoG 45. Town investment remains with the town after a change of owner.
local api = require("./api")

local defaults = {5,4,5,1,1,3,4,3,1}
local function special(e: api.TownExpansion): number
    for _,resource in {1,3,4,5} do
        if e.price[resource]>0 then return resource end
    end
    return -1
end

local function invest(e: api.TownExpansion, r: api.TownExpansionResult)
    if e.locked then
        r.message = "This town has already expanded today."
        return
    end
    local hall = e.slot==-1
    if e.ai then
        if e.roll>150 or (e.roll<=50)~=hall then return end
        r.lock = true
    end
    if not e.built then
        r.message = if hall then "Build a City Hall or Capitol first." else "This dwelling needs an upgrade first."
        return
    end

    r.increase = if hall then 1000 else math.clamp((e.growth+1)//2,1,10)
    r.lock = true
    if e.ai then return end

    local rare = special(e)
    if hall then
        local n = 5+e.issued//1000
        r.cost[6] = 1000*n
        if e.mithril then
            r.cost[7] = n
        else
            r.cost[0],r.cost[2] = n,n
            r.cost[if rare>=0 then rare else defaults[e.town+1]] = n
        end
    else
        local multiple = e.issued//r.increase+1
        for _,id in {0,2} do
            r.cost[id] = if e.price[id]<5 then 5*multiple else e.price[id]
        end
        local factor = 5*r.increase
        -- The host supplies the permanent price, including on discount days.
        r.cost[6] = e.price[6]*factor*multiple//100*100
        if rare>0 then r.cost[rare] = e.price[rare]*factor end
    end
end

return {onTownExpansion=invest}
