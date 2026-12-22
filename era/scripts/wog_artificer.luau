--!strict
-- WoG 126. Recipes consume worn items. A sale draws from the backpack.
local api = require("./api")
local v = require("./visits")
local function register(e: api.Landmark,r: api.LandmarkResult)
    if e.id==52 then r.name,r.hint="Artificer","Improve, exchange, combine or sell artifacts." end
end

local upgrade: {[number]: number}={}
local function cost(gold: number, ids: {number})
    for _,id in ids do upgrade[id]=gold end
end
cost(1000,{7,13,19,25,76})
cost(1500,{8,14,20,26,54,57,60,63,66,73,119})
cost(2000,{9,15,21,27,31,37,41,77,120})
cost(2500,{10,16,22,28,117,121})
cost(3000,{38,42,55,58,61,64,67,74,116})
cost(4000,{32,39,43,94,95})
cost(5000,{45,71})
cost(6000,{33})
cost(7500,{11,17,23,29,70})
cost(8000,{34,69,97})
cost(10000,{35,83})
-- The Legs of Legion are the first piece the artificer can improve.
cost(1000,{118})
local target: {[number]: number} = {[45]=108,[69]=99,[70]=98,[71]=123,[83]=126,
    [94]=96,[97]=99,[116]=115,[117]=116}
local fee: {[number]: number} = {[11]=1,[17]=1,[23]=1,[29]=1,[45]=1,[31]=2,[70]=3,
    [32]=4,[83]=5,[33]=6,[34]=8,[35]=10}
local swaps={{46,47,48},{49,50,51},{52,53},{79,80,81,82},{84,85},{86,87,88,89},
             {94,95},{103,104},{109,110,111,113},{112,114}}
local fees={1000,1000,1000,2500,1500,10000,2500,1000,2500,1500}
local recipes={{37,45},{46,47,48,49,50,51},{79,80,81,82}}
local products={153,108,93}

type Job = {slots: {number}, to: number, gold: number, mithril: number, text: string}
local function name(id: number): string
    return v.item[id] or ("Artifact "..tostring(id))
end

local function jobs(e: api.Visit, kind: number, used: number): {Job}
    local result: {Job}={}
    local function add(slots: {number},to: number,gold: number,mithril: number)
        if e.prices[to]<0 or (e.human and mithril>0 and not e.mithril) then return end
        local multiplier=used+1
        if not e.human then
            gold=gold//math.max(1,e.difficulty)
            mithril=0
            if kind~=1 then multiplier=1 end
        end
        local label=if #slots>1 then "Make "..name(to) else name(e.worn[slots[1]]).." to "..name(to)
        table.insert(result,{slots=slots,to=to,gold=gold*multiplier,mithril=mithril*multiplier,text=label})
    end
    for i=0,18 do
        if i>=13 and i<=17 then continue end
        local id=e.worn[i]
        if id<7 then continue end
        if kind==1 and upgrade[id] then
            local gold=upgrade[id]
            if e.enhanced and (id==76 or id==77) then gold=gold*3//2 end
            if e.boosted and (id==57 or id==58) then gold+=1000 end
            add({i},target[id] or id+1,gold,fee[id] or 0)
        elseif kind==2 then
            for index,group in swaps do
                if not table.find(group,id) then continue end
                local gold=if index==8 and e.enhanced then 7500 else fees[index]
                local mithril=if index==4 then (if e.enhanced then 3 else 1)
                    elseif index==6 then 10 elseif index==8 then 1 else 0
                for _,to in group do if to~=id then add({i},to,gold,mithril) end end
            end
        end
    end
    if kind==3 then
        for n,recipe in recipes do
            local slots: {number}={}
            for _,id in recipe do
                for i=0,18 do
                    if e.worn[i]==id then table.insert(slots,i); break end
                end
            end
            if #slots==#recipe then
                local gold=if n==1 then (if e.enhanced then 7500 else 5000) elseif n==2 then 2500 else 10000
                add(slots,products[n],gold,if n==1 then 5 elseif n==2 then 0 else 10)
            end
        end
    end
    return result
