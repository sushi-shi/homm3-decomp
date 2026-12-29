--!strict
-- WoG 107. A well keeps one outcome of each kind per month. Its chest
-- contents, spell, monster and affected army slot are fixed on first use.
local api = require("./api")
local v = require("./visits")
local wog = require("./wog")
local draw = require("./framework").draw
local m = require("./ids").creature

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id==49 then r.name,r.hint="Fishing Well","Stop to fish after replenishing spell points." end
end
local sights={"a sandwich","an old boot","a rusty sword","a lamb chop","a handful of mud","moss",
    "a furry trout","a hole in the water","a tiny mermaid","a fishing rod","some worms","an echo",
    "a new fishing story","a welcome chance to cool off","an anchor","a soaking","a bobber","an eel"}
local lower: {[number]: number} = {[123]=115,[125]=113,[127]=112,[129]=114,[136]=35,[137]=19,
    [170]=137,[171]=137,[168]=111,[169]=9,[173]=29,[150]=13,[151]=27,[152]=41,[153]=55,
    [154]=69,[155]=83,[156]=97,[157]=111,[158]=131}

local function monster(roll: number): number
    local id=roll%(m.troll+1)
    if id==122 or id==124 or id==126 or id==128 then return id+1 end
    return if id>=132 and id<=135 then id+4 else id
end

