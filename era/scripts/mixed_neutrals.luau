--!strict
--@setting 4
--@option always
-- 0 classic formations, 1 few stacks, 2 balanced, 3 many, 4 custom.
local api = require("./api")
local conf = require("./mix_constants")
local mix = require("./mix_api")
local f = require("./framework")
local windows = require("./mix_window")
local single,bits,float,whole = mix.single,mix.bits,mix.float,mix.whole
local limitless = 2147483647

local function attach(e:api.Creature,r:api.CreatureResult)
    -- The Difficulty Mod can override this assignment later, when the
    -- player confirms the map options or reloads them from the file.
    r.mixTown=conf.faction[e.id] or -1
end

local function seed(e:api.MixSeed, r:api.MixSeedResult, setting:number)
    -- mix_enabled, box 71 of the Difficulty Mod's window 44.
    local o=mix.settings(e.rules)
    if not o.enabled then return end
    if o.chosen then setting=o.preset end
    local preset=if e.preset<0 then math.clamp(setting,0,4) else e.preset
    mix.layout(e,r,preset,conf.rules[e.unit] or conf.rules[-1])
end

-- A visit of any hero, before the reaction of the stack. The value is stored, so
-- that each visit adds the modifier again.
local function mood(e:api.AdventureQuery, r:api.AdventureQueryResult)
    if e.purpose ~= "disposition" then return end
    local rules=mix.settings(e.mix)
    r.handled=true
    r.mood=math.clamp(e.disposition+rules.aggression,0,10)
    r.stay=rules.relentless and not e.band.left
end

-- The number of creatures a full stack stands for with the Difficulty Mod.
local function size(count:number, full:number):number
    return if count>=4000 and full>0 then full else count
end

