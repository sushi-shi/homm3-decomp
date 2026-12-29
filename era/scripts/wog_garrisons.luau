--!strict
--@setting 0
--@script 36
--@option 42
-- WoG 42 (36 wog - garrisons.erm). Two flanking stacks and five ranks of shooters.
local api = require("./api")
local box = require("./box")
local say = require("./text_wog_36").say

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

-- Line 808. The answer becomes the setting of this module for the map.
local function ask(e: api.GarrisonPlan, r: api.GarrisonPlanResult)
    local rows = {}
    for i = 0, 3 do rows[i+1] = say("wog.42." .. i) end
    box.radio(r.box, say("wog.42.title"), rows, e.last)
end

-- The script counts every place that would fit a garrison. It builds on the
-- count from "first" on and starts over when the count reaches size + 5.
local function site(e: api.PassSite, r: api.PassSiteResult, density: number)
    local size = math.clamp(e.width//36,1,7)
    local first = if density==1 then size+5 elseif density==2 then size+2 else 1
    r.build = density >= 1 and e.ordinal >= first
    r.reset = e.ordinal == size+5
    -- Drawn for every fitting place, built on or not.
    r.antiMagic = api.draw(0,2)==2
end

-- Every list draws, whichever terrain the garrison stands on.
local function garrison(e: api.Garrison, r: api.GarrisonResult)
    local group = guards[0][1]
    for terrain=0,7 do
        local pick = guards[terrain][api.draw(1,#guards[terrain])]
        if terrain==e.terrain then group = pick end
    end
    r.wings, r.flanks, r.center, r.line = group[1], group[2], group[3], group[4]
end

local function growth(e: api.GarrisonWeek, r: api.GarrisonWeekResult)
    for i=0,6 do
        if e.count[i]>0 then r.add[i] = math.max(1,e.count[i]//20) end
    end
end

local rocks = {84,75,21,75,66,75,84,79}
local function field(e: api.GarrisonField, r: api.GarrisonFieldResult)
    for i,hex in {10,13,30,44,47,61,64,78,81,95,112,115,129,132,146,149,166,180,183} do
        r.rocks[i-1].id, r.rocks[i-1].hex = rocks[e.terrain+1],hex
    end
end

-- {hex, mastery}. The three hexes of a field are checked for a living stack.
local fires = {{45,3},{46,3},{79,1},{97,3},{98,1},{113,1},{147,3},{148,3},{181,1},{182,1}}
local rings = {{29,3},{79,3},{131,1},{181,1}}
local fields = {{43,27,9},{179,163,145},{114,98,80}}

-- Round 0 is the first round of the battle.
local function fight(e: api.GarrisonFight, r: api.GarrisonFightResult)
    if e.round==0 then
        for row=0,10 do
            r.mines[2*row], r.mines[2*row+1] = row*17+14,row*17+15
        end
        return
    end
    if e.terrain==1 or e.terrain==4 then r.sand = 32 end
    if e.round%2==1 then
        if e.terrain==7 then
            for i,v in fires do r.walls[i-1].hex, r.walls[i-1].mastery = v[1],v[2] end
        elseif e.terrain==3 then
            for i,v in rings do r.cold[i-1].hex, r.cold[i-1].mastery = v[1],v[2] end
        elseif e.terrain~=1 and e.terrain~=4 then
            for i,v in fields do
                for k,hex in v do r.fields[3*(i-1)+k-1] = hex end
            end
        end
    end
    r.forget = true
end

local treasures = {7,8,13,14,19,20,25,26,56,60,61,64,49,69,94,95}
-- Outcomes 1 and 2 double the resource or the gold, 3 adds a second
-- resource, 4 an artifact and 5 nothing. Gold is replaced by mithril.
local function resource(low: number, high: number): (number, number)
    local kind = api.draw(0,6)
    if kind==6 then kind = 7 end
    local count = api.draw(2,4)
    if kind==0 or kind==2 then count = api.draw(low,high) end
    return kind, count
end

local function spoils(e: api.GarrisonLoot, r: api.GarrisonLootResult)
    local outcome = api.draw(1,5)
    r.first, r.firstCount = resource(5,8)
    local double = api.draw(0,1)
    if outcome<3 and double==0 then r.firstCount *= 2 end
    if outcome==3 then r.second, r.secondCount = resource(3,7) end
    r.gold = 625+api.draw(0,625)
    if outcome<3 and double==1 then r.gold *= 2 end
    local artifact = api.draw(1,16)
    if outcome==4 then r.artifact = treasures[artifact] end
    r.message = say("wog.42.award")
end

return {onGarrisonPlan=ask, onPassSite=site, onGarrison=garrison, onGarrisonWeek=growth, onGarrisonField=field,
    onGarrisonFight=fight, onGarrisonLoot=spoils}
