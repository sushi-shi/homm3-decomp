--!strict
--@library
local api = require("./api")
local ranks = require("./ac_rates").value
local object = require("./ids").object
local workshop = require("./ac_workshop")

local function visit(e: api.CareerVisit,r: api.CareerVisitResult)
    local h=e.leader
    local rank=h.career.skills[21]
    if rank<1 then return end
    local chance=({25,28,33,35,40})[rank]+(if h.specialty==21 then 15 else 0)
    if e.roll<chance then
        -- AC_Function_132 draws the extra stat independently of the
        -- player's choice at an Arena or either School.
        if e.object==object.arena or e.object==object.schoolOfWar then r.stat=e.choice%2
        elseif e.object==object.schoolOfMagic then r.stat=2+e.choice%2
        elseif e.object==object.libraryOfEnlightenment then r.stat=e.choice
        else r.stat=e.stat end
        r.extra=1
        r.text="{Learning}\nYou gained one more point of "..({"Attack","Defense","Spell Power","Knowledge"})[r.stat+1].."."
    end
end

local growth={
    {6,4,3,2,1,0,0},
    {9,5,4,3,2,1,0},
    {14,6,5,4,3,2,1},
    {20,10,6,5,4,3,1},
    {25,15,10,8,6,4,2},
}
local function noble(e: api.Nobility,r: api.NobilityResult)
    local h=e.leader
    local rank=h.career.skills[5]
    if e.enemy then
        if h.career.path~=4 or h.career.level<4 then return end
        local grand=h.career.level==5
        local troops=if grand then {80,40,35,30,25,15,4} else {40,30,25,20,15,10,2}
        r.plunder=true
        r.gold=if grand then 15000 else 8000
        for i=0,6 do if e.units[i]>=0 then r.bonus[i]=troops[i+1] end end
        r.text="{Town plunder}\nYour Adventurer collected "..r.gold.." gold and brought new recruits to the town."
        return
    end
    if e.week==e.last or rank<1 then return end
    local count=0
    local factor=if h.specialty==5 then 100+3*h.level else 100
    for i=0,6 do
        if e.units[i]<0 then continue end
        local n=growth[rank][i+1]*factor//100
        if h.worn[68] then
            n+=6-i
            if h.worn[66] and h.worn[67] then n+=math.max(1,6-i) end
        end
        r.bonus[i]=n
        count+=n
    end
    if count>0 then
        r.text="{Nobility}\n"..count.." additional creatures are available to recruit this week."
    end
end

local function attract(e: api.SkillLoot,r: api.SkillLootResult,flags: number)
    local h=e.leader
    local n=h.career.skills[4]
    if n==0 then return end
    local chance,extra,price=ranks[4][n],4,100
    local set=h.worn[66] and h.worn[67] and h.worn[68]
    if h.worn[66] then price-=if set then 30 else 15 end
    if h.worn[67] then chance+=if set then 20 else 10 end
    if h.worn[68] then extra+=if set then 4 else 2 end
    if h.specialty==4 then
        chance+=1+h.level//4
        extra+=1+h.level//10
        price-=1+h.level//2
    end
    if e.roll[0]%101>chance then return end
    -- Repeatedly drawing army slots until one qualifies selects uniformly
    -- among eligible stacks. A lone survivor cannot attract reinforcements.
    local slots: {number}={}
    for i=0,6 do
        local t=e.troops[i]
        if t.unit>=0 and t.price>0 and t.count>=2 then table.insert(slots,i) end
    end
    if #slots==0 then return end
    local slot=slots[1+e.roll[1]%#slots]
    local t=e.troops[slot]
    local count=math.clamp(t.count*(2+e.roll[2]%(1+extra))//100,1,1000)
    local material=e.materials[slot]
    local units=material.units*count*price//100
    if t.level<=4 and count<=1 then count=2+e.roll[3]%3 end
    if t.level<=3 and count<=2 then count=3+(e.roll[3]//3)%4 end
    if t.level<=1 and count<=5 then count=5+(e.roll[3]//12)%6 end
    -- Classic Diplomacy changes the gold price only. The original applies
    -- discounts after rounding the gold markup, also to the rare resource.
    local markup=if bit32.btest(flags,256) then 250 else 200
    local gold=(t.price*count*markup//100)*price//100
    if gold>2147483647 or units>2147483647 or units<0 then return end
    r.recruit=slot
    r.count=count
    r.cost[6]=math.max(1,gold)
    r.cost[material.resource]=units
    r.compensation=1500
end

local function rescue(e: api.SkillLoot,r: api.SkillLootResult)
    local h=e.leader
    local rank=h.career.skills[27]
    local specialist=h.specialty==27
    local tent=if h.worn[6] and rank>0 then (if specialist and h.level>=20 then 2 else 1) else 0
    local attempts=tent+(if h.career.path==6 then 1 else 0)
    if attempts==0 then return end
    local _,efficiency=workshop.shots(h,e.plan)
    for attempt=1,attempts do
        -- Improved_FirstAid_Bonus gives a Druid a separate Expert pass
        -- even without a tent. Master and Grandmaster raise the multiplier.
        local skill=if attempt>tent then math.max(rank,3) else rank
        local factor=1+skill+(if h.worn[5] then 1 else 0)+(if specialist then 1 else 0)
        local roll=e.roll[7+attempt]
        local pool=(5+roll%36+2*h.level)*factor*efficiency//100
        if e.plan.levels[7]==3 then pool*=2 end
        for step=0,6 do
            local slot=(roll//36+step)%7
            local lost=e.lost[slot]-r.restore[slot]
            local hp=e.vitality[slot]
            if lost>0 and hp>0 and hp<=pool and e.troops[slot].count>0 then
                r.restore[slot]+=math.min(lost,pool//hp)
                break
            end
        end
    end
end

local function loot(e: api.SkillLoot,r: api.SkillLootResult,flags: number)
    if not e.victory then return end
    local h=e.leader
    rescue(e,r)
    if not e.attacking then return end
    attract(e,r,flags)
    local n=h.career.skills[13]
    if n>0 then
        local bin=e.roll[4]%10
        if bin>=8 then return end
        if bin==7 then bin=6 end
        if e.mithril and e.roll[5]%101<4 then bin=7 end
        local bonus=h.level//10+math.max(0,n-2)
        if bin==7 then r.goods[bin]=1
        elseif bin==6 then
            r.goods[bin]=bonus*250+e.roll[6]%(({300,400,250,250,250})[n]+1)
        elseif bin<6 then
            r.goods[bin]=bonus+(if n<=2 then 1+e.roll[6]%n else e.roll[6]%3)
        end
    end
end

return {visit=visit,noble=noble,loot=loot}
