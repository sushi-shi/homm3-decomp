--!strict
--@library
-- What the battle scripts of "advanced classes skills.erm" do to the stacks
-- before the first blow. The rules stand in the order of that file, because
-- most of them round. "field" is !?BF, "deployed" is OnAfterTacticsPhase,
-- "opening" and "first" are OnCombatRound of round 0 before and after the shot
-- of the Artillery skill, "last" are the rules of the war machines behind
-- those, and "second" is OnCombatRound of round 1.
local api = require("./api")
local ranks = require("./ac_rates").value
local relics = require("./ac_relics")
local workshop = require("./ac_workshop")
local crew = require("./ac_officers")
local say = require("./text_ac_advanced_classes_skills").say
local spell = require("./ids").spell

type Fighter = api.Fighter
type Stats = api.FighterStats
type Side = {id: number, h: api.Adventurer, plan: {read number}, officer: api.Officer?, first: number, name: string}

local function at(row: {number}, n: number): number
    return row[n] or 0
end

local function machine(unit: number): boolean
    return unit>=145 and unit<=148
end

-- The usual exclusion: war machines and arrow towers.
local function troop(f: Fighter): boolean
    return f.unit>=0 and (f.unit<145 or f.unit>149)
end

local function captain(f: Fighter): boolean
    return f.unit>=174 and f.unit<=191
end

local function each(e: api.BattleStage,r: api.BattleStageResult,first: number,last: number,act: (Fighter,Stats) -> ())
    for i=first,last do act(e.stacks[i],r.stacks[i]) end
end

local function sides(e: api.BattleStage): {Side}
    local list={}
    for id=0,1 do
        if e.present[id] then
            table.insert(list,{id=id,h=e.leaders[id],plan=e.plans[id].levels,first=21*id,name=e.names[id],
                officer=if e.officerSlot[id]>=0 then e.officers[id] else nil})
        end
    end
    return list
end

local function cast(r: api.BattleStageResult,scope: "machines"|"army"|"troops",side: number,id: number,turns: number,rank: number,effect: number?)
    for i=0,15 do
        local c=r.casts[i]
        if c.scope=="none" then
            c.scope,c.side,c.spell,c.turns,c.rank,c.effect=scope,side,id,turns,rank,effect or 0
            return
        end
    end
    error("too many opening spells")
end

local function note(r: api.BattleStageResult,text: string)
    for i=0,7 do
        if r.notes[i]=="" then
            r.notes[i]=text
            return
        end
    end
    error("too many opening messages")
end

local function hybrid(h: api.Adventurer,mask: number): boolean
    return h.career.path==mask and h.career.level>=4
end

-- 8175. The Prophet speaks before the scouts report.
local function visible(e: api.BattleStage,r: api.BattleStageResult)
    for _,s in sides(e) do
        local seen=e.foresight[s.id]
        if seen.spell>0 and e.shown and s.h.human then
            local d=r.dialogs[s.id]
            d.text,d.picture,d.item=say("AC_Misc.Arkane Prophet",{Z1=s.name,damage=seen.power}),9,seen.spell
        end
    end
end

