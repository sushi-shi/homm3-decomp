--!strict
--@library
-- A spell borrows its caster's bonuses for the duration of a single cast.
local api = require("./api")
local say = require("./text_ac_advanced_classes_skills").say
local data = require("./ac_magic_data")
local relics = require("./ac_relics")
local growth = require("./ac_growth")
local power = require("./ac_spell_damage")
local tags = require("./text").tags
local count,sets,spells = relics.count,relics.sets,data.spells

local function at(row: {number},n: number): number
    return row[n] or 0
end

local skills: {[number]: number} = {[1]=15,[2]=14,[4]=16,[8]=17}
local school = power.school

local function rank(h: api.Adventurer,skill: number): number
    return math.min(3,h.career.skills[skill])
end

-- GetSpellRank (26875): the best school, without the terrain.
local function best(h: api.Adventurer,id: number): number
    local n=0
    for mask,skill in skills do
        if bit32.btest(spells[id][2],mask) then n=math.max(n,rank(h,skill)) end
    end
    return n
end

local function grandmage(h: api.Adventurer): boolean
    return h.career.path==2 and h.career.level==5
end

-- Calc_Magic_Strength (26909). "boosted" are the spell points a specialist of
-- Mysticism or Intelligence has added.
type Source = {read leader: api.Adventurer, read officer: api.Officer, read mana: number, read maximum: number}
local function source(e: api.BattleCast | api.BattleEstimate): Source
    return {leader=e.leader, officer=e.order.officer, mana=e.cast.mana, maximum=e.order.maximum}
end

local function strength(s: Source,week: number,area: number,boosted: boolean,flags: number): number
    local h=s.leader
    local ss,one=h.career.skills,h.worn
    local n=h.primary[2]
    if week==46 then n+=20 end
    if boosted then n+=20 end
    if one[57] then n+=5 end
    if one[141] then n+=20 end
    local orbs=count(h.worn,sets.orbs)
    if orbs>=3 then n+=3 end
    if orbs==4 then n+=7 end
    if grandmage(h) and s.mana>=s.maximum*95//100 then n+=15 end
    if s.officer.master then
        if s.officer.path==5 then n+=10 elseif s.officer.path==24 then n+=15 end
    end
    if s.officer.inherited==5 then n+=10 end
    n+=at({4,6,8,12,16},ss[25])
    for i=14,17 do n+=at({2,3,4,6,8},ss[i]) end
    n+=at({3,4,5,6,8},ss[18])+at({1,2,3,5,7},ss[7])
    n+=at({1,2,3,5,7},ss[24])+at({2,3,4,5,7},ss[8])+at({0,0,0,2,3},ss[11])
    if count(h.worn,sets.basilisk)>=3 then n+=5 end
    n+=h.discoveries[0]
    n=n*(if area<=36 then 120 elseif area<=72 then 110 elseif area<=108 then 100 elseif area<=144 then 85 else 80)//100
    if bit32.btest(flags,1) then n=n*75//100 end
    return math.max(1,n)
end

local function step(n: number,limits: {number}): number
    for i,limit in limits do if n<limit then return i-1 end end
    return #limits
end

