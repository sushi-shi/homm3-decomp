--!strict
--@setting 4
-- 0 classic formations, 1 few stacks, 2 balanced, 3 many, 4 custom.
local api = require("./api")
local conf = require("./mix_constants")
local mix = require("./mix_api")
local f = require("./framework")

local function attach(e:api.Creature,r:api.CreatureResult)
    if conf.moveNeutrals and conf.faction[e.id] then r.town=conf.faction[e.id] end
end

local function seed(e:api.MixSeed, r:api.MixSeedResult, setting:number)
    local preset=if e.preset<0 then math.clamp(setting,0,4) else e.preset
    mix.layout(e,r,preset,conf.rules[e.unit] or conf.rules[-1])
end

local function spread(e:api.MixArmy, slots:{number}, quantities:{number}, free:{number}, sources:number)
    if #free==0 or sources==0 then return end
    local each,extra=#free//sources,#free%sources
    for _,i in conf.positions[7] do
        local strategy=e.slots[i].spread
        if strategy==0 or slots[i]~=i then continue end
        local add=each+(if extra>0 then 1 else 0)
        if add<=0 then break end
        extra-=1
        quantities[i]/=add+1
        local bits=f.encode(e.seed)
        local gap,reserve,at=0,0,1
        if strategy==4 then
            slots[i]=-1
            table.insert(free,i)
            table.sort(free)
            local space=#free-add-1
            gap,reserve=space//add,space%add
            add+=1
        end
        for j=1,add do
            if strategy==2 or strategy==3 then
                at=1
                for k,slot in free do
                    local a,b=math.abs(slot-i),math.abs(free[at]-i)
                    if (strategy==2 and a<b) or (strategy==3 and a>b) then at=k end
                end
            elseif strategy==4 and j>1 then
                at+=gap+(if reserve>0 then 1 else 0)
                reserve-=1
            elseif strategy==5 then
                at=1+bits%#free
                bits=math.modf(bits/#free)
            else at=1 end
            local dest=free[at]
            table.remove(free,at)
            slots[dest]=i
        end
    end
end

local function form(e:api.MixArmy,r:api.MixArmyResult)
    local weight,sources,weakest=0,0,-1
    local free,slots,quantities={},{},{}
    for i=0,6 do
        local share=e.slots[i]
        slots[i]=-1
        if share.unit<0 or share.weight==0 or e.values[i]<=0 then
            table.insert(free,i)
        else
            slots[i]=i
            weight+=share.weight
            if share.spread>0 then sources+=1 end
            if weakest<0 or e.values[i]<e.values[weakest] then weakest=i end
        end
    end
    if weight==0 or e.count<=0 or e.fight<=0 then return end
    local total=e.count*e.fight*e.scale/(100*weight)
    for i=0,6 do
        if slots[i]>=0 then quantities[i]=math.min(2147483647,total*e.slots[i].weight/e.values[i]) end
    end
    spread(e,slots,quantities,free,sources)
    local fractional: {[number]:number}={}
    local real,balance=0,0
    for i=6,0,-1 do
        local src=slots[i]
        if src<0 then continue end
        local id=e.slots[src].unit
        local exact=quantities[src]+(fractional[id] or 0)
        local amount=math.floor(exact+1e-10)
        fractional[id]=exact-amount
        balance+=(quantities[src]-amount)*e.values[src]
        if amount>0 then
            r.units[i],r.counts[i]=id,amount
            real+=1
        end
    end
    if real==0 then
        r.units[weakest],r.counts[weakest]=e.slots[weakest].unit,1
        return
    end
    while balance>=real do
        local start=balance
        for i=0,6 do
            if r.counts[i]<=0 then continue end
            local value=e.values[slots[i]]
            local extra=math.min(2147483647-r.counts[i],math.floor(start/(real*value)))
            r.counts[i]+=extra
            balance-=extra*value
        end
        if start==balance then break end
    end
    for i=0,6 do
        if r.counts[i]<=0 then continue end
        local value=e.values[slots[i]]
        local extra=math.min(2147483647-r.counts[i],math.floor(math.max(0,balance)/value))
        r.counts[i]+=extra
        balance-=extra*value
    end
    r.reserve=math.clamp(math.floor(balance),0,2147483647)
end

local function loss(e:api.MixResult,r:api.MixResultResult)
    local start,finish=e.reserve,0
    for i=0,6 do
        start+=e.original[i].fight*e.original[i].count
        finish+=e.survivors[i].fight*e.survivors[i].count
    end
    if finish<=0 or start<=0 then r.count=0; return end
    r.count=math.clamp(math.floor((finish+e.reserve)/start*e.count+0.99),1,math.min(4095,e.count))
end

local function view(e:api.MixView,r:api.MixViewResult)
    if r.hide or r.text~="" then return end
    if e.hint then
        local count=math.clamp(e.count*e.scale//100,1,2147483647)
        r.text=f.fuzzy(count,"words").." "..e.name
        return
    end
    local lines={"{"..e.name.."}",""}
    for i=0,6 do
        if e.counts[i]>0 then
            local count=if r.exact then tostring(e.counts[i]) else f.fuzzy(e.counts[i],"short")
            table.insert(lines,count.." "..e.names[i])
        end
    end
    r.text=table.concat(lines,"\n")
end

return {onCreature=attach,onMixSeed=seed,onMixArmy=form,onMixResult=loss,onMixView=view}