-- 4827 and 14082. Roll once per equipped hero, apply it now and keep
-- only the message until the player sees this battlefield.
local function scouts(e: api.BattleStage,r: api.BattleStageResult,s: Side)
    local h=s.h
    if not (h.worn[52] and h.worn[53] and h.career.skills[3]>0) then return end
    local kind=api.draw(1,4)
    local n=if kind==3 then api.draw(3,7)+h.level//7
        elseif kind==4 then api.draw(1,2)+h.level//20
        else api.draw(1,4)+h.level//10
    each(e,r,s.first,s.first+20,function(f,t)
        if not troop(f) or f.count==0 then return end
        if kind==1 then t.attack+=n
        elseif kind==2 then t.defense+=n
        elseif kind==3 then t.health+=math.max(1,t.health*n//100)
        else t.speed+=n end
    end)
    if e.shown then
        r.dialogs[s.id].text=say("AC_Misc.Prepare for Battle",{["Z-10"]=s.name,Y11=n,
            ["Z-1"]=say("AC_Misc.Scout_"..({"Attack","Defense","Health","Speed"})[kind])})
    end
end

local function field(e: api.BattleStage,r: api.BattleStageResult)
    local all=sides(e)
    if e.human then
        for _,s in all do scouts(e,r,s) end
    end
    -- 6562 First Aid, including the specialist's own level.
    for _,s in all do
        local n=s.h.career.skills[27]
        if n>0 then
            local pct=100+2*n
            if s.h.specialty==27 then pct+=(s.h.level+10)//15+1 end
            each(e,r,s.first,s.first+20,function(f,t)
                if not troop(f) or f.count==0 then return end
                local hp=t.health*pct//100
                t.health=if hp==t.health then hp+1 else hp
            end)
        end
    end
    -- 7864 the maximum damage of the warriors.
    for _,s in all do
        local career=s.h.career
        local pct=100
        if bit32.btest(career.path,1) and career.level>=4 then
            pct=if career.path~=1 then 110 elseif career.level==5 then 120 else 115
        end
        if relics.count(s.h.worn,relics.sets.warrior)>=2 then pct+=5 end
        if pct>100 then
            each(e,r,s.first,s.first+20,function(f,t)
                if t.high<=0 then return end
                local n=t.high*pct//100
                t.high=if n==t.high then n+1 else n
            end)
        end
    end
    -- 10092 one more damage of the Ballista for every eight levels of a hero who
    -- specializes in it.
    for _,s in all do
        local n=s.h.level//8
        if n>0 and e.specialtyUnit[s.id]==146 then
            each(e,r,s.first,s.first+20,function(f,t)
                if f.unit==146 and f.count>0 then t.low+=n; t.high+=n end
            end)
        end
    end
    -- 11113. Only a native Shaman received half the hero's attributes on deployment.
    -- A second passive grants the scaled quarter without removing that half.
    for _,s in all do
        local o=s.officer
        if o and crew.passive(o,7) then
            local slot=s.first+e.officerSlot[s.id]
            local t=r.stacks[slot]
            local pct=25*o.traits[6]//100
            local function share(value: number): number
                return value*pct//100-(if o.faction==7 then value//2 else 0)
            end
            t.attack+=share(s.h.primary[0])
            t.defense+=share(s.h.primary[1])
        end
    end
    -- 14119 the Angelic Alliance, only with a human in the battle.
    if e.human then
        for _,s in all do
            local n=relics.count(s.h.worn,relics.sets.angels)
            if n>=5 then
                each(e,r,s.first,s.first+20,function(f,t)
                    if not troop(f) or f.count==0 then return end
                    t.health=t.health*(if n==5 then 105 else 120)//100
                    t.speed+=n-4
                end)
            end
        end
    end
    -- 16252 Horned Ring, Surcoat and Boots slow the enemy, down to speed 3.
    for _,s in all do
        for _,item in {164,169,168} do
            if s.h.worn[item] then
                each(e,r,21-s.first,41-s.first,function(f,t)
                    if troop(f) and t.speed>3 then t.speed-=1 end
                end)
            end
        end
    end
    -- 16300 the Warrior's Sword.
    for _,s in all do
        if s.h.worn[162] then
            each(e,r,s.first,s.first+20,function(f,t)
                if troop(f) and f.count>0 then t.high+=1 end
            end)
        end
    end
    -- 16391 the Adventurer's Armor.
    for _,s in all do
        if s.h.worn[167] then
            each(e,r,s.first,s.first+20,function(f,t)
                if troop(f) then t.health=t.health*110//100 end
            end)
        end
    end
    -- 16754 pendants and helmets.
    for _,s in all do
        local w=s.h.worn
        each(e,r,s.first,s.first+20,function(f,t)
            if not troop(f) then return end
            if w[103] and f.living then t.health+=2 end
            if w[104] and f.undead then
                t.attack+=1
                t.defense+=1
                t.speed+=1
            end
            if w[13] and f.tier==0 then t.health+=1 end
            if w[13] and f.tier==1 then t.health+=2 end
        end)
        if w[15] then cast(r,"troops",s.id,36,if e.tactics and e.toggle[s.id] and s.h.career.skills[19]>0 then 2 else 1,3) end
    end
    -- 16813 the life rings.
    for _,s in all do
        local w=s.h.worn
        local pct=100+(if w[94] then 2 else 0)+(if w[95] then 4 else 0)+(if w[96] then 6 else 0)
        if pct>100 then
            each(e,r,s.first,s.first+20,function(f,t)
                if troop(f) and f.living then t.health=t.health*pct//100 end
            end)
        end
    end
end

-- Speed for the first round. Summoned stacks, clones and machines stay as they are.
local function hurry(e: api.BattleStage,r: api.BattleStageResult,s: Side,n: number)
    each(e,r,s.first,s.first+20,function(f,t)
        if troop(f) and not f.summoned and f.count>0 then t.speed+=n end
    end)
end

local function pace(h: api.Adventurer): number
    if h.career.skills[0]==0 then return 0 end
    return 1+(if h.specialty==0 then h.level//15+1 else 0)
end

local function deployed(e: api.BattleStage,r: api.BattleStageResult,flags: number)
    local all=sides(e)
    -- 3056 Pathfinding.
    for _,s in all do
        if pace(s.h)>0 then hurry(e,r,s,pace(s.h)) end
    end
    -- 3315 Master and Grandmaster Logistics.
    for _,s in all do
        if s.h.career.skills[2]>=4 then hurry(e,r,s,1) end
    end
    -- 5705. Grandmaster Warfare and the specialist's damage stack.
    for _,s in all do
        local n,h=s.h.career.skills[19],s.h
        if n>0 then
            local skill,speed,damage=at(ranks[19],n),at({0,1,1,2,2},n),if n==5 then 1 else 0
            if h.hero==131 or (h.hero==118 and api.profile.zulu_mod==nil) then
                skill+=h.level//7
                if h.level>=10 then damage+=1 end
                if h.level>=20 then speed+=1 end
            end
            each(e,r,s.first,s.first+20,function(f,t)
                if not troop(f) or f.count==0 then return end
                t.speed+=speed
                t.attack+=skill
                t.defense+=skill
                t.high+=damage
            end)
        end
    end
    -- 8030 a Grandmaster Warrior's commander and henchman.
    for _,s in all do
        if s.h.career.path==1 and s.h.career.level==5 then
            each(e,r,s.first,s.first+10,function(f,t)
                local captain=if s.id==0 then f.unit>=174 and f.unit<=182 else f.unit>=183 and f.unit<=191
                if f.unit<0 or not (captain or f.hex==20+10*s.id) then return end
                t.attack=t.attack*120//100
                t.defense=t.defense*120//100
                t.health=t.health*120//100
                t.low,t.high=t.low*120//100,t.high*120//100
                t.speed=t.speed*120//100
            end)
        end
    end
    -- 8862 the Hunter's shooters.
    for _,s in all do
        if hybrid(s.h,5) then
            each(e,r,s.first,s.first+20,function(f,t)
                if troop(f) and not f.summoned and (f.unit<174 or f.unit>191) and f.shooter then t.speed+=50 end
            end)
        end
    end
    -- 11506 the classes of the commanders. One cast less for everybody.
    for _,s in all do
        local o=s.officer
        if not o then continue end
        local v,p=o.traits,o.path
        each(e,r,s.first,s.first+20,function(f,t)
            if not captain(f) or f.count==0 then return end
            if t.casts>0 then t.casts-=1 end
            if bit32.btest(flags,128) then
                t.attack-=s.h.primary[0]-s.h.primary[0]//4
                t.defense-=s.h.primary[1]-s.h.primary[1]//4
            end
            t.attack=math.modf(t.attack*v[0]/100)
            t.defense=math.modf(t.defense*v[1]/100)
            t.speed=t.speed*v[4]//100+o.constant
            t.low,t.high=t.low*v[2]//100,t.high*v[2]//100
            t.health=t.health*v[3]//100
            if crew.shooter(p) then t.shooter,t.shots=true,24 end
            if p==4 or p==14 or p==24 then t.casts+=1 end
            if p==8 or p==18 or p==28 then t.undead,t.steady=true,true end
            if p==9 then t.circling,t.shooter,t.shots=false,false,0 end
            if p==16 and o.master then t.steady=true end
        end)
    end
    -- 31904 Ammo Supply.
    for _,s in all do
        if s.h.worn[5] and s.plan[3]>0 then hurry(e,r,s,if s.plan[3]==3 then 2 else 1) end
    end
end

local function opening(e: api.BattleStage,r: api.BattleStageResult)
    local all=sides(e)
    -- 4874 Ballistics includes upgraded fortifications.
    for _,s in all do
        local n=s.h.career.skills[10]
        if n>0 then
            each(e,r,s.first,s.first+20,function(f,t)
                if machine(f.unit) and f.count>0 then
                    t.health=if n==1 then t.health*3//2 elseif n==2 then t.health*7//4 elseif n==3 then t.health*2
                        elseif n==4 then t.health*5//2 else t.health*3
                end
                if e.fort>0 then t.attack+=at({2,3,4,6,8},n) end
                if f.shooter then t.high+=at({1,1,2,2,3},n) end
            end)
        end
    end
end

local function first(e: api.BattleStage,r: api.BattleStageResult)
    local all=sides(e)
    -- 6036 Artillery.
    for _,s in all do
        local n=s.h.career.skills[20]
        if n>0 then
            each(e,r,s.first,s.first+20,function(f,t)
                if f.unit==146 and f.count>0 then t.health+=at(ranks[20],n) end
            end)
        end
    end
    -- 6936 how much the First Aid Tent can heal in this battle.
    for _,s in all do
        local total,tent=1,false
        each(e,r,s.first,s.first+20,function(f,t)
            if f.unit==147 then tent=true end
            if f.count>0 and f.unit>=0 and (f.unit<146 or f.unit>149) then total+=f.count*t.health end
        end)
        if tent then
            local v=s.plan[7]
            local n=total//50+at({100,250,400,600,1000},s.h.career.skills[27])
            if v>0 then n=(n+at({300,600,1000},v))*at({110,115,125},v)//100 end
            local o=e.officers[s.id]
            if e.aided[s.id] and crew.passive(o,1) then n+=o.level*30*o.traits[6]//100 end
            r.budget[s.id]=math.clamp(n,0,2147483647)
        end
    end
    -- 7073 what the tent has taught the creatures.
    for _,s in all do
        if s.plan[8]==3 then
            each(e,r,s.first,s.first+20,function(f,t)
                if f.unit<0 or f.count==0 then return end
                t.attack+=f.treated[0]
                t.defense+=f.treated[1]
                t.health+=f.treated[2]*at({1,1,2,3,4,5,7},f.tier+1)
                local n=f.treated[3]*at({1,1,1,2,2,2,3},f.tier+1)
                t.low+=n
                t.high+=n
                t.speed+=f.treated[4]
            end)
        end
    end
    -- 8806 the Battlemage's war cry.
    for _,s in all do
        if hybrid(s.h,3) then
            each(e,r,21-s.first,41-s.first,function(f,t)
                if troop(f) and f.count>0 then
                    local reduced=t.health*90//100
                    if reduced>0 then t.health=reduced end
                end
            end)
            note(r,say("AC_Misc.Warcry ability",{damage=10,name=s.name}))
        end
    end
    -- 8840 the Hunter's message.
    for _,s in all do
        if hybrid(s.h,5) then note(r,say("AC_Misc.First Shot",{name=s.name})) end
    end
    -- 10485 what Hierophant and Ogre Leader do for the machines.
    for _,s in all do
        local o=s.officer
        if o then
            local hp,damage=o.level*15*o.traits[6]//100,(o.level//9+1)*o.traits[6]//100
            each(e,r,s.first,s.first+10,function(f,t)
                if f.count==0 then return end
                if f.unit==147 and crew.passive(o,1) then t.health+=hp end
                if f.unit==146 and crew.passive(o,6) then
                    t.health+=hp
                    t.low+=damage
                    t.high+=damage
                end
            end)
        end
    end
    -- 11993 the Astral Spirit's peace.
    for _,s in all do
        local o=s.officer
        if o and crew.passive(o,8) then
            local pct=100-(5+o.level//5+1+o.traits[6]//20-5)
            each(e,r,21-s.first,41-s.first,function(f,t)
                if not troop(f) or f.count==0 then return end
                if t.health>3 then t.health=t.health*pct//100 end
                local low,high=t.low,t.high
                if low>2 then t.low=math.max(1,low*pct//100) end
                if high>3 then t.high=math.max(t.low,high*pct//100) end
            end)
            note(r,say("AC_Misc.Pacifist_Ability",{damage=pct}))
        end
    end
    -- 12046 an Astral Spirit keeps one cast if a human defends.
    if e.defenderHuman then
        for _,s in all do
            local o=s.officer
            if o and o.faction==8 and o.magic>0 then
                each(e,r,s.first,s.first+10,function(f,t)
                    if f.unit==182+9*s.id then t.casts-=o.magic-1 end
                end)
            end
        end
    end
    -- 12559 the commanders of the computer cast nothing.
    for id=0,1 do
        if e.ai[id] or not e.present[id] then
            each(e,r,21*id,21*id+20,function(f,t)
                if captain(f) then t.casts=0 end
            end)
        end
    end
    -- 14592 spells and speed of complete sets, only with a human in the battle.
    if e.human then
        for _,s in all do
            local h=s.h
            local function whole(key: string): boolean
                return relics.count(h.worn,relics.sets[key])==#relics.sets[key]
            end
            local own,other=s.id,1-s.id
            -- Resolve the full suit after Warcry, even for a defending hero.
            if whole("battle") then
                each(e,r,s.first,s.first+20,function(f,t)
                    if troop(f) and f.count>0 then t.health+=5 end
                end)
            end
            if whole("light") then cast(r,"troops",own,spell.bless,50,1) end
            if whole("basilisk") then
                cast(r,"troops",other,71,2,1) -- Poison
                r.sound="POISON"
            end
            if whole("dark") then cast(r,"troops",other,spell.curse,50,1) end
            if whole("veil") then cast(r,"troops",own,api.draw(30,33),50,1) end
            if whole("pegasus") then
                -- The first eligible stack wins a tie. Read this battle's speeds.
                local slowest: Stats?=nil
                for i=s.first,s.first+10 do
                    local f,t=e.stacks[i],r.stacks[i]
                    if troop(f) and f.count>0 and t.speed>1 and (not slowest or t.speed<slowest.speed) then
                        slowest=t
                    end
                end
                if slowest then slowest.speed+=5 end
            end
        end
    end
    -- 16734 the Pendant of Dispassion.
    for _,s in all do
        if s.h.worn[100] then
            each(e,r,s.first,s.first+20,function(f,t)
                if not troop(f) then return end
                t.low+=1
                t.high+=1
            end)
        end
    end
end

local function last(e: api.BattleStage,r: api.BattleStageResult)
    local all=sides(e)
    -- 19112 efficiency of the war machines.
    local power={}
    for _,s in all do
        local _,n=workshop.shots(s.h,e.plans[s.id])
        power[s.id]=n
        each(e,r,s.first,s.first+20,function(f,t)
            if machine(f.unit) then t.health=t.health*n//100 end
        end)
    end
    -- 19629 the Crest of Valor helps the henchman.
    for _,s in all do
        if s.h.worn[50] then
            each(e,r,s.first,s.first+10,function(f,t)
                if f.unit<0 or f.hex~=20+10*s.id then return end
                t.attack=t.attack*115//100
                t.defense=t.defense*115//100
                t.health=t.health*115//100
                t.low,t.high=t.low*115//100,t.high*115//100
                t.speed=t.speed*115//100
            end)
        end
    end
    -- 31471. Fortification grants Defense and HP to all machines.
    for _,s in all do
        local n=s.plan[9]
        if n>0 then
            each(e,r,s.first,s.first+20,function(f,t)
                if not machine(f.unit) then return end
                t.defense+=at({5,10,20},n)
                t.health+=at({250,500,1000},n)
            end)
        end
    end
    -- 32093. Enhanced Arrows raises both damage bounds at level three.
    for _,s in all do
        local n=s.plan[5]
        if s.h.worn[5] and n>0 then
            each(e,r,s.first,s.first+20,function(f,t)
                if f.unit<0 or f.unit==145 or f.unit==147 or f.unit==148 or f.unit==149 then return end
                if n==3 then t.low+=n end
                t.high+=n
            end)
        end
    end
    -- 32178 the tent's Life Aura.
    for _,s in all do
        local n=s.plan[20]
        if s.h.worn[6] and n>0 then
            each(e,r,s.first,s.first+20,function(f,t)
                if not f.living then return end
                local hp=t.health*at({105,110,115},n)//100
                t.health=if hp==t.health then hp+1 else hp
            end)
        end
    end
    -- 32305, 32329. A single roll picks the spell at level one and the
    -- omitted spell at level two. Each distinct pair has the same chance.
    for side=0,1 do
        if side==1 and not e.present[side] then break end
        local pick=api.draw(0,2)
        local n=if e.present[side] then e.plans[side].levels[21] else 0
        for id=27,29 do
            local chosen=id==27+pick
            if (n==1 and chosen) or (n==2 and not chosen) or n==3 then
                cast(r,"machines",side,id,99,3,if id==29 then 33 else 66)
            end
        end
        if n==3 then
            for id=27,29 do cast(r,"army",side,id,1,3,if id==29 then 33 else 66) end
        end
    end
    -- 32489 the ultimate Magic Resistance Aura.
    for _,s in all do
        if s.plan[23]==3 then
            for i=18*s.id,18*s.id+17 do
                if e.beside[i]>=0 then
                    r.auras[i].bonus=power[s.id]//25
                    r.auras[i].glow=20
                end
            end
        end
    end
end

local function second(e: api.BattleStage,r: api.BattleStageResult)
    local all=sides(e)
    -- 3092 Pathfinding, 3333 Master Logistics.
    for _,s in all do
        if pace(s.h)>0 then hurry(e,r,s,-pace(s.h)) end
    end
    for _,s in all do
        if s.h.career.skills[2]==4 then hurry(e,r,s,-1) end
    end
    -- 8884 the Hunter's shooters.
    for _,s in all do
        if hybrid(s.h,5) then
            each(e,r,s.first,s.first+20,function(f,t)
                if troop(f) and not f.summoned and (f.unit<174 or f.unit>191) and f.shooter and t.speed>50 then t.speed-=50 end
            end)
        end
    end
    -- 31931 Ammo Supply.
    for _,s in all do
        if s.h.worn[5] and s.plan[3]>0 then hurry(e,r,s,if s.plan[3]==3 then -2 else -1) end
    end
end

local function stage(e: api.BattleStage,r: api.BattleStageResult,flags: number)
    if e.stage=="field" then field(e,r)
    elseif e.stage=="visible" then visible(e,r)
    elseif e.stage=="deployed" then deployed(e,r,flags)
    elseif e.stage=="opening" then opening(e,r)
    elseif e.stage=="first" then first(e,r)
    elseif e.stage=="last" then last(e,r)
    else second(e,r) end
end

return {stage=stage}
