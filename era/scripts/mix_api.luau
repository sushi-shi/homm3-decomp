--!strict
--@library
-- "mix - main.erm": which creatures join a neutral stack. Quantities are ERM
-- floats, 32 bits wide, and stay in the save as the bits of such a number.
local api = require("./api")
local conf = require("./mix_constants")
local f = require("./framework")
local number = require("./window").number
local defaults = require("./text_mix_mix_main").say
local limitless = 2147483647

local function single(value: number): number
    return string.unpack("<f",string.pack("<f",value)) :: number
end
local function bits(value: number): number
    return string.unpack("<i4",string.pack("<f",value)) :: number
end
local function float(word: number): number
    return string.unpack("<f",string.pack("<i4",word)) :: number
end
-- A float that goes into a whole variable. Too large ones turn into INT_MIN.
local function whole(value: number): number
    if math.abs(value)>=2147483648 then return -2147483648 end
    return (math.modf(value))
end

-- mix_OnRegisterRegularMonsters: no Commanders, machines, god emissaries or blanks.
local function regular(id: number): boolean
    return id>=0 and id<=121 or id==123 or id==125 or id==127 or id>=129 and id<=144
        or id>=150 and id<=159 or id>=164 and id<=173 or id>=192 and id<=196
end

-- One of the registered creatures between two levels, -1 if there is none. The
-- lists are sorted by level and keep the order of the numbers.
local function pick(e:api.MixSeed, faction:number?, first:number, last:number): number
    local found={}
    for level=first,last do
        for id=0,196 do
            if regular(id) and e.fight[id]>0 and math.clamp(e.tier[id],0,6)==level and (faction==nil or e.faction[id]==faction) then
                table.insert(found,id)
            end
        end
    end
    return if #found>0 then found[api.draw(1,#found)] else -1
end

-- Only factions that can fill this particular slot enter the lottery.
local function ally(e:api.MixSeed, base:number, first:number, last:number): number
    local neighbors=conf.allies[base]
    if not neighbors then return base end
    local choices={}
    local total=0
    local function include(faction:number, weight:number)
        for id=0,196 do
            if not regular(id) or e.fight[id]<=0 or e.faction[id]~=faction then continue end
            local level=math.clamp(e.tier[id],0,6)
            if level>=first and level<=last then
                total+=weight
                table.insert(choices,{faction=faction,limit=total})
                return
            end
        end
    end
    include(base,100)
    for _,id in neighbors do include(id,50) end
    if total==0 then return base end
    local roll=api.draw(1,total)
    for _,entry in choices do
        if roll<=entry.limit then return entry.faction end
    end
    return base
end

local function relative(e:api.MixSeed, allied:boolean, first:number, last:number): number
    local base=e.faction[e.unit]
    return pick(e,if allied then ally(e,base,first,last) else base,first,last)
end

-- mix_SelectBattleStackCount, lines 276-302. The custom preset reads each
-- field first for all creatures, then overrides it just for this creature.
local function customWeights(unit:number): {number}?
    local root="mix.stackCount."
    local enabled=api.translated(root.."enabled",true)
    local weights: {number}={}
    for i=1,7 do
        local value=api.translated(root.."chance"..i,true)
        if value then weights[i]=number(value) end
    end
    -- Profiles without the JSON file still have the release defaults in the
    -- script pack. A missing field of a partial file instead starts at zero.
    if not enabled and next(weights)==nil then
        enabled=defaults(root.."enabled")
        for i=1,7 do weights[i]=number(defaults(root.."chance"..i)) end
    end
    local mon=root.."mon"..unit.."."
    if number(api.translated(mon.."enabled",true) or enabled or "")<=0 then return nil end
    for i=1,7 do
        local value=api.translated(mon.."chance"..i,true)
        weights[i]=if value then number(value) else weights[i] or 0
    end
    return weights
end

-- Zero leaves the number to the old rules.
local function battleStacks(weights:{number}?): number
    if not weights then return 0 end
    local total=0
    for _,v in weights do total+=math.clamp(v,0,1000000) end
    if total<=0 then return 0 end
    local roll=api.draw(1,total)
    for i,v in weights do
        roll-=math.clamp(v,0,1000000)
        if roll<=0 then return i end
    end
    return 0
end

-- mix_SplitConfigToStackCount: 0 [A] 0 [B] 0 0 [C] with 5 stacks to come gives
-- A two slots, B two and C one. New parts take the free slots from the left.
local function split(slots: {api.MutableMixShare}, target: number)
    local occupied,empty={},{}
    for i=0,6 do
        local slot=slots[i]
        if slot.unit>=0 and float(slot.weight)>0 then table.insert(occupied,i) else table.insert(empty,i) end
    end
    if #occupied==0 or #occupied>=target then return end
    local nextFree=1
    for j,i in occupied do
        local share=slots[i]
        local pieces=target//#occupied+(if j<=target%#occupied then 1 else 0)
        share.weight=bits(single(float(share.weight)/pieces))
        for _=2,pieces do
            local dest=slots[empty[nextFree]]
            dest.unit,dest.weight=share.unit,share.weight
            nextFree+=1
        end
    end
