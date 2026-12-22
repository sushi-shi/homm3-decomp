--!strict
--@library
local api=require("./api")
local conf=require("./difficulty_options")
local rules=require("./neutral")
local karmic=require("./karmic")
local has=bit32.btest

local function week(e:api.ChallengeWeek,r:api.ChallengeWeekResult)
    local s=conf.guards(e.options)
    local first=e.options.day==1
    r.banks=first and has(s,512) and conf.scale()>0
    r.upgrade=not first and has(s,64)
    r.armies=has(s,4) or (if first then has(s,8+256) else has(s,3+64))
end

local ceilings={40000,30000,25000,20000,16000,12000,10000,10000}
local growth={10,5,4,3,2,1,1,1}
local function stack(e:api.StackGrowth,r:api.StackGrowthResult)
    local s,day=conf.guards(e.options),e.options.day
    local n=math.min(4000,e.count)
    r.unit=e.unit
    if day==1 then
        if has(s,8) then n=math.min(4000,2*n) end
        if has(s,256) and not e.custom and n>1 and e.tier<5 and e.higher>=0 and e.mood~=10 then
            r.unit=e.higher
        end
    else
        if has(s,64) and e.canUpgrade and e.roll==1 and e.upgrade>=0 and e.unit<=118 then
            r.unit=e.upgrade
        end
        if has(s,1) then n=math.min(4000,n+n*5//100) end
        if has(s,2) then n=math.min(4000,n+n*growth[e.tier+1]//100) end
    end
    r.count=n
    -- The map has a twelve-bit counter. Extra monsters enter the battle
    -- at deployment and the original stack stays representable on disk.
    if n==4000 and has(s,4) and api.profile.mixed_neutrals==nil then
        local reached=if e.capDay>0 then math.min(day,e.capDay) else day
        local weeks=math.min(48,(day-reached)//7)
        local stage=1+bit32.extract(s,13,2)
        local limit=ceilings[e.tier+1]*stage//2
        r.capDay=reached
        r.extra=math.max(0,math.min(limit,math.floor(4000*1.1^weeks))-4000)
    end
end

local function bank(e:api.BankGrowth,r:api.BankGrowthResult)
    local size=conf.scale()
    if size==0 or not has(conf.guards(e.options),512) then return end
    local slots=0
    for i=0,6 do if e.tiers[i]>=0 then slots+=1 end end
    if slots==0 then return end
    local carry=0
    for i=0,6 do
        local tier=e.tiers[i]
        if tier<0 then continue end
        carry+=rules.bonus[size][tier+1]
        r.extra[i],carry=carry//slots,carry%slots
    end
end

local function leader(e:api.NeutralLeader,r:api.NeutralLeaderResult)
    if not api.profile.wog_random_hero and has(conf.guards(e.options),32) then
        r.lead=e.human and e.wandering and e.vacant and e.roll<25
    end
end

local function karma(e:api.Karma,r:api.KarmaResult)
    if not api.profile.wog_karmic_battles and has(conf.guards(e.options),16) then
        karmic.run(e,r,2)
    end
end

return {week=week,stack=stack,bank=bank,leader=leader,karma=karma}