end

local function finish(e: api.Visit,r: api.VisitResult,job: Job,used: number)
    if e.funds[6]<job.gold or e.funds[7]<job.mithril then
        r.prompt="You cannot afford the work."; return
    end
    for _,slot in job.slots do r.consume[slot]=true end
    r.artifact=job.to
    r.funds[6],r.funds[7]=-job.gold,-job.mithril
    r.movement=math.max(0,e.movement-100)
    r.state[0],r.state[1]=e.day,used+1
    r.prompt="You receive "..name(job.to).."."
    if used==0 then r.action,r.phase="again",0 end
end

local function sale(e: api.Visit,r: api.VisitResult)
    local pack: {number}={}
    for i=0,63 do
        local id=e.items[i].id
        if id>0 and id<=170 and id~=144 and id~=145 and e.prices[id]>=0 then table.insert(pack,i) end
        if #pack==8 then break end
    end
    if #pack==0 then r.prompt="There is nothing to sell."; return end
    if e.phase==1 then
        r.action,r.phase,r.prompt="menu",2,"What would you like to sell?"
        for index,slot in pack do r.choices[index-1]=name(e.items[slot].id) end
    elseif e.phase==2 then
        local slot=pack[e.choice+1]
        local price=e.prices[e.items[slot].id]
        r.action,r.phase,r.prompt="menu",10+slot,"Choose your payment."
        r.choices[0]=tostring(price//4).." gold"
        r.choices[1]=tostring(1+price//4000).." Mithril"
    else
        local slot=e.phase-10
        local price=e.prices[e.items[slot].id]
        r.remove=slot
        if e.choice==0 then r.funds[6]=price//4 else r.funds[7]=1+price//4000 end
        r.action,r.phase="again",0
    end
end

local function visit(e: api.Visit,r: api.VisitResult)
    if e.site~=52 then return end
    local used=if e.day==e.state[0] then e.state[1] else 0
    if used>=2 then r.prompt="The Artificer is done for today."; return end
    if not e.human then
        local best: Job?=nil
        local maxValue=0
        for kind=1,3 do
            for _,job in jobs(e,kind,used) do
                local value=e.prices[job.to]
                for _,slot in job.slots do value-=e.prices[e.worn[slot]] end
                if job.gold<=e.funds[6] and value>maxValue then best,maxValue=job,value end
            end
        end
        if best then finish(e,r,best,used) end
        return
    end
    if e.phase==0 then
        r.action,r.phase="menu",1
        r.prompt=if used==0 then "The Artificer offers two jobs a day." else "The second job costs double."
        r.choices[0],r.choices[1],r.choices[2]="Upgrade","Exchange","Combine"
        if e.mithril then r.choices[3]="Sell from backpack" end
        return
    end
    if e.phase==1 and e.choice==3 or e.phase>1 and e.phase<100 then sale(e,r); return end
    if e.phase>=1000 then
        if e.choice==0 then
            local kind=(e.phase-1000)//100
            finish(e,r,jobs(e,kind,used)[e.phase%100],used)
        end
        return
    end
    local kind=if e.phase==1 then e.choice+1 else (e.phase-100)//10
    local page=if e.phase==1 then 0 else e.phase%10
    local list=jobs(e,kind,used)
    if #list==0 then r.prompt="No eligible artifacts are equipped."; return end
    if e.phase~=1 and e.choice~=7 then
        local index=page*7+1+e.choice
        local job=list[index]
        r.action,r.phase="menu",1000+kind*100+index
        r.prompt=string.format("%s for %d gold and %d Mithril?",job.text,job.gold,job.mithril)
        r.choices[0],r.choices[1]="Accept","Decline"
        return
    end
    if e.phase~=1 then page+=1 end
    local labels: {string}={}
    for i,job in list do labels[i]=job.text end
    r.prompt="Choose a job."
    v.page(r,labels,1+page*7,100+kind*10+page)
end
return {onLandmark=register,onVisit=visit}