local function prepare(e: api.Visit,r: api.VisitResult)
    local spells: {number}={}
    for i=0,69 do if e.allowed[i] then table.insert(spells,i) end end
    if #spells==0 then table.insert(spells,15) end
    local items: {number}={}
    for i=7,158 do
        if i~=144 and i~=145 and e.prices[i]>=0 then table.insert(items,i) end
    end
    r.state[3]=e.roll[1]%7
    r.state[4]=monster(e.roll[2])
    r.state[5]=spells[1+e.roll[3]%#spells]*100+spells[1+e.roll[4]%#spells]
    r.state[6]=if #items>0 then items[1+e.roll[5]%#items] else -1
    local res=e.roll[6]%7
    if res==6 and e.mithril then res=7 end
    -- ERM's VR commands act left to right. Pack the chest into
    -- type | gold | resource | quantity | artifact roll | dart damage.
    local code=(1+e.roll[7]%6)*8+e.roll[8]%8
    code=(code*8+res)*8+e.roll[9]%6
    r.state[7]=(code*8+1+e.roll[10]%3)*4+1+e.roll[11]%3
end

local function only(e: api.Visit, slot: number): boolean
    for i=0,6 do if i~=slot and e.troops[i].count>0 then return false end end
    return true
end

local function ask(r: api.VisitResult, prompt: string, phase: number)
    r.action,r.phase,r.prompt="menu",phase,prompt
    r.choices[0],r.choices[1]="Yes","No"
end

local function fish(e: api.Visit,r: api.VisitResult)
    local roll=e.roll[12]%31
    if roll<=17 then r.prompt="You catch "..sights[roll+1].."."
    elseif roll==18 then
        r.prompt="Blackflies drive you back to camp."
        if e.prices[6]>=0 then r.artifact=6 end
    elseif roll==19 then r.morale,r.prompt=1,"A rainbow fish lifts morale."
    elseif roll==20 then r.prompt="You think you caught the Grail. Your troops disagree."
    elseif roll==21 then
        r.funds[6]=-math.min(e.funds[6],2+e.roll[13]%9)
        r.prompt="You throw coins in the well."
    elseif roll==22 then r.morale,r.prompt=-1,"A storm lowers morale."
    elseif roll==23 then r.prompt="Friendly Dwarves come by singing."
    elseif roll==24 then
        local spell=e.state[5]//100
        if e.spellbook and e.allowed[spell] then
            r.spell,r.prompt=spell,"A water spirit teaches you "..(v.spell[spell] or "a spell").."."
        else r.prompt="You hear a water spirit chanting." end
    elseif roll<=27 then
        local slot=e.state[3]
        local t=e.troops[slot]
        if t.count<=0 or only(e,slot) or e.costs[t.unit]<=0 then
            r.prompt="A trader sees nothing for sale."; return
        end
        local amount=math.min(2147483647-e.funds[6],e.costs[t.unit]*t.count*3)
        if e.phase==10 then
            ask(r,string.format("Sell %d %s for %d gold?",t.count,v.unit[t.unit] or "troops",amount),11)
        elseif e.choice==0 then r.funds[6],r.units[slot],r.counts[slot]=amount,-1,0 end
    else
        local id=monster(e.roll[13])
        if v.add(e,r,id,1) then r.prompt="You rescue a "..(v.unit[id] or "creature").."." end
    end
end

local function chest(e: api.Visit,r: api.VisitResult)
    local code=e.state[7]
    local result=code//16384
    local slot=e.state[3]
    local t=e.troops[slot]
    if result==1 and t.count>0 then
        r.counts[slot]=math.min(2147483647,t.count+t.count//5+1)
        r.prompt="Pink gas multiplies your troops."
    elseif result==2 then
        r.funds[6]=(code//2048%8+2)*100
        r.prompt="The chest holds "..tostring(r.funds[6]).." gold."
    elseif result==3 then
        local res=code//256%8
        if res==7 and not e.mithril then res=6 end
        r.funds[res]=code//32%8+3
        r.prompt="The chest holds supplies."
    elseif result==4 and code//4%4~=3 and e.state[6]>=7 and e.prices[e.state[6]]>=0 then
        r.artifact=e.state[6]
        r.prompt="You find "..(v.item[e.state[6]] or "an artifact").."."
    elseif (result==5 or result==6) and t.count>0 then
        local base=lower[t.unit]
        if not base and t.unit%2==1 and t.unit<132 and t.unit~=113 and t.unit~=115 then base=t.unit-1 end
        if result==5 and base and e.costs[base]>=0 then
            r.units[slot]=base
            r.prompt="Purple gas transforms your troops."
        else
            local lost=math.min(t.count,math.max(1,t.count//10)*(code%4))
            r.counts[slot]=math.max(if only(e,slot) then 1 else 0,t.count-lost)
            if r.counts[slot]==0 then r.units[slot]=-1 end
            r.prompt="Poison darts hit your troops."
        end
    else
        r.scroll=e.state[5]%100
        r.prompt="You find a scroll of "..(v.spell[r.scroll] or "magic").."."
    end
end

local function visit(e: api.Visit,r: api.VisitResult)
    if e.site~=49 or not e.human then return end
    local month=(e.day-1)//28+1
    local used=if e.state[0]==month then e.state[1] else 0
    local kinds=if e.randomMap then 4 else 3
    if e.phase==0 then
        if used==2^kinds-1 then r.prompt="The well is fished out for the month."
        elseif e.movement<=0 then r.prompt="You need some movement left to fish."
        else ask(r,"Stop here to fish for the day?",1) end
    elseif e.phase==1 and e.choice==0 then
        if e.state[0]==0 then prepare(e,r) end
        local _,pick=draw(wog.seed(e.seed,e.x,e.y,e.z)+e.state[2],0,kinds-1)
        if bit32.btest(used,2^pick) then
            for i=0,kinds-1 do if not bit32.btest(used,2^i) then pick=i; break end end
        end
        r.state[0],r.state[1],r.state[2]=month,bit32.bor(used,2^pick),e.state[2]+1
        r.movement=math.max(0,e.movement-5000)
        r.action,r.phase="again",10+10*pick
    elseif e.phase==10 or e.phase==11 then fish(e,r)
    elseif e.phase==20 then
        r.action,r.phase,r.enemy,r.quantity="battle",21,e.state[4],1+e.roll[12]%5
    elseif e.phase==30 then ask(r,"You pull up a rusty iron chest. Open it?",31)
    elseif e.phase==31 and e.choice==0 then chest(e,r)
    elseif e.phase==40 then ask(r,"You find a tunnel. Explore it?",41)
    elseif e.phase==41 and e.choice==0 then
        r.action,r.phase,r.search,r.target,r.pick="find",42,"well",-1,e.roll[12]
    elseif e.phase==42 then
        if e.found and e.state[3]<=1 then r.action="travel"
        elseif e.expanded then ask(r,"A guardian blocks the tunnel. Fight?",43)
        else r.prompt="The tunnel leads to a dead end." end
    elseif e.phase==43 and e.choice==0 then
        local pick=e.roll[13]%10
        r.action,r.phase,r.enemy,r.quantity="battle",44,if pick==9 then 168 else 150+pick,1
    elseif e.phase==44 and e.victory then
        r.funds[e.roll[14]%6]=4+e.roll[12]%5
        r.funds[6]=2000+e.roll[15]%2001
        r.prompt="The tunnel guardian left gold and resources behind."
    end
end
return {onLandmark=register,onVisit=visit}
