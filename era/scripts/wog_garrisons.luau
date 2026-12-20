--!strict
--@setting 2
-- WoG 42. A pass has two flanking stacks and five ranks of shooters.
local api = require("./api")

local guards: {[number]: {{number}}} = {
    [0] = {{65,1,64,2},{61,6,64,2},{63,2,64,2},{65,1,57,13},{159,13,141,6}},
    [1] = {{136,1,193,1},{136,1,142,8},{193,1,195,1}},
    [2] = {{3,4,2,9},{9,1,8,3},{19,3,18,6},{137,3,137,5},{169,1,169,1},{21,3,18,6},{5,3,2,9},{9,3,7,3},{192,3,15,12}},
    [3] = {{173,5,29,6},{35,2,34,3},{170,2,170,2},{127,3,123,5},{31,12,35,1},{38,1,29,6},{37,1,29,6}},
    [4] = {{101,5,100,8},{105,6,101,5},{108,1,100,7},{101,6,103,1}},
    [5] = {{89,4,88,6},{-1,0,95,1},{89,4,94,1},{92,1,89,5},{88,7,91,1}},
    [6] = {{75,3,74,5},{77,2,76,3},{77,2,75,3},{73,5,75,3},{76,3,78,1},{75,3,71,14}},
    [7] = {{45,4,44,6},{171,2,171,2},{53,1,45,3},{49,5,44,7}},
}

local function garrison(e: api.Garrison, r: api.GarrisonResult, density: number)
    local size = math.clamp(e.width//36,1,7)
    r.reset = e.ordinal >= size+5
    if density < 1 or e.ordinal < (if density==1 then size+5 elseif density==2 then size+2 else 1) then return end
    r.subtype = (if e.vertical then 3 else 0) + (if e.anti then 1 else 0)
    local options = guards[e.terrain]
    for i=0,#options-1 do
        local group = options[1+(e.roll+i)%#options]
        if e.expanded or (group[1]<145 and group[3]<145) then
            r.wings, r.flanks, r.center, r.line = group[1], group[2], group[3], group[4]
            r.spawn = true
            return
        end
    end
end

local function growth(e: api.GarrisonWeek, r: api.GarrisonWeekResult)
    for i=0,6 do
        if e.count[i]>0 then r.add[i] = math.max(1,e.count[i]//20) end
    end
end

local rocks = {84,75,21,75,66,75,84,79}
local function fight(e: api.GarrisonFight, r: api.GarrisonFightResult)
    if e.round==0 then
        for i,hex in {10,13,30,44,47,61,64,78,81,95,112,115,129,132,146,149,166,180,183} do
            r.rocks[i-1].id, r.rocks[i-1].hex = rocks[e.terrain+1],hex
        end
        for row=0,10 do
            r.mines[2*row], r.mines[2*row+1] = row*17+14,row*17+15
        end
        return
    end
    r.forget = true
    if e.terrain==1 or e.terrain==4 then r.sand = true
    elseif e.round%2==1 then
        if e.terrain==7 then
            for i,h in {45,46,79,97,98,113,147,148,181,182} do r.walls[i-1] = h end
        elseif e.terrain==3 then
            for i,h in {29,79,131,181} do r.cold[i-1] = h end
        else
            for i,h in {43,179,114} do r.fields[i-1] = h end
        end
    end
end

local treasures = {7,8,13,14,19,20,25,26,56,60,61,64,49,69,94,95}
local function spoils(e: api.GarrisonLoot, r: api.GarrisonLootResult)
    local odds = e.roll
    local outcome = 1+odds[0]%5
    local function resource(x: number): number
        return if x%7==6 then 7 else x%7
    end
    local first = resource(odds[1])
    local qty = if first==0 or first==2 then 5+odds[2]%4 else 2+odds[2]%3
    r.funds[first] = if outcome<3 and odds[3]%2==0 then qty*2 else qty
    if outcome==3 then
        local second = resource(odds[4])
        r.funds[second] += if second==0 or second==2 then 3+odds[5]%5 else 2+odds[5]%3
    elseif outcome==4 then
        r.artifact = treasures[1+odds[7]%#treasures]
    end
    r.gold = (625+odds[6]%626) * (if outcome<3 and odds[3]%2==1 then 2 else 1)
end

return {onGarrison=garrison, onGarrisonWeek=growth, onGarrisonFight=fight, onGarrisonLoot=spoils}
