--!strict
--@setting 127
-- Additional WoGification passes. The percentage slider in wogify affects
-- building swaps. Individual encounters and artifact quotas use their own odds.
local api = require("./api")
local replaceable = require("./wog").replaceable

local function plan(e: api.WorldPlan,r: api.WorldPlanResult,s: number)
    r.dwellings=e.expanded and bit32.btest(s,1)
    r.elite=e.expanded and bit32.btest(s,2)
    r.banks=e.expanded and bit32.btest(s,4)
    r.hives=bit32.btest(s,8)
    r.creatures=e.expanded and bit32.btest(s,16)
    r.ghosts=e.expanded and bit32.btest(s,32)
    r.artifacts=e.expanded and bit32.btest(s,64)
    r.terrain=bit32.btest(s,128)
    r.scrolls=bit32.btest(s,256)
    r.announce=bit32.btest(s,512)
end

local function relics(e: api.MapOptions,r: api.MapOptionsResult,s: number)
    if not bit32.btest(s,64) then return end
    local function enable(id: number)
        if r.artifacts[id]<0 then r.artifacts[id]=0 end
    end
    for i=141,143 do enable(i) end
    if e.commanders then
        for i=146,155 do enable(i) end
    end
    if e.trained then enable(156) else r.artifacts[156]=1 end
    for i=157,160 do enable(i) end
end

local function quality(e: api.Artifact, r: api.ArtifactResult, s: number)
    if not bit32.btest(s,64) then return end
    if e.id>=146 and e.id<=154 then r.rarity=2 end
    if e.id==155 or e.id==157 then r.rarity=3 end
end

