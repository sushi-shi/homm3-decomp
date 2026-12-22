--!strict
--@library
-- Neutral units, stack sizes, guarded towns, banks, mines and events.
-- The Difficulty Mod replaces the combat scaling and size tables.
local api = require("./api")
local conf = require("./difficulty_options")
local ranks = {14,7,5,4,3}
local intervals = {0,42,28,21,14,10,3,1}
local expRate = {0,7,5,4,3,1,1}
local increase = {10,13,15,20,25,30}
local factor = {3,3,3,4,4,5}
local bonus = {
    {20,18,15,12,8,6,5,3}, {30,25,20,15,10,8,6,4}, {40,35,30,25,20,15,10,8},
    {70,55,50,45,40,30,20,12}, {120,80,70,60,50,40,30,20}, {180,120,105,90,75,60,45,30},
}
local captain = {
    {2,2,50},{3,6,50},{3,8,75},{4,12,100},{7,30,200},{10,60,400},
}
local powers = {
    {13,2,0,8,9,4},{5,0,11,10,8,4},{5,2,11,9,8,4},
    {14,5,7,0,10,4},{2,1,9,3,12,4},{13,0,1,8,9,13},
    {2,0,1,9,13,4},{7,1,6,11,10,4},{14,5,13,6,11,3},
}
local specific: {[number]: {number}} = {
    [56]={28,3}, [57]={28,3}, [36]={36,2}, [37]={36,2}, [52]={36,2},
    [53]={36,2}, [91]={36,2}, [173]={36,2}, [112]={28,3}, [127]={28,3},
    [114]={29,1}, [129]={29,2}, [130]={29,1}, [131]={29,2}, [60]={28,3},
    [61]={28,3}, [159]={28,3}, [68]={28,3}, [69]={28,3},
}
local encounters: {[number]: boolean} = {}
for _,k in {54,20,24,85,86,25,17,16,84,49,33,5,98,6,26} do encounters[k]=true end
local banks: {[number]: boolean} = {[24]=true,[85]=true,[25]=true,[16]=true,[84]=true}

local function wild(e: api.WildStack,r: api.WildStackResult,level: number,options: number)
    if options>=0 and bit32.btest(options,8) and e.mood>0 then r.mood=math.min(10,e.mood+1+e.roll%3) end
    if e.locked or e.mood==0 or e.count>=3800 or level<1 or e.tier<0 then return end
    local index=if e.tier>=6 and e.strong then 8 else math.min(7,e.tier+1)
    local jitter=if options<0 then e.roll%5 elseif bit32.btest(options,16) then e.roll%11-4 else 0
    r.count=math.clamp(e.count+bonus[level][index]+jitter,1,4095)
end

local function commander(e: api.GuardForce,r: api.GuardForceResult,preset: number)
    local week=math.max(1,math.floor((e.day-1)/7))
    local b=captain[preset]
    r.commander=true
    r.attack,r.defense=6+b[1]*week,6+b[1]*week
    r.health,r.high=50+b[3]*week,9+b[2]*week
    r.low,r.speed=math.floor(r.high/2),6+math.floor(week/3)
    for i=1,math.min(6,1+math.floor(week/3)) do
        r.abilities=bit32.bor(r.abilities,2^powers[e.unit-182][i])
    end
end

local function force(e: api.GuardForce,r: api.GuardForceResult,flags: number,options: number)
    local modified=options>=0
    local level=if modified then math.min(6,bit32.band(options,7)) else 0
    local chamber=e.object==63 and e.subtype==15
    local guarded=e.side==1 and e.neutral and (encounters[e.object] or chamber
        or (e.object==63 and (e.subtype==0 or e.subtype==57)) or (e.object==53 and e.subtype==7))
    if e.unit>=174 and e.unit<=191 then
        if e.unit>=183 and guarded and banks[e.object] and e.human and bit32.btest(flags,8) then
            commander(e,r,math.min(level,5)+1)
        end
        return
    end
    local rate=if not modified or level==0 then ranks[e.difficulty+1] else expRate[level+1]
    local base=math.floor((e.day-1)/rate)
    if guarded and bit32.btest(flags,2) then
        if level==6 then r.rank=10
        elseif e.human and not chamber then
            r.rank=math.clamp(math.floor(base/(1+math.floor(math.max(0,e.tier)/2))),0,
                math.clamp(e.heroLevel+e.difficulty,1,10))
        end
    end
    if modified and e.ai and bit32.btest(conf.guards(e.options),1024) then
        r.rank=if level==6 then 10 else math.min(10,base)
    end
    if not bit32.btest(flags,1) or not e.human then return end
    if modified then
        local scaleAI=e.ai and bit32.btest(options,64)
        local bonusAI=e.ai and bit32.btest(conf.ai(e.options),1024)
        if not guarded and not scaleAI and not bonusAI then return end
        local interval=if scaleAI or guarded then intervals[level+1] else 0
        local delta=if interval>0 then 1+math.floor(e.day/interval) else 0
        local extra=if guarded or bonusAI then math.min(10,bit32.extract(options,7,4)) else 0
        r.attack,r.defense=delta+extra,delta+extra
        r.health=math.min(2147483647,math.floor(math.floor(e.health*(100+5*delta)/100)*(100+5*extra)/100))
        if bit32.btest(options,32) and interval>0 and (e.unit<145 or e.unit>149) then
            if (e.day>=85 and interval>=14 and interval<=21) or (e.day>=57 and interval<=7) then r.speed=1 end
            if e.day>=169 and interval<=3 then r.speed+=1 end
        end
    elseif guarded then
        local delta=math.floor(e.day/4)+1
        r.attack,r.defense=delta,delta
        r.health=math.min(2147483647,e.health+math.floor(e.health/15)*delta)
        r.bless,r.precision=e.living,e.shooter
        local cast=specific[e.unit]
        if cast then r.extra,r.mastery=cast[1],cast[2] end
        r.mind=e.tier==6
        r.fire=(r.mind and e.faction==3) or e.unit==153
    end
