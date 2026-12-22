--!strict
--@library
local api = require("./api")
local conf = require("./mix_constants")
local f = require("./framework")
local wog = require("./wog")

local function weighted(weights: {number}, seed: number): (number,number)
    local total = 0
    for _,v in weights do total += math.clamp(v,0,1000000) end
    if total<=0 then return seed,0 end
    local roll
    seed,roll=f.draw(seed,1,total)
    for i,weight in weights do
        roll-=math.clamp(weight,0,1000000)
        if roll<=0 then return seed,i end
    end
    return seed,0
end

local function generate(e:api.MixSeed, seed:number, faction:number?, allied:boolean, first:number, last:number): (number,number)
    local choices: {[number]:{number}} = {}
    local base = faction or -2
    local neighbors = if allied then conf.allies[base] or {} else {}
    for id=0,196 do
        if not wog.valid(id) or e.fight[id]<=0 or e.tier[id]<first or e.tier[id]>last then continue end
        local group=if faction==nil then base else e.faction[id]
        if group~=base and not table.find(neighbors,group) then continue end
        local units=choices[group]
        if not units then units={}; choices[group]=units end
        table.insert(units,id)
    end
    local groups,weights={base},{if choices[base] then 100 else 0}
    for _,id in neighbors do
        table.insert(groups,id)
        table.insert(weights,if choices[id] then 50 else 0)
    end
    local group,index
    seed,group=weighted(weights,seed)
    if group==0 then return seed,-1 end
    local units=choices[groups[group]]
    table.sort(units,function(a,b)
        return if e.tier[a]==e.tier[b] then a<b else e.tier[a]<e.tier[b]
    end)
    seed,index=f.draw(seed,1,#units)
    return seed,units[index]
end

local function split(slots: {api.MutableMixShare}, target: number)
    local occupied,empty={},{}
    for i=0,6 do
        local slot=slots[i]
        if slot.unit>=0 and slot.weight>0 then table.insert(occupied,i) else table.insert(empty,i) end
    end
    if #occupied==0 or #occupied>=target then return end
    local nextFree=1
    for j,i in occupied do
        local share=slots[i]
        local pieces=target//#occupied+(if j<=target%#occupied then 1 else 0)
        share.weight=share.weight//pieces
        for _=2,pieces do
            local dest=slots[empty[nextFree]]
            dest.unit,dest.weight=share.unit,share.weight
            nextFree+=1
        end
    end
end

local function limit(value:conf.Level?,tier:number,fallback:number):number
    if value==nil then return fallback end
    return math.clamp(if type(value)=="number" then tier+value else value.absolute,0,6)
end

local function custom(e:api.MixSeed, r:api.MixSeedResult, variants:{conf.Alternative}, seed:number):boolean
    local roll
    seed,roll=f.draw(seed,1,100)
    for _,variant in variants do
        roll-=math.max(0,variant.chance or 100)
        if roll>0 then continue end
        for i=0,6 do
            local alternatives=variant.slots[i]
            if not alternatives then continue end
            seed,roll=f.draw(seed,1,100)
            for _,slot in alternatives do
                roll-=math.max(0,slot.chance or 100)
                if roll>0 then continue end
                local id,kind=e.unit,slot.kind
                if type(kind)=="number" then id=kind
                elseif type(kind)=="table" then id=r.slots[kind.copy].unit
                elseif kind~="base" then
                    local first=limit(slot.first,e.tier[e.unit],0)
                    local last=math.max(first,limit(slot.last,e.tier[e.unit],6))
                    seed,id=generate(e,seed,if kind=="random" then nil else e.faction[e.unit],kind=="ally",first,last)
                end
                if id<0 or id>196 or e.fight[id]<=0 then break end
                local part=r.slots[i]
                part.unit,part.weight=id,math.clamp(slot.power or 100,0,1000000)
                part.spread=if slot.spread then conf.spread[slot.spread] else 0
                for _,j in slot.copies or {} do
                    local copy=r.slots[j]
                    if copy then copy.unit,copy.weight,copy.spread=part.unit,part.weight,part.spread end
                end
                break
            end
        end
        return true
    end
    return false
end

local function layout(e:api.MixSeed, r:api.MixSeedResult, preset:number, rule:conf.Rule?)
    if e.unit<0 or e.fight[e.unit]<=0 then return end
    r.count=math.clamp(e.count*conf.mapScale//100,1,4095)
    r.scale=math.clamp(conf.scale,1,41000000)
    r.aggression,r.relentless=conf.aggression,conf.relentless
    if rule and rule.alternatives and custom(e,r,rule.alternatives,e.seed) then return end
    local seed,n=f.draw(e.seed,conf.minimum,conf.maximum)
    local weights=if preset==4 and rule and rule.weights then rule.weights else conf.presets[preset]
    local target=0
    if weights then seed,target=weighted(weights,seed) end
    if target>0 then n=math.min(n,target) end
    local spread=conf.formation
    local positions=if spread==0 then conf.positions[7] else conf.positions[n]
    if spread==5 then
        positions={0,1,2,3,4,5,6}
        seed=f.shuffle(positions,seed)
    end
    local low=math.clamp(e.tier[e.unit]+conf.low,0,6)
    local high=math.clamp(e.tier[e.unit]+conf.high,low,6)
    for i=1,n do
        local id=e.unit
        if i>1 then
            seed,id=generate(e,seed,if conf.byFaction then e.faction[e.unit] else nil,conf.allied,low,high)
            if id<0 then id=e.unit end
        end
        local part=r.slots[positions[i]]
        -- 420 divides evenly by every possible number of stacks.
        part.unit,part.weight,part.spread=id,420,if target>0 then 0 else spread
    end
    if target>0 then split(r.slots,target) end
end

return table.freeze({layout=layout,generate=generate,weighted=weighted,split=split})