end

local function settings(rules: api.MixRules): api.MixRules
    return if rules.chosen then rules else conf.defaults
end

-- A chance of the settings in percent against a number from 0 to 1.
local function chance():number
    return single(single(api.draw(0,limitless))/limitless)
end
local function passed(roll:number,percent:number?):number
    return single(roll-math.max(0,if percent then single(single(percent)/100) else 1))
end

local function limit(value:conf.Level?,tier:number,fallback:number,low:number):number
    if value==nil then return fallback end
    return math.clamp(if type(value)=="number" then tier+value else value.absolute,low,6)
end

local function custom(e:api.MixSeed, r:api.MixSeedResult, variants:{conf.Alternative})
    local roll=chance()
    for _,variant in variants do
        roll=passed(roll,variant.chance)
        if roll>0 then continue end
        local power={[0]=100,100,100,100,100,100,100}
        for i=0,6 do
            local alternatives=variant.slots[i]
            if not alternatives then continue end
            local inner=chance()
            for _,slot in alternatives do
                inner=passed(inner,slot.chance)
                if inner>0 then continue end
                local first=limit(slot.first,e.tier[e.unit],0,0)
                local last=limit(slot.last,e.tier[e.unit],6,first)
                local id,kind=e.unit,slot.kind
                if type(kind)=="number" then id=kind
                elseif type(kind)=="table" then id=r.slots[kind.copy].unit
                elseif kind=="random" then id=pick(e,nil,first,last)
                elseif kind~="base" then id=relative(e,kind=="ally",first,last) end
                local part=r.slots[i]
                if slot.power then power[i]=math.clamp(slot.power,0,1000000) end
                if slot.spread then part.spread=conf.spread[slot.spread] end
                for _,j in slot.copies or {} do
                    local copy=r.slots[j]
                    if copy then copy.unit,power[j],copy.spread=id,power[i],part.spread end
                end
                part.unit=id
                break
            end
        end
        local total=0
        for i=0,6 do if r.slots[i].unit>=0 then total+=power[i] end end
        total=math.max(1,total)
        for i=0,6 do
            if r.slots[i].unit>=0 then
                r.slots[i].weight=bits(single(single(single(power[i]/total)*settings(e.rules).scale)/100))
            end
        end
        return
    end
end

-- mix_InitializeNeutrals for one stack.
local function layout(e:api.MixSeed, r:api.MixSeedResult, preset:number, rule:conf.Rule?)
    local o=settings(e.rules)
    r.count=if o.mapScale==100 then e.count else math.clamp(e.count*o.mapScale//100,1,4095)
    r.known=true
    if rule and rule.alternatives then
        custom(e,r,rule.alternatives)
        return
    end
    local n=api.draw(o.minimum,o.maximum)
    local weights=if preset==4 then (rule and rule.weights) or customWeights(e.unit) else conf.presets[preset]
    local target=battleStacks(weights)
    if target>0 then n=math.min(n,target) end
    local weight=bits(single(single(single(o.scale)/100)/n))
    local spread=o.spread
    local fixed=if spread==0 then conf.positions[7] else conf.positions[n]
    local free={0,1,2,3,4,5,6}
    local function position(i:number):number
        if spread~=5 then return fixed[i] end
        local k=api.draw(1,#free)
        local at=free[k]
        free[k]=free[#free]
        table.remove(free)
        return at
    end
    local slot=r.slots[position(1)]
    slot.unit,slot.weight=e.unit,weight
    local low=math.clamp(e.tier[e.unit]+o.low,0,6)
    local high=math.clamp(e.tier[e.unit]+o.high,low,6)
    for i=2,n do
        slot=r.slots[position(i)]
        slot.unit=if o.byFaction then relative(e,o.allied,low,high) else pick(e,nil,low,high)
        slot.weight=weight
    end
    if target>0 then split(r.slots,target) end
    for i=0,6 do r.slots[i].spread=if target>0 then 0 else spread end
end

-- The stacks of a popup, from the left. The original shows them as pictures.
local function roster(e:api.MixView,exact:boolean):string
    local lines={"{"..e.name.."}",""}
    for i=0,6 do
        if e.counts[i]>0 then
            local count=if exact then f.formatQuantity(e.counts[i],5,4) else f.fuzzy(e.counts[i],"short")
            table.insert(lines,count.." "..e.names[i])
        end
    end
    return table.concat(lines,"\n")
end

return table.freeze({roster=roster,settings=settings,layout=layout,pick=pick,relative=relative,split=split,single=single,bits=bits,
    float=float,whole=whole,regular=regular})