-- CalcSpellScaling (26734): what the magic strength adds to a spell.
local less: {[number]: boolean} = {[27]=true,[28]=true,[30]=true,[31]=true,[32]=true,[33]=true,[54]=true}
local function scaling(h: api.Adventurer,id: number,ms: number): number
    for mask,orb in {[1]=79,[2]=81,[4]=82,[8]=80} do
        if h.worn[orb] and bit32.btest(spells[id][2],mask) then ms+=5 end
    end
    if id>=30 and id<=33 then return math.min(99,ms//4+7) end
    if id==36 then return math.min(100,ms//4+7) end
    if id==27 or id==28 then
        if ms>=30 then return math.min(99,ms//5+5) end
        return at({3,5,8},step(ms,{15,20,25}))
    end
    if id==54 then
        if ms>=40 then return math.min(95,ms//5+4) end
        return 2*step(ms,{15,20,25,30,35})
    end
    if id==29 then
        if ms>=110 then return ms*3//10-10 end
        return at({2,5,8,10,12,15,17,20},step(ms,{20,25,30,40,50,65,85,100}))
    end
    if id>=43 and id<=47 or id==55 then return step(ms,{25,30,35,45,55,70,90,105,130,160,200,250}) end
    if id==41 or id==42 then return step(ms,{25,65,105,160,250}) end
    if id>=49 and id<=52 or id==58 then return step(ms,{40,70,120,180,250}) end
    if id==53 then return if ms>=150 then ms//30 else step(ms,{35,45,75,110}) end
    if id==48 then return if ms>=175 then ms//30 else step(ms,{35,55,95,135}) end
    if id>=66 then return if ms>=50 then ms//25 elseif ms>=30 then 1 else 0 end
    return 0
end

-- The change of the spell table for the scaling, with its sign.
local function change(h: api.Adventurer,id: number,ms: number): number
    local n=scaling(h,id,ms)
    return if less[id] then -n else n
end

-- Calc_Summoning_Power (27530): the health of the elementals of a hero.
local function summoning(h: api.Adventurer,id: number,ms: number,upgrade: number): number
    local i=id-65
    local n=(ms*20+({100,200,300,500,750,1000})[h.career.skills[({14,17,16,15})[i]]+1])*({150,200,100,50})[i]//100
    if h.worn[({81,80,82,79})[i]] then n=n*5//4 end
    if h.hero==88 or h.hero==129 then n=n*(122+3*h.level)//100 end
    n=n*(100+4*upgrade)//100
    if h.worn[143] then n+=1000 end
    return math.clamp(n,1,2147483647)
end

local function summon(e: api.BattleCast | api.BattleEstimate,r: {quantity: number, creature: number},
                      flags: number,adventure: boolean)
    local cast,h,order=e.cast,e.leader,e.order
    if cast.spell<66 or cast.spell>69 or cast.elementalHp<=0 then return end
    local ms=strength(source(e),order.week,order.area,order.boosted,flags)
    local health=summoning(h,cast.spell,ms,order.upgrade)
    local unit,hp=cast.elemental,cast.elementalHp
    -- 27286-27293 require an Expert cast and Grandmaster in the school.
    -- WoG 74 keeps the unit chosen on the map, including a ReMagic messenger.
    if adventure then
        if r.creature==cast.messenger and cast.messengerHp>0 then
            unit,hp=cast.messenger,cast.messengerHp
        end
    elseif cast.mastery==3 and cast.greaterHp>0 and h.career.skills[({14,17,16,15})[cast.spell-65]]==5 then
        unit,hp=cast.greater,cast.greaterHp
    end
    r.creature,r.quantity=unit,(health+hp-1)//hp
end

-- Spell_Trainer_Calc (33018): the spells a hero can improve in one battle and
-- the chance for each cast.
local function training(h: api.Adventurer): (number,number)
    local ss,one=h.career.skills,h.worn
    local adventurer=growth.adventurer[h.hero]
    local mage=not adventurer and h.profession%2==1
    local chance=h.points[1]+(if mage then 40 elseif adventurer then 25 else 10)
    local quota=if mage then 1 else 0
    if ss[18]>0 then
        chance+=25
        quota+=step(ss[18],{1,3,5})
    end
    if one[77] or one[139] then chance+=15 end
    if one[76] or one[139] then quota+=1 end
    if h.career.path==3 or h.career.path==6 or grandmage(h) then quota+=1 end
    if math.max(ss[14],ss[15],ss[16],ss[17])<2 then chance-=25 end
    -- Dead in the original (never true, 33092): more spells as a reward of an Arena.
    return quota,math.clamp(chance,0,100)
end

-- 27722, 27916 and 29844: what allows a side more than one cast a round.
local step7: {[number]: number} = {[15]=7,[16]=8,[20]=10,[19]=15,[22]=13,[23]=12,[21]=10,[24]=15,[13]=10,[17]=10,[18]=16,[38]=12,[39]=12}
local gifted: {[number]: number} = {}
for _,id in {10,25,59,61,77,95,108,120,139} do gifted[id]=5 end
for _,id in {9,14,24,33,40,46,63,107,137} do gifted[id]=10 end
gifted[88],gifted[129]=25,25
local weekSchool: {[number]: number} = {[37]=2,[38]=4,[39]=8,[40]=1}

local function forces(e: api.BattleCast,r: api.BattleCastResult,flags: number)
    local human,week=e.order.humanBattle,e.order.week
    local h,f=e.leader,r.force
    -- 30254 and 33114 run even on a stack order. The school still
    -- rolls for a stack without a hero. The Trainer needs a human.
    f.weekSchool=if human then weekSchool[week] or 0 else 0
    f.quickLesson=human and e.cast.hero>=0 and h.human and bit32.btest(flags,1)
    if human then f.hastened,f.slowed=false,false end
    if e.cast.hero<0 then return end
    -- 3024 and 8108. A Battlemage and a Druid are Masters of magic too.
    -- A Grandmaster Mage gets a cast each round instead.
    f.master=bit32.btest(h.career.path,2) and h.career.level==4
    local needed=gifted[h.hero]
    f.special=needed~=nil and h.level>=needed
    local id=h.spellSpecialty
    if id>=13 and id<=39 and id~=37 and e.known then
        f.expert=h.level//(step7[id] or 1)
    end
    if not human then return end
    -- 14119 and 14155. Either human player enables the set for both sides.
    local tomes=count(h.worn,sets.tomes)
    f.tomes=tomes==4 or tomes==3 and api.draw(0,99)<50
    f.week=if week==34 then 1 elseif week==41 then 2 else 0
    r.opening=if week==31 then 41 elseif week==32 then 43 elseif week==33 then 46 else 0
end

-- The question for a specialist of Mysticism or Intelligence (26606).
local function kind(id: number): number
    if id>=15 and id<=26 then return 1 end
    if less[id] or id==36 then return 2 end
    if id>=41 and id<=53 or id==55 then return 3 end
    return if id>=66 and id<=69 then 4 else 0
end

local function focus(h: api.Adventurer): boolean
    return h.specialty==8 or h.specialty==24
end

local function offer(e: api.BattleCast,r: api.BattleCastResult,flags: number)
    local s,h,id,order=source(e),e.leader,e.cast.spell,e.order
    local form=if id>=10 then kind(id) else 0
    if not h.human or not focus(h) or form==0 or order.automatic or e.battle.quick then return end
    local cost=order.costs[rank(h,skills[school(id)])]
    if 2*cost>=s.mana then return end
    local ms=strength(s,order.week,order.area,false,flags)
    local more=strength(s,order.week,order.area,true,flags)
    local gain=0
    if form==1 then
        -- H3_Calc_Vanilla_Bonus_Spell_Damage (14030).
        local n=h.primary[2]*e.cast.factor+e.cast.effect[best(h,id)]
        n=n*({100,110,120,130,140,150})[h.career.skills[25]+1]//100
        if h.worn[({[1]=79,[2]=81,[4]=82,[8]=80})[school(id)]] then n=n*125//100 end
        gain=n*125//100-n
    elseif form==4 then
        gain=summoning(h,id,more,order.upgrade)-summoning(h,id,ms,order.upgrade)
    else
        gain=scaling(h,id,more)-scaling(h,id,ms)
    end
    if gain==0 then
        r.notice=say("AC_Misc.Failed Spend Spell Points",{})
    elseif gain>0 then
        r.charge=cost
        local part=say(({"AC_Misc.Cast Damage","AC_Misc.Cast Percentage","AC_Misc.Cast Stat","AC_Misc.Cast Summon"})[form],{Y2=gain})
        r.prompt=say("AC_Misc.Spend Spell Points",{Y19=cost,Z3=part})
    end
end

-- 28340. Level and Power, a flat addition and the divisor.
local expert: {[number]: {number}} = {[43]={0,10},[46]={0,10},[53]={0,20},[41]={0,25},[42]={0,25},[47]={5,10},
    [44]={5,10},[55]={5,10},[45]={0,10},[48]={0,25}}
-- A lesson modifies the hero's actual spell rank. Land Mine and Fire Wall
-- already include their improvements in the turn sheet.
local lesson: {[number]: number} = {[27]=-1,[43]=1,[41]=1,[42]=1,[44]=1,[45]=1,[46]=1,[28]=-1,[29]=1,[53]=1,[54]=-1,[47]=1,
    [66]=1,[67]=1,[68]=1,[69]=1,[30]=-1,[31]=-1,[32]=-1,[33]=-1,[38]=80,[39]=100,[48]=1,[55]=1,[49]=1,[50]=1,[51]=1,[52]=1,
    [56]=5,[37]=5,[13]=0,[11]=0}
local function track(id: number): number
    if id>=30 and id<=33 then return 30 end
    return if id>=66 then 66 else id
end
-- 30316 the spells with the new duration.
local fixed: {[number]: boolean} = {[35]=true,[37]=true,[38]=true,[39]=true,[40]=true,[47]=true,[56]=true,[57]=true,[59]=true}

-- 38960. A blessing or a curse that is cast again first ends the old one, even
-- where the new one is weaker, shorter or resisted.
local renewed: {[number]: number} = {[28]=15,[30]=15,[44]=15,[53]=15,[58]=15,[29]=14,[31]=14,[43]=14,[55]=14,[42]=14,[52]=14,
    [32]=16,[41]=16,[48]=16,[49]=16,[45]=16,[27]=17,[33]=17,[46]=17,[50]=17,[54]=17}
local curse: {[number]: boolean} = {[42]=true,[52]=true,[45]=true,[50]=true,[54]=true}

local function begin(e: api.BattleCast,out: api.BattleCastResult,flags: number)
    local s,h,id,order=source(e),e.leader,e.cast.spell,e.order
    local r,practice=out.change,out.practice
    local state=practice.state
    local f=state.force[order.side]
    if id<10 then return end
    local mass=renewed[id]
    if mass then r.renew=if e.cast.mastery<3 then "target" elseif curse[id] then "enemy" else "own" end

    if h.human then
        local w=h.worn
        if id==38 and count(w,sets.light)>=5 or id==39 and count(w,sets.dark)>=5 then
            r.factor=r.factor*3//2
        elseif id==36 and count(w,sets.veil)==3 then
            r.mirror=true
        elseif id==48 and count(w,sets.angels)>=5 or id==53 and w[151] then
            r.effect+=2
        elseif id==43 and count(w,sets.battle)>=4 then
            r.effect+=4
        elseif id==27 and w[41] or id==54 and w[56] then
            r.effect-=5
        end
        -- Automatic combat still receives ordinary, unpaid scaling.
        r.effect+=change(h,id,strength(s,order.week,order.area,order.boosted,flags))
    end

    local row=expert[id]
    if row and h.spellSpecialty==id and not e.battle.quick then
        r.effect+=(h.level+h.primary[2]+row[1])//row[2]
    end

    -- 30078
    if order.week==30 and id==53 and not f.hastened then
        f.hastened,r.pace=true,1
    elseif order.week==29 and id==54 and not f.slowed then
        f.slowed,r.pace=true,-1
    end
    -- 30254
    if f.weekSchool>0 then
        r.elemental=api.draw(0,99)<25 and not f.grand and school(id)==f.weekSchool
    end

    if not bit32.btest(flags,1) or not h.human then return end
    local n=lesson[id]
    local key=track(id)
    if n then r.effect+=n*practice.upgrade[key] end
    -- The roll earns practice. Existing improvements always work.
    if e.battle.quick and api.draw(0,99)>=30 then return end
    local quota,chance=training(h)
    if quota==0 or api.draw(0,99)>=chance then return end
    if n then
        r.lesson=true
        practice.progress[key]+=1
    end
end

local lines: {[number]: string} = {[27]="Shield",[43]="Bloodlust",[41]="Bless",[42]="Curse",[44]="Precision",[45]="Weakness",
    [46]="Stoneskin",[28]="AirShield",[29]="FireShield",[53]="Haste",[54]="Slow",[47]="Disrupting",[66]="Summoning",[30]="Protection",
    [38]="Resurrection",[39]="Animation",[48]="Prayer",[55]="Slayer",[49]="Mirth",[50]="Sorrow",[51]="Fortune",[52]="Misfortune",
    [56]="Frenzy",[37]="Cure",[13]="FireWall",[11]="LandMine"}
local units: {[number]: number} = {[29]=50,[66]=4,[38]=80,[39]=100,[56]=5,[37]=5,[13]=35,[11]=50}

-- Calc_Spell_Duration (30382) replaces power and artifacts.
local function lasting(h: api.Adventurer): number
    local n=h.primary[2]+13
    for item,bonus in {[76]=5,[77]=10,[78]=15,[139]=100} do if h.worn[item] then n+=bonus end end
    for i=14,17 do if h.career.skills[i]>=3 then n+=2 end end
    if h.career.skills[25]==5 then n+=10 end
    return n//8
end

-- The first round doubles this Bloodlust's bonus. Other affected
-- spells have a fixed increment, independent of their duration.
local function pulse(e: api.BattleCast,r: api.CastBonus)
    local spell=e.cast.spell
    if spell==12 then
        r.health=(e.health+1)//2
        r.damage=math.max(0,e.tier+2)
    elseif spell==46 then r.defense=5
    elseif spell==43 then r.attack=e.cast.effect[3]
    elseif spell==53 then r.speed=1
    elseif spell==54 then r.speed=-1
    elseif spell==24 then r.morale=-1
    elseif spell==25 then r.morale=1 end
end

local function finish(e: api.BattleCast,out: api.BattleCastResult,flags: number)
    local h,id,order=e.leader,e.cast.spell,e.order
    local r,practice=out.finish,out.practice
    local state=practice.state
    local f=state.force[order.side]
    local messages=0
    local function log(sound: string,text: string)
        local entry=r.messages[messages]
        entry.sound,entry.text=sound,text
        messages+=1
    end
    local spent=order.spent
    local function again(sound: string,key: string)
        spent=false
        r.recast=true
        f.casts+=1
        log(sound,say(key,{}))
    end
    local cast=id>=10

    -- 8071 and 8123
    if spent and f.master and not order.elemental then
        f.master=false
        again("FORTUNE.wav","AC_Misc.Master Mage Extra Cast")
    end
    if spent and cast and f.grand then
        f.grand=false
        again("FORTUNE.wav","AC_Misc.Grandmaster Mage Extra Cast")
    end
    -- 14679
    if spent and f.tomes and not f.grand and f.week==0 and not order.elemental and not f.master then
        f.tomes=false
        again("LUCK.wav","AC_Misc.Elemental Sets Extra")
    end
    -- 20773 the Magic Arrow of a Master gets stronger with every stack it
    -- destroys, twice in a battle.
    if id==15 and h.human and not e.battle.quick and order.arrow and state.arrows<2 and order.arrows<=4*h.level then
        state.arrows+=1
        r.arrow=true
        log("CLIMAX.wav",say("AC_Misc.Arrow damage increase",{increment=2}))
    end
    -- 24772. A Master of Fire may cast again after removing an obstacle.
    if id==64 and h.human and not e.battle.quick and h.career.skills[14]>=4 then
        if api.draw(0,99)<h.primary[2]+30 and spent and not f.grand then
            spent,r.recast=false,true
            log("FORTUNE.wav",say("AC_Misc.Obstacle cast",{}))
        end
    end

    -- 27952 to 28227. Spend the unrestricted grant first. The spell
    -- just cast must stay available until the game has resolved it.
    if spent and cast and not e.battle.quick and not f.grand and f.week==0 and not order.elemental and not f.tomes and not f.master then
        local function ready(n: number,levels: {number}): boolean
            return n==0 or n<6 and h.level>=levels[n]
        end
        if f.special then
            f.special=false
            again("FORTUNE.wav","AC_Misc.Specialists Extra Cast")
        elseif f.expert>0 then
            f.expert-=1
            again("FORTUNE.wav","AC_Misc.Specialists Extra Cast")
            local own=h.spellSpecialty
            if own>=13 and own<=39 and id~=own then
                for i=10,69 do if i~=own then r.closed[i]=true end end
            end
        elseif h.specialty==25 and ready(state.sorcery,{20,40,50,80,100}) then
            if api.draw(0,100)<h.level+9 then
                state.sorcery+=1
                again("FORTUNE.wav","AC_Misc.Sorcery Specialists Extra")
                r.closed[10],r.closed[12],r.closed[14]=true,true,true
                for i=27,69 do r.closed[i]=true end
            end
        elseif h.specialty>=14 and h.specialty<=17 and ready(state.elemental,{25,40,60,80,100}) then
            if api.draw(0,100)<h.level+9 then
                state.elemental+=1
                again("FORTUNE.wav","AC_Misc.Elemental Specialists Extra")
                if skills[school(id)]~=h.specialty then
                    for i=10,69 do if skills[school(i)]~=h.specialty then r.closed[i]=true end end
                end
            end
        end
    end
    if spent and order.elemental and order.week>=37 and order.week<=40 then
        again("FORTUNE.wav","AC_Misc.Magic Week Extra Cast")
    end
    if spent and f.week>0 and not f.grand then
        f.week-=1
        again("","AC_Misc.Magic Week Extra Cast")
    end
    if bit32.btest(flags,8) and id>=27 and id<=62 and not fixed[id] then r.turns=lasting(h) end

    if not bit32.btest(flags,1) or not h.human then return end
    local quota,chance=training(h)
    local function full(): boolean
        return quota>=1 and quota<=7 and state.lessons>=quota
    end
    if order.lesson then
        local key=track(id)
        local goals=data.targets[key]
        if cast and goals and not full() and table.find(goals,practice.progress[key]) then
            local n=practice.upgrade[key]+1
            practice.upgrade[key]=n
            state.lessons+=1
            log("CLIMAX.wav",say("AC_Spells.Trainer_"..lines[key],{damage=n*(units[key] or 1)}))
        end
    end
    -- 34240 damage spells learn from the last stack they have hit.
    local spell=order.hitSpell
    if spell<15 or not cast or quota==0 or api.draw(0,99)>=chance or full() then return end
    local free=spell==19 or spell>=24
    if e.subject.life=="absent" or e.subject.life=="alive" and not free then return end
    local ring=h.worn[139]
    local over=practice.progress[spell]-h.level-(if ring or h.worn[78] then 5 else 0)
    -- The scripts draw this for every spell that may grow, also below the level
    -- of the hero, and the luck of Chain Lightning (34428) for all spells.
    local function grows(): boolean
        return api.draw(0,10)>over
    end
    local done=false
    if spell~=18 and not free and (e.tier>0 or spell~=22 and spell~=23) then done=grows() end
    local lucky=api.draw(0,3)==3
    if spell>=24 or spell==18 and e.tier>2 or spell==19 and lucky and h.career.skills[15]>0 then done=grows() end
    if not done then return end
    practice.progress[spell]+=if ring then 2 else 1
    practice.upgrade[spell]=practice.progress[spell]
    state.lessons+=1
    log("CLIMAX.wav","{"..e.name.." "..say("AC_Spells.Trainer",{damage=if ring then 2 else 1,damage2=practice.progress[spell]}).."}")
end

local function order(e: api.BattleCast,r: api.BattleCastResult,flags: number)
    if e.step=="offer" then
        offer(e,r,flags)
    elseif e.step=="begin" then
        begin(e,r,flags)
        -- 39086. Clone reserves 18 points for the ordinary mana charge.
        if e.cast.spell==65 and e.order.humanBattle and e.subject.life=="alive" then
            local cost=e.health//2000
            r.change.mana=math.max(18,r.change.mana-cost)
            r.notice=tags(e.name.." casts clone and it cost additional {~r}"..(0-cost).."{~} spell points.")
        end
    elseif e.step=="resolve" then
        finish(e,r,flags)
    end
end

-- 32945 the list of the learned spells, dialog 88.
local function study(e: api.SpellBook,r: api.SpellBookResult,flags: number)
    if not bit32.btest(flags,1) then return end
    local quota,chance=training(e.leader)
    local v: {[string]: string|number} = {}
    local function put(n: number,id: number,unit: number)
        v["Y"..n]=if unit==0 then e.progress[id]+100 else e.upgrade[id]*unit
        v["Y"..(n+1)]=e.progress[id]
    end
    for _,row in {{10,27,1},{12,46,1},{14,54,1},{16,38,80},{18,39,100},{20,24,0},{22,23,0},{24,18,0},{26,66,100},{28,30,1},{68,50,1},
        {30,41,1},{32,45,1},{34,48,1},{64,49,1},{76,37,5},{36,16,0},{38,20,0},{40,43,1},{42,42,1},{44,29,50},{72,52,1},{74,56,5},
        {66,55,1},{46,21,0},{48,22,0},{78,11,50},{80,13,35},{82,26,0},{50,53,1},{52,47,1},{54,44,1},{56,28,1},{70,51,1},{58,25,0},
        {60,17,0},{62,19,0}} do
        put(row[1],row[2],row[3])
    end
    for i,key in {"Fire","Earth","Air","Water"} do r.pages[i-1]=say("AC_Spell_Upgrades."..key,v) end
    r.pages[4]=say("AC_Spell_Upgrades.Upgrade_List_Title",{upg=quota,chance=chance})
    r.pages[5]=say("AC_Spell_Upgrades.FireExtra",v)
end

return {best=best, change=change, less=less, skills=skills, summoning=summoning, training=training,
    pulse=pulse, forces=forces, order=order, summon=summon, study=study,
    strength=strength, scaling=scaling, school=school}