end

local function growth(e: api.GuardGrowth,r: api.GuardGrowthResult,level: number)
    local preset=math.min(level,5)+1
    local newStack=false
    for i=0,6 do
        local original,stack=e.guards[i],r.guards[i]
        local count,unit=original.count,original.unit
        local draw=e.roll[i]
        if e.kind=="town" then
            if count>0 then
                stack.count=math.min(2147483647,count+math.clamp(math.floor(count*increase[preset]/100),1,500000))
            elseif not newStack and e.base[i]>=0 and e.growth[i]>0 then
                stack.unit=e.base[i]
                stack.count=math.clamp(math.floor(e.growth[i]*factor[preset]/2),1,500000)
                newStack=true
            end
            if draw%10==0 and stack.count>0 and e.upgraded[i]>=0 then stack.unit=e.upgraded[i] end
        elseif e.kind=="event" then
            if unit>=0 then stack.count=math.min(2147483647,count+math.max(1,math.floor(count/10))) end
        elseif e.kind=="mine" then
            if e.ai and i>0 then stack.unit,stack.count=-1,0
            else
                stack.unit=if e.ai or not e.expanded then 70 else 159
                local n=math.max(50,count)
                stack.count=math.min(2147483647,math.max(n+1,math.floor(n*(101+draw%3)/100))+1+math.floor(draw/3)%3)
            end
        else
            if count<=0 then
                local first=if r.guards[0].count>0 then r.guards[0] else r.guards[1]
                if first.unit>=0 and first.count>0 then
                    if i==6 then
                        if e.commander>=0 then stack.unit,stack.count=e.commander,1 end
                    else
                        stack.unit,stack.count=first.unit,math.min(500000,math.floor(first.count/2)+1)
                    end
                end
            elseif unit<174 or unit>191 then
                stack.count=math.min(500000,count+math.max(1,math.floor(count*increase[preset]/100)))
            end
            local funds=e.rewards[i]
            if funds>0 then
                local add=math.max(if e.week%3==0 then 1 else 0,math.floor(funds/10))
                r.rewards[i]=math.min(2147483647,funds+add)
            end
        end
    end
    if e.kind=="bank" and e.week%3==0 and e.troops>0 and e.troops<127 then r.troops+=1 end
end

local function refill(e: api.Replenish,r: api.ReplenishResult)
    if e.kind=="chamber" then
        if not e.empty then r.timer=math.min(1000000,e.timer+(if e.monday then 1 else 0))
        else r.timer=math.max(0,e.timer-1); r.reset=e.timer==1 end
        return
    end
    if not e.empty then return end
    r.timer=if e.timer>0 then e.timer-1 else 27
    if r.timer>0 then return end
    r.reset=true
    if e.kind=="utopia" then
        local units={134,135,133,132,151,155}
        local counts={3,2,2,1,3,3}
        if e.enhanced then units[5],units[6],counts[5],counts[6]=154,196,4,1 end
        for i=1,if e.expanded then 6 else 4 do
            r.guards[i-1].unit,r.guards[i-1].count=units[i],counts[i]
        end
        r.loot,r.quality,r.artifacts=70000,4,7
    elseif e.kind=="crypt" then
        for i,unit in {57,59,60,62,63,64} do
            r.guards[i-1].unit=unit
            r.guards[i-1].count=({20,20,20,10,6,3})[i]
        end
        r.loot,r.quality,r.artifacts=6000,2,2
    end
end

return table.freeze({bonus=bonus, wild=wild, force=force, growth=growth, refill=refill})
