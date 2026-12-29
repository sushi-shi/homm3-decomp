--!strict
--@library
-- The classes of the commanders in "advanced classes skills.erm".
local cells = require("./ac_battle_memory")
local api = require("./api")
local c = require("./commander")
local say = require("./text_ac_advanced_classes_skills").say

local specialists: {[number]: {number}} = {
    [4]={0,-20,10,-10,0,10,10}, [36]={10,0,-10,-20,0,10,10},
    [105]={10,10,-10,-10,0,0,10}, [128]={-10,-10,10,10,0,10,0},
}
local sets={{161,162,169},{163,168,165},{164,166,167}}
-- 37551 and 12596. The faction's spell follows changes to the Commander.
local spells = {37,27,17,21,39,15,43,53,69}
-- Shared with the bonus table. Commander factions follow town IDs.
local towns={"Paladin","Hierophant","TempleGuardian","Succubus","SoulEater","Brute","OgreLeader","Shaman","AstralSpirit"}
local mastery={"Fighter","Ranger","Defender","Caster","Supporter","Leader","Scout","Undead","FireMage"}

-- 18081 Check_Com_Masteries: attack, defense, damage, health, speed, spell,
-- passive and aura in percent, constant speed, chance to resist a spell and
-- protection from its damage.
local function progression(p: number,k: number,l: number,master: boolean): {number}
    if p==1 then return {100,70,120+k//4*3,90,100,60,60,50,-1,0,5}
    elseif p==11 then return {100,70,150,90,90,70,70,60,-1,10,15}
    elseif p==21 then return {100,80,140,100,85,80,50,70,-1,15,10}
    elseif p==2 then return {120+k//2,75,100,90,100,75,75,50,-1,0,5}
    elseif p==12 then return {145,70,110,80,90,60,75,50,1,5,10}
    elseif p==22 then return {135,80,65,80,90,60,75,50,0,5,10}
    elseif p==3 then return {85,120+k//2,80,110+k//4,90,75,90,50,1,10,20}
    elseif p==13 then return {90,130+k//4,80,110+k//5,90,90,90,60,1,10,20}
    elseif p==23 then return {80,140+k//4,80,120+k//5,90,90,90,60,1,10,20}
    elseif p==4 then return {75,85,75,90,80,119+k*2+l,110,50,0,20,20}
    elseif p==14 then return {80,90,80,90,80,139+k+l,110,60,1,20,20}
    elseif p==24 then return {80,90,80,100,100,139+k+l,110,60,1,20,20}
    elseif p==5 then return {75,110,75,100,110,100+k//2,120+k+(if master then 20 else 0),60,1,10,10}
    elseif p==15 then return {80,115,80,100,100,100+k//2,140+k//2,70,1,15,15}
    elseif p==25 then return {80,100,80,110,100,100+k//2,120+k,70,0,15,15}
    elseif p==6 then return {90,90,90,110,90,100,110,120+k,1,10,10}
    elseif p==16 then return {80,90,80,110,90,80,80,140,0,15,15}
    elseif p==26 then return {90,100,80,110,90,100,100,140,1,15,15}
    elseif p==7 then return {75,80,75,90,110+k//2,85,100,50,2,10,10}
    elseif p==17 then return {60,100,60,100,130,90,85,60,1,15,15}
    elseif p==27 then return {80,90,80,90,130,80,85,60,1,15,15}
    elseif p==8 then return {90,85,100,66+k,90,90,80,50,1,5,0}
    elseif p==18 then return {90,90,100,80+k//4,100,90,100,60,1,20,5}
    elseif p==28 then return {90,90,90,85+k//4,90,90,100,60,1,20,5}
    elseif p==19 then return {90+k//2,90,90,75+k//4,90,90,80,60,1,20,5}
    elseif p==9 then return {1,80,1,90+k//2,100,110+k*2,120,100,1,10,25}
    elseif p==29 then return {100,100,100,100,100,100,100,100,0,10,10} end
    return {100,100,100,100,100,100,100,100,0,0,5}
end

local function shooter(p: number): boolean
    return p==2 or p==12 or p==22 or p==18
end

local function weaken(v: {number})
    for _,id in {3,4,6,7} do v[id]-=25 end
end

local function basicLimit(path: number,level: number): number
    return if path==29 then 9999 else 3*level+17
end

-- Mastery uses the base cap. Pasis and each Helm of Immortality raise
-- the number of credits that can be kept, without moving that threshold.
local function creditLimit(h: api.Adventurer,n: api.Commander): number
    local level = n.level+1
    local limit = basicLimit(h.commander,level)
    if h.hero==128 and h.commander~=29 then limit+=level end
    for i=0,5 do
        if n.equipment[i]==149 then limit+=30 end
    end
    return math.min(9999,limit)
end

local function career(e: api.OfficerCareer, r: api.OfficerCareerResult, flags: number)
    local n,h=e.npc,e.leader
    r.spell=if e.selected>=0 then e.selected else spells[n.faction+1]
    local l,k,p=n.level+1,h.kills,h.commander
    r.master=k>(if p==29 then 100 else basicLimit(p,l)//2)
    local v=progression(p,k,l,r.master)
    local all=0
    if p==29 then
        for i=1,8 do v[i]+=e.ancient[i-1] end
        if e.inherited==5 then v[7]+=20 end
    elseif r.master and (p==18 or p==19 or p==28) then all=20 end
    v[6]+=5*e.opal
    v[7]+=5*e.opal
    local delta=specialists[h.hero]
    if delta then
        for i,bonus in delta do v[i]+=bonus end
        v[9]+=h.level//20+1
    end
    if bit32.btest(flags,128) then weaken(v) end
    local w=h.worn
    if w[151] then
        v[6]+=25
        v[7]+=25
    end
    for _,id in {155,153,161,163,166,54} do if w[id] then all+=10 end end
    if w[50] then all+=15 end
    for _,set in sets do
        local pieces=0
        for _,id in set do if h.worn[id] then pieces+=1 end end
        if pieces>=2 then all+=10 end
    end
    for i=0,5 do
        local gear=n.equipment[i]
        if gear==150 then v[6]+=15+e.pendant//2
        elseif gear==153 or gear==155 or gear==152 then all+=10 end
    end
    if p~=12 and c.has(n.abilities,9) then
        v[3]-=15
        v[1]-=15
    end
    if shooter(p) and c.has(n.abilities,4) then v[3]+=10 end
    for i=1,8 do
        local value=v[i]+all
        if i==7 and p==25 then value=math.modf(value/2) end
        r.traits[i-1]=math.clamp(value,if i==5 or i==8 then 0 else 1,50000)
    end
    r.maximum=creditLimit(h,n)
    r.constant,r.dwarf,r.golem=v[9],v[10],v[11]
end

-- 11946 and 11973 one more counted stack, 12367, 36030 and 36490 the choice of
-- a class after a battle.
local function growth(e: api.OfficerGrowth,r: api.OfficerGrowthResult)
    local p,k=e.path,e.kills
    r.path,r.kills,r.gain=p,k,-1
    if e.kind=="kill" then
        if e.credits>=4 or e.maximum<=k then return end
        r.counted,r.kills=true,k+1
        if p==29 then r.gain,r.amount=api.draw(1,8)-1,if k>100 then 4 else 2 end
        if k==0 and p==0 then r.step="first"
        elseif k==29 and p>0 and p<10 and (p~=9 or bit32.btest(e.unlock,2)) then r.step="promotion" end
    elseif e.kind=="pick" then
        if e.step=="first" and e.answer>0 then r.path=e.answer
        elseif e.step=="promotion" and e.answer>10 then
            r.path,r.kills=e.answer,0
            if e.answer==25 then r.step="passive" end
        end
    end
end

-- 12758. The computer trains its Commander before learning machine upgrades.
local function lesson(e: api.HeroLevel,result: api.HeroLevelResult)
    local h,n,r = e.leader,e.officer,result.officer
    if e.human or n.status=="absent" or e.level<6 or e.level>50 then return end
    local p,k = h.commander,h.kills
    r.train,r.path = true,p
    if p==0 then
        -- Fighter, Ranger, Defender, Leader, Scout, Undead, Fire Mage.
        local id=api.draw(1,7)
        if id==7 then id=api.draw(1,7) end
        r.path=({1,2,3,6,7,8,9})[id]
    end
    -- The coin and the credit are drawn at each level, even for a recruit.
    if api.draw(0,1)==1 and p>0 and p<10 and e.level==20 and k>29 then
        local id=api.draw(11,29)
        r.path=if id==20 then 22 elseif id==14 then 12 elseif id==24 then 28 else id
    end
    local more=api.draw(1,6)
    r.kills=math.min(k+(if p>0 then more else 0),creditLimit(h,n))
end

-- 18664 what the class can do in numbers. Preview shows the start values.
-- "table" is the text for the table of bonuses, which tells how to change the spell.
type Skill = {path: number, kills: number, master: boolean, speed: number, aura: number,
    total: number, unlocked: boolean, chance: number, distance: number, strength: number, spell: string, line: string,
    table: boolean?}

local function dodge(speed: number): number
    return if speed>=100 then 75 elseif speed>80 then 60 elseif speed>65 then 55 elseif speed>50 then 50 else speed
end

local function ability(s: Skill): string
    local p,k=s.path,s.kills
    if p==0 or (p==29 and not s.unlocked) then return "" end
    local n,stat=0,0
    if p==1 or p==2 then n=if s.master then 25 else 0
    elseif p==3 then n=if s.master then 50 else 0
    elseif p==4 or p==8 then n=1
    elseif p==6 then n,stat=4*s.aura//100,2*s.aura//100
    elseif p==7 then n=dodge(s.speed)
    elseif p==11 or p==21 then n=2*k+10
    elseif p==12 then n=math.clamp(k//7+7,0,50)
    elseif p==13 then n=k+5
    elseif p==15 then n,stat=k//40+1,if s.master then k else 0
    elseif p==16 then n=k//25+1
    elseif p==17 then n=s.chance
    elseif p==18 then n=k+10
    elseif p==19 then n=25
    elseif p==22 then n=k//50+(if s.master then 2 else 1)
    elseif p==23 then n=k//4+5
    elseif p==26 then n=k//10+20
    elseif p==27 then n=s.distance*(if k>=200 then 5 elseif k>=150 then 4 elseif k>=100 then 3 elseif k>=50 then 2 else 1)
    elseif p==28 then n,stat=k//10+3,s.strength
    elseif p==29 then n=s.total end
    if p==14 or p==24 then p=if s.table then 24 else 14 end
    return say("AC_Misc.Com_Battle_Text_"..p,{kills=n,stat=stat,spell=s.spell,newLine=s.line})
end

-- 18637 the words of a right click on the commander in battle.
local function note(e: api.StackDescription,r: api.StackDescriptionResult)
    local o=e.officer
    r.text=say("AC_Misc.Com_Battle_Text",{level=o.level,kills=o.kills,maxkills=o.maximum,
        class=if o.path>0 then say("AC_Misc.Commander_Opt_"..o.path) else say("AC_Misc.Commander_Opt_No_Class"),
        mastery=say(if o.master then "AC_Misc.Com_Mastery_active" else "AC_Misc.Com_Mastery_Disabled")})
        ..ability({path=o.path,kills=o.kills,master=o.master,speed=e.stack.speed,aura=o.traits[7],total=o.total,unlocked=e.ancientUnlocked,
            chance=e.chance,distance=e.distance,strength=e.reserve[cells.strength],spell=e.spell,line="\n"})
end

-- The values of a class at its start, as the windows show them.
local function preview(p: number,weak: boolean): {number}
    local v=progression(p,0,0,false)
    if weak then weaken(v) end
    for i=1,8 do if i~=5 and i~=8 then v[i]=math.max(1,v[i]) end end
    if p==25 then v[7]//=2 end
    return v
end

-- Attack, defense, damage, health and the chance to resist spells, then speed,
-- spells, passive ability, aura and the protection from spells.
local function columns(v: {number}): (string,string)
    return say("AC_Misc.Bonus_Table_Commander_Class",{Y90=v[1],Y91=v[2],Y92=v[3],Y93=v[4],Y86=v[10]}),
        say("AC_Misc.Bonus_Table_Commander_ClassII",{Y20=v[5],z30=if v[9]>=0 then "+" else "",Y24=v[9],
            Y21=v[6],Y22=v[7],Y23=v[8],Y87=v[11]})
end

-- 12434, 36201 and 36292 the window about a class. Its limit is 480 letters a text.
local function details(p: number,e: api.OfficerMenu,r: api.OfficerMenuResult,weak: boolean)
    local locked=(p==9 and not bit32.btest(e.unlock,1)) or (p==29 and not bit32.btest(e.unlock,2))
    r.page[0]=if locked then say(if p==9 then "AC_Misc.Play_Com_Opt_Secret" else "AC_Misc.Play_Com_Opt_Secret_1")
        else say("AC_Misc.Play_Com_Opt_"..p,{Z20=if p==29 and mastery[e.path] then say("AC_Misc.Ancient_"..mastery[e.path]) else ""})
    local stats=preview(p,weak)
    r.page[3]=say("AC_Misc.Bonus_Table_Commander_ClassIII",
        {Z5=if locked then say("AC_Misc.Bonus_Table_Secret_Class") else say("AC_Misc.Commander_Opt_"..p)})
    if locked then return end
    r.page[1],r.page[2]=columns(stats)
    r.page[4]=ability({path=p,kills=0,master=false,speed=5,aura=stats[8],total=0,unlocked=bit32.btest(e.unlock,2),
        chance=e.chance,distance=e.distance,strength=e.summons,spell=e.spell,line=""})
end

-- 12367, 36030 and 37774 the texts of the three windows.
local function menu(e: api.OfficerMenu,r: api.OfficerMenuResult,flags: number)
    if e.about>0 then
        details(e.about,e,r,bit32.btest(flags,128))
        return
    end
    if e.step=="passive" then
        r.title=say("AC_Misc.Arcanist_Passive_Text_Header",{Z20=say("AC_Misc.Bonus_Name_"..towns[e.faction+1])})
        for i=1,9 do r.names[i]=say("AC_Misc.Arcanist_Passive_"..i) end
        return
    end
    r.confirm=say("AC_Misc.Commander_Opt_Hint_Play")
    local fire,ancient=bit32.btest(e.unlock,1),bit32.btest(e.unlock,2)
    if e.step=="first" then
        r.title=say("AC_Misc.Commander_Opt_Text")
        for i=1,9 do
            local known=i<9 or fire
            r.names[i]=say(if known then "AC_Misc.Commander_Opt_"..i else "AC_Misc.Commander_Opt_Secret")
            r.hints[i]=say(if known then "AC_Misc.Commander_Opt_Hint_"..i else "AC_Misc.Commander_Opt_Hint_Secret")
            r.offered[i]=known
        end
        return
    end
    r.title=say("AC_Misc.Commander_Opt_Promo_Text")
    r.info=say("AC_Misc.Commander_Opt_Text_Info")
    r.former=say("AC_Misc.Commander_Opt_Text_Class",{class=say("AC_Misc.Commander_Opt_"..e.path)})
    local as=say("AC_Misc.Commander_Play_as")
    for i=11,29 do
        if i==20 then continue end
        r.names[i]=say(if i<29 or ancient then "AC_Misc.Commander_Opt_"..i else "AC_Misc.Commander_Opt_Secret")
        r.hints[i]=as.." "..r.names[i]
    end
    local classes={e.path+10,e.path+20}
    if e.path==8 then classes={18,19,28} elseif e.path==9 then classes={} end
    for _,id in classes do r.offered[id]=true end
    r.offered[29]=ancient
end

-- 34785 to 34912 the two secret classes. The steps are sums of the numbers 40
-- to 48 of the pictures in the first dialog.
local steps={44,90,132,172,217,260,301,348,396}
local function secret(e: api.OfficerSecret,r: api.OfficerSecretResult)
    r.unlock,r.clicks,r.sum=e.unlock,e.clicks,e.sum
    if e.kind=="kills" then
        if e.number<125 or bit32.btest(e.unlock,1) then return end
        r.unlock=bit32.bor(e.unlock,1)
        r.sound,r.message,r.picture="ULTIMATEARTIFACT.wav",say("AC_Misc.Fire_Mage_Unlocked"),true
    elseif e.kind=="click" then
        r.clicks,r.sum=e.clicks+1,e.sum+e.number
        if steps[r.clicks]==r.sum then
            if r.clicks>3 then r.music="Quest.wav" end
            if r.clicks==9 and not bit32.btest(e.unlock,2) then
                r.unlock=bit32.bor(e.unlock,2)
                r.sound,r.message,r.picture="ULTIMATEARTIFACT.wav",say("AC_Misc.Ancient_Com_Unlocked"),true
            end
        else
            if r.clicks>4 then r.music="Error.wav" end
            r.clicks,r.sum=0,0
        end
    elseif not bit32.btest(e.unlock,2) and api.draw(0,1)==1 and e.number>=0 and e.number<9 then
        r.message=say("AC_Misc.The_Riddle_"..e.number+1)
    end
end

-- The Arcanist's second passive belongs to that individual Commander.
local function passive(o: api.Officer, id: number): boolean
    return o.faction==id or bit32.btest(o.second,bit32.lshift(1,id))
end

return {career=career, growth=growth, lesson=lesson, menu=menu, secret=secret, note=note, shooter=shooter, passive=passive, dodge=dodge,
    ability=ability, preview=preview, columns=columns, mastery=mastery, towns=towns, spells=spells}