local function monsters(e: api.WorldChange,r: api.WorldChangeResult,s: number)
    if e.subtype>144 or not replaceable(e.count,false,e.locked,e.mood) then return end
    local x=e.draw[0]%100
    if x>=50 then return end
    if e.width<80 then x=x//2 end
    local nextId,divisor=-1,1
    if bit32.btest(s,32) and e.tier==2 and x>=12 and x<=16 then
        nextId,divisor=159,2
    elseif bit32.btest(s,16) then
        if e.tier==2 and x<=11 then
            if x<=4 then nextId=173 else nextId,divisor=192,2 end
        elseif e.tier==3 and x<=11 then nextId=164+x//3
        elseif e.tier==4 and x<=15 then nextId=if x<=8 then 169+x//3 else 194
        elseif e.tier==5 and x<31 then
            nextId=({172,168,195,193})[x//8+1]
            if nextId==168 then divisor=2 end
        end
        local elite: {[number]: number} = {
            [13]=150,[27]=151,[41]=152,[55]=153,[69]=154,[83]=155,
            [97]=156,[111]=157,[131]=158,[135]=132,
        }
        if elite[e.subtype] then nextId,divisor=elite[e.subtype],2 end
        if e.subtype==69 and e.draw[1]%3==2 then nextId,divisor=196,4 end
        if e.subtype==134 then nextId,divisor=133,1 end
    end
    if nextId>=0 then
        r.action,r.target,r.count="unit",nextId,math.max(1,e.count//divisor)
    end
end

local function items(e: api.WorldChange,r: api.WorldChangeResult)
    local current=e.subtype
    if current<7 or current==128 or current>=141 then return end
    local counts=r.counters
    local function replace(id: number, index: number)
        if e.available[id] then
            r.action,r.target="item",id
            counts[index]=0
        end
    end
    if current>=129 then
        counts[4]+=1
        if counts[4]>=5 and counts[7]<2 and e.available[158] then
            replace(158,4)
            counts[7]+=1
        end
        return
    end
    if e.quality==16 then
        counts[1]+=1
        if counts[1]>=5 then
            local pool: {number}={}
            for _,id in {141,142,143,159,160} do
                if e.available[id] then table.insert(pool,id) end
            end
            if #pool>0 then replace(pool[1+e.draw[0]%#pool],1) end
        end
        return
    end
    if e.quality==8 then
        counts[2]+=1
        if counts[2]>=8 then
            local shield,ring=e.available[157],e.commanders and e.available[155]
            if shield and counts[5]<2 and (not ring or e.draw[1]%2==0) then
                replace(157,2)
                counts[5]+=1
            elseif ring and counts[6]<2 then
                replace(155,2)
                counts[6]+=1
            end
        end
    elseif e.quality==4 then
        counts[3]+=1
        if counts[3]>=10 and e.trained then replace(156,3) end
    end
    if r.action=="keep" and e.commanders and e.quality>=2 and e.quality<=8 then
        counts[0]+=1
        if counts[0]>=5 then replace(146+e.draw[2]%9,0) end
    end
end

local function locations(e: api.WorldChange,r: api.WorldChangeResult,s: number)
    local k,id=e.object,e.subtype
    local odds=api.profile.wogify or 100
    local roll,pick=e.draw[0]%100,e.draw[1]
    local candidates: {number}={}
    local function offer(bit: number,rate: number,choices: {number})
        if bit32.btest(s,bit) and roll<rate*odds//100 then
            for _,choice in choices do table.insert(candidates,choice) end
        end
    end
    -- Negative values are creature bank subtypes.
    if (k==16 and id==1) or (k==55 and id==0) or k==84 then
        offer(1,80,{91,99})
        offer(4,80,{-20})
    elseif (k==16 and (id==3 or id==2)) or k==64 or k==23 then
        local chance=if k==16 then 70 elseif k==64 then 75 else 25
        offer(4,chance,{-11})
        offer(1,chance,{94,96,98})
        offer(2,if k==16 then 40 elseif k==64 then 50 else 10,{80,82,83,85,86,88})
    elseif (k==16 and (id==4 or id==0 or id==5)) or k==96 or k==106 or k==28 or k==14 then
        local chance=if k==16 then 70 elseif k==14 then 80 else 75
        offer(1,chance,{89,90,92,93,95,97,100})
        offer(4,chance,{-12,-17,-18})
        if k~=96 and k~=106 then offer(2,if k==16 then 25 elseif k==14 then 60 else 40,{81,84,87}) end
    elseif k==39 and e.surface==3 then offer(2,10,{62})
    elseif k==78 or k==97 then offer(2,if k==78 then 10 else 30,{63})
    elseif k==82 then offer(4,20,{-19})
    elseif k==16 and id==6 and bit32.btest(s,8) and roll<80 then
        if pick%3==0 then r.action="mill"
        elseif pick%3==1 then r.action="witch"
        else r.action="camp" end
    end
    if #candidates==0 then return end
    local selected=candidates[1+pick%#candidates]
    if selected==89 and e.surface~=6 then return end
    if (selected==90 or selected==95 or selected==-12) and e.surface~=3 then return end
    r.action=if selected<0 then "bank" else "dwelling"
    r.target=math.abs(selected)
end

local function change(e: api.WorldChange,r: api.WorldChangeResult,s: number)
    local k=e.object
    if k==54 then monsters(e,r,s)
    elseif k==5 then
        if bit32.btest(s,64) then items(e,r) end
    elseif k==93 then
        if api.profile.wog_spellbook~=nil and e.draw[0]%100<10 then
            r.action="scroll"
        elseif bit32.btest(s,256) and e.level>=1 and e.level<=2 then
            if e.draw[1]%2==0 then
                local roll=e.draw[2]%100
                r.action="chest"
                r.count=if roll<=31 then 2 elseif roll<=63 then 3 elseif roll<=94 then 4 else 0
            else
                r.action,r.count="gold",5+e.draw[2]%6
            end
        end
    elseif k==0 then
        if bit32.btest(s,128) then
            local terrain=({222,21,224,226,227,228,229,46,231})[1+e.draw[0]%9]
            r.action,r.target="terrain",if e.surface==8 then 225 else terrain
            r.scattered=r.target~=21 and r.target~=46
        end
    else
        locations(e,r,s)
        if bit32.btest(s,64) and e.trained and e.available[156] and
            (k==16 or k==24 or k==25 or k==84 or k==85) then
            r.banners=e.draw[2]%2+(if k==25 then 1 else 0)
        end
    end
end

return {onWorldPlan=plan,onWorldChange=change,onMapOptions=relics,onArtifact=quality}
