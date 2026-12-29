--!strict
--@setting 0
-- WoG 58. The shipped order menu hides sabotage. Enabling the original
-- assignments also restores theft at Basic and sabotage at Advanced.
local api = require("./api")

local function orders(e: api.SpyOrders, r: api.SpyOrdersResult, original: number)
    if e.scouting==0 then return end
    r.recruit = e.training and not e.trained
    if not e.trained then return end
    if e.waiting then
        r.send = if e.guard then e.home and e.scouting==3 and not e.occupied
                 else not e.home and e.revealed
        return
    end
    r.delay = math.clamp((if e.guard then 1 else 3)-e.elapsed,0,3)
    r.recall = e.home~=e.guard
    if r.recall or r.delay>0 or e.guard then return end
    r.operations[0] = true
    r.operations[1] = e.scouting>=2 or original==1
    r.operations[2] = r.operations[1]
    r.operations[3], r.operations[4] = e.scouting==3,e.scouting==3
    r.operations[5] = original==1 and e.scouting>=2
end

-- Preserve the actual tier assignments. The two rows for creature 92
-- execute in order. Creatures omitted by the script use their numeric id.
local other = {
    [118]=1,[119]=1,[138]=1,[139]=1,[143]=1,[112]=2,[127]=2,[140]=2,[141]=2,[142]=2,
    [115]=3,[123]=3,[173]=3,[114]=4,[129]=4,[137]=4,[144]=4,[170]=4,[171]=4,
    [113]=5,[125]=5,[136]=5,[169]=5,[120]=6,[121]=6,[172]=6,[130]=7,[131]=7,[168]=7,
    [91]=91,[92]=4,[102]=5,[103]=5,[104]=3,[105]=3,[106]=4,[107]=4,
}
local function tier(id: number): number
    if id<0 then return 1 end
    return other[id] or (if id<112 then (id%14)//2+1 else id)
end

local function run(e: api.SpyMission, r: api.SpyMissionResult)
    local reporting = e.action=="report"
    r.success = e.success
    r.attempts = e.attempts + (if reporting then 0 else 1)
    local score = e.fort*5-e.success*2+math.max(r.attempts-1,0)*16
    for i=0,4 do score += e.dice[i] end
    score -= if e.hero//16==e.town then 10 else e.town
    if e.guard then score += 30 end
    score = math.clamp(score,1,100)
    r.exposure = score
    local threshold = if reporting then 95 elseif e.action=="scroll" then 90-e.spellLevel*10 else 90
    if score>threshold then
        r.lost,r.attempts = true,0
        return
    end
    if reporting then
        r.report,r.resources = true,score<=80
    elseif e.action=="resource" then
        r.amount = math.min(e.available,(e.available//10+e.success*(if e.index==6 then 100 else 1))//2)
        if r.amount>0 then r.success+=1 end
    elseif e.action=="scroll" then
        r.steal = true
        r.success += 1
    elseif e.action=="garrison" then
        local killed = math.max(0,e.success-4)//tier(e.unit)
        r.amount = math.min(math.max(0,e.available-1),killed)
        if e.unit>=0 and killed>0 then r.success+=1 end
    elseif e.action=="dwelling" then
        r.amount = math.min(e.available,math.max(0,e.success-3)//(e.index+1))
        if r.amount>0 then r.success+=1 end
    elseif score<=60 then
        local b = e.building
        if b>=7 and b<=9 or b>=26 and b<=29 then b+=4
        elseif b==5 or b==10 or b==20 then b+=1 end
        if e.built[b] then
            r.demolish = b
            r.success += 1
        else
            r.retry = true
        end
    end
end

return {onSpyOrders=orders,onSpyMission=run}
