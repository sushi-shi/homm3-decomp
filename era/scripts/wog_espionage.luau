--!strict
--@setting 0
--@script 20
--@option 58
-- WoG 58. The shipped order menu offers theft from Advanced Scouting and hides
-- sabotage. Setting 1 follows the assignments written in the script's header:
-- theft from Basic and sabotage from Advanced.
local api = require("./api")
local menu = require("./spy_orders")
local reports = require("./spy_reports")
local scouting = require("./ids").skill.scouting

local function recruit(e: api.HeroLevel, r: api.HeroLevelResult)
    if e.phase == "enter" and e.ranks[scouting] > 0 and not e.trained then r.action = "recruit" end
end

-- Keep the mission's special rankings. The live creature tier covers
-- town troops and species added after the list in 20 WoG was written.
local other = {
    [118]=1,[119]=1,[138]=1,[139]=1,[143]=1,[112]=2,[127]=2,[140]=2,[141]=2,[142]=2,
    [115]=3,[123]=3,[173]=3,[114]=4,[129]=4,[137]=4,[144]=4,[170]=4,[171]=4,
    [113]=5,[125]=5,[136]=5,[169]=5,[120]=6,[121]=6,[172]=6,[130]=7,[131]=7,[168]=7,
}

-- Titan's Lightning Bolt has no level here, so its theft always fails.
local levels: {[number]: number} = {}
for level, list in {
    {0,3,5,15,27,31,32,35,37,41,42,43,46,53,54},
    {1,2,4,10,16,17,24,30,44,45,47,51,62,64},
    {11,12,13,14,20,21,25,28,33,34,39,49,52,60,61,63},
    {7,9,19,22,23,26,29,38,40,48,50,55,56,58,59,65},
    {6,8,18,36,66,67,68,69},
} do
    for _, spell in list do levels[spell] = level end
end

-- The higher, the more likely the spy is caught. The attempt itself is counted
-- before the roll, except for a report.
local function exposure(e: api.TownTarget, attempts: number): number
    local score = -e.success*2
    -- The third of the five is VR:T (line 365), which takes nothing from the game's numbers.
    for i=1,5 do score += (if i==3 then api.drawApart else api.draw)(1,21) end
    score += 5*e.fort
    if e.affiliation==e.town then score -= 10 end
    if e.guard then score += 30 end
    return math.clamp(score+math.max(attempts-1,0)*16,1,100)
end

local caught: {[string]: number} = {report=158047,resource=158048,scroll=158086,garrison=158049,dwelling=158050,sabotage=158059}

local function run(e: api.TownTarget, r: api.TownOutcome)
    r.success,r.attempts,r.slot,r.demolish = e.success,e.attempts,-1,-1
    local building = 0
    if e.action=="sabotage" then
        building = api.draw(0,32)
        if building>=7 and building<=9 or building>=26 and building<=29 then building+=4
        elseif building==5 or building==10 or building==20 then building+=1 end
    end
    if e.action~="report" then r.attempts = math.min(1000000, e.attempts+1) end
    local score = exposure(e,r.attempts)
    r.exposure = score
    -- The slot is drawn even when the spy is caught.
    if e.action=="garrison" then r.slot = api.draw(0,6) end
    local threshold = if e.action=="report" then 95
        elseif e.action=="scroll" then (if levels[e.spell] then 90-levels[e.spell]*10 else 0)
        else 90
    if score>threshold then
        r.lost,r.attempts,r.note = true,0,caught[e.action]
        return
    end
    if e.action=="report" then
        r.resources = score<=80
    elseif e.action=="resource" then
        r.amount = math.min(e.available,(e.available//10+e.success*(if e.index==6 then 100 else 1))//2)
        r.note = if e.available==0 then 158052 elseif r.amount==0 then 158051 else 158053
        if r.amount>0 then r.success+=1 end
    elseif e.action=="scroll" then
        r.success,r.note = e.success+1,158087
    elseif e.action=="garrison" then
        local unit,count = e.units[r.slot],e.counts[r.slot]
        local rank = other[unit] or e.tiers[r.slot]
        if unit<0 or count==0 then
            r.note = 158058
            return
        end
        -- A real garrison always keeps one defender.
        r.left = count
        if rank<=0 then return end
        r.amount = math.min(count-1,math.max(0,e.success-4)//rank)
        if r.amount>0 then
            r.left,r.success,r.note = count-r.amount,e.success+1,158057
        end
    elseif e.action=="dwelling" then
        if e.available==0 then
            r.note = 158055
            return
        end
        r.amount = math.min(e.available,math.max(0,e.success-3)//(e.index+1))
        r.note = if r.amount>0 then 158054 else 158056
        if r.amount>0 then r.success+=1 end
    elseif e.action=="sabotage" then
        if score>60 then
            r.note = 158060
        elseif e.built[building] then
            r.demolish,r.success,r.note = building,e.success+1,158061
        else
            r.retry,r.note = true,158062
        end
    end
end

-- The mission was authorized against this target before its inventory
-- became visible. A sabotage retry picks a new building, but it is still
-- one attempt. A failed operation never commits an intermediate result.
local function assignment(e: api.HeroAssignment, r: api.HeroAssignmentResult, setting: number)
    if e.stage == "resolve" then
        for _ = 1, 21 do
            r.outcome.retry = false
            run(e.target, r.outcome)
            if not r.outcome.retry then break end
        end
        reports.receipt(e, r)
    elseif e.stage == "survey" then
        reports.page(e, r)
    else
        menu.order(e, r, setting)
    end
end

return {
    onHeroLevel = api.at(570, recruit),
    onHeroCommand = api.at(340, menu.click),
    onHeroAssignment = assignment,
}