-- The parts of a stack that go into the free slots. Stacks take their turn from
-- the center:
--     5 3 1 0 2 4 6
local function spread(e:api.MixArmy, units:{number}, amounts:{number}, spreads:{number}, sources:number)
    local free={}
    for i=0,6 do if units[i]<0 then table.insert(free,i) end end
    if #free==0 or sources==0 then return end
    local each,reserve=#free//sources,#free%sources
    for _,i in conf.positions[7] do
        if units[i]<0 then continue end
        local strategy=spreads[i]
        if strategy<1 or strategy>5 then continue end
        local places=each
        if reserve>0 then reserve-=1; places+=1 end
        if places<=0 then break end
        local unit,part=units[i],single(amounts[i]/(places+1))
        amounts[i]=part
        local at,gap,space,roll=1,0,0,0
        if strategy==5 then
            -- Each map coordinate occupies its own byte in the seed.
            local word=bit32.bxor(e.x,bit32.lshift(e.y,8),bit32.lshift(e.z,16),e.seed)
            roll=f.encode(word)
            if roll>=2147483648 then roll-=4294967296 end
        elseif strategy==4 then
            -- Here its own slot is one of the free ones.
            units[i],amounts[i],spreads[i]=-1,0,0
            places+=1
            table.insert(free,i)
            table.sort(free)
            gap,space=(#free-places)//(places-1),(#free-places)%(places-1)
        end
        for j=1,places do
            if strategy==1 or #free==1 then at=1
            elseif strategy==2 or strategy==3 then
                local best=if strategy==2 then limitless else 0
                for k,slot in free do
                    local away=math.abs(i-slot)
                    if strategy==2 and away<best or strategy==3 and away>best then at,best=k,away end
                end
            elseif strategy==4 then
                if j>1 then
                    at+=gap
                    if space>0 then at+=1; space-=1 end
                end
            else
                local k=math.fmod(roll,#free)
                if k<0 then k+=#free end
                at=1+k
                roll=(math.modf(roll/#free))
            end
            local slot=table.remove(free,at) :: number
            units[slot],amounts[slot]=unit,part
        end
    end
end

-- mix_ReadTileNeutrals: the army of a person who attacks.
local function form(e:api.MixArmy,r:api.MixArmyResult)
    local count=size(e.count,e.full)
    if count<=0 then return end
    local total=single(single(count)*e.fight)
    if total<=0 then return end
    local units,amounts,spreads={},{},{}
    local stacks,sources=0,0
    for i=0,6 do
        local share=e.slots[i]
        units[i],amounts[i],spreads[i]=-1,0,0
        if share.unit<0 then continue end
        local amount=single(single(total*float(share.weight))/e.values[i])
        if amount<=0 then continue end
        units[i],amounts[i],spreads[i]=share.unit,single(math.min(amount,limitless)),share.spread
        if share.spread~=0 then sources+=1 end
        stacks+=1
    end
    if stacks==0 then return end
    r.known=true
    spread(e,units,amounts,spreads,sources)
    local value: {[number]:number}={}
    for i=0,6 do if e.slots[i].unit>=0 then value[e.slots[i].unit]=e.values[i] end end
    -- The fraction of a creature goes on to the next stack of its kind to the left.
    local kinds,rest={},{}
    local real=0
    for i=6,0,-1 do
        local id=units[i]
        if id<0 then continue end
        local amount=amounts[i]
        if rest[id] then amount=single(amount+rest[id]) else table.insert(kinds,id) end
        local n=whole(amount)
        if n<0 then n=limitless end
        rest[id]=single(amount-n)
        if n>0 then
            r.units[i],r.counts[i]=id,n
            real+=1
        end
    end
    if real==0 then
        local weakest=-1
        for i=0,6 do
            if e.slots[i].unit>=0 and (weakest<0 or e.values[i]<e.values[weakest]) then weakest=i end
        end
        r.units[weakest],r.counts[weakest]=e.slots[weakest].unit,1
        return
    end
    local balance=0
    for _,id in kinds do balance=single(balance+single(rest[id]*value[id])) end
    while balance>0 do
        local share=math.clamp(whole(balance)//real,0,limitless)
        local added=0
        for i=0,6 do
            if r.counts[i]<=0 then continue end
            local fight=value[r.units[i]]
            local extra=math.min(share//fight,limitless-r.counts[i])
            balance=single(balance-extra*fight)
            added+=extra
            r.counts[i]+=extra
        end
        if added<=0 then break end
    end
    -- Spend the remainder on the first occupied slots that can afford
    -- another creature. Keep any unspent value for retreat calculations.
    if balance>0 then
        for i=0,6 do
            if r.counts[i]<=0 then continue end
            local fight=value[r.units[i]]
            local extra=math.min(math.floor(balance/fight),limitless-r.counts[i])
            r.counts[i]+=extra
            balance=single(balance-extra*fight)
            if balance<=0 then break end
        end
    end
    r.reserve=bits(balance)
end

local function strength(rows:{read api.MixUnit}):number
    local total=0
    for i=0,6 do
        local row=rows[i]
        if row.unit>=0 and row.count>0 then total=single(total+single(single(row.fight)*row.count)) end
    end
    return total
end

local function loss(e:api.MixResult,r:api.MixResultResult)
    r.count=0
    local left,reserve=strength(e.survivors),float(e.reserve)
    if left<=0 then return end
    left=single(left+reserve)
    local start=single(strength(e.original)+reserve)
    local before=size(e.count,e.full)
    local amount=single(single(single(left/start)*before)+single(0.99))
    -- A full stack stands for more, and comes back with up to 4095.
    r.count=math.min(before,whole(math.clamp(amount,1,4095)))
end

-- Lines 163 to 265. The popup has a picture for each stack, see mix_window.luau.
local function view(e:api.MixView,r:api.MixViewResult)
    if r.hide or r.text~="" then return end
    if e.hint then
        local scale=0
        for i=0,6 do scale=single(scale+float(e.parts[i])) end
        local count=whole(single(single(e.count)*scale))
        if count<0 then count=limitless end
        local many=f.fuzzy(size(count,e.full),"words")
        r.text=if e.map then "{"..many.."}\n"..e.name else many.." "..e.name
        return
    end
    local o=e.rules
    if o.chosen and o.regular then
        -- "difm - era 3.erm", lines 4-26.
        local count=e.count*o.scale//100
        r.exact,r.single=o.exact,true
        r.text=(if o.exact then tostring(count) else f.fuzzy(count,"words")).." "..e.name
        return
    end
    r.exact=o.exact
    r.text=mix.roster(e,r.exact)
end

return {onCreature=attach,onMixSeed=seed,onAdventureQuery=mood,onMixArmy=form,onMixResult=loss,onMixView=view,
    onWindow=windows.window}
