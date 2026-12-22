--!strict
--@library
-- Advanced Classes, Check_Com_Masteries. Keep these percentages in their
-- original order so bonuses that apply to every attribute stay together.
local api = require("./api")
local ids = require("./ids")
local c = require("./commander")
local text = require("./ac_roles")
local names = {[0]="Untrained","Fighter","Ranger","Defender","Caster","Supporter","Leader","Scout","Undead","Fire Mage",
    [11]="Dragonslayer",[12]="Sniper",[13]="Retaliator",[14]="Arch Mage",[15]="Constructor",[16]="King",
    [17]="Prospector",[18]="Lich",[19]="Vampire",[21]="Paladin",[22]="Marksman",[23]="Avenger",[24]="Warden",
    [25]="Arcanist",[26]="General",[27]="Lancer",[28]="Necromant",[29]="Ancient"}
local specialists: {[number]: {number}} = {
    [4]={0,-20,10,-10,0,10,10}, [36]={10,0,-10,-20,0,10,10},
    [105]={10,10,-10,-10,0,0,10}, [128]={-10,-10,10,10,0,10,0},
}
local sets={{161,162,169},{163,168,165},{164,166,167}}
local sequence={5,7,3,1,6,4,2,8,9}
local aiClass={1,5,4,4,8,1,3,7,6}

local function ranged(p: number): boolean
    return p==2 or p==12 or p==22 or p==18
end

-- Attack, defense, damage, health, speed, spell, passive, aura, resistance.
local function progression(p: number,k: number,l: number,master: boolean): {number}
    if p==1 then return {100,70,120+k//4*3,90,100,60,60,50,0}
    elseif p==11 then return {100,70,150,90,90,70,70,60,10}
    elseif p==21 then return {100,80,140,100,85,80,50,70,15}
    elseif p==2 then return {120+k//2,75,100,90,100,75,75,50,0}
    elseif p==12 then return {145,70,110,80,90,60,75,50,5}
    elseif p==22 then return {135,80,65,80,90,60,75,50,5}
    elseif p==3 then return {85,120+k//2,80,110+k//4,90,75,90,50,10}
    elseif p==13 then return {90,130+k//4,80,110+k//5,90,90,90,60,10}
    elseif p==23 then return {80,140+k//4,80,120+k//5,90,90,90,60,10}
    elseif p==4 then return {75,85,75,90,80,119+k*2+l,110,50,20}
    elseif p==14 then return {80,90,80,90,80,139+k+l,110,60,20}
    elseif p==24 then return {80,90,80,100,100,139+k+l,110,60,20}
    elseif p==5 then return {75,110,75,100,110,100+k//2,120+k+(if master then 20 else 0),60,10}
    elseif p==15 then return {80,115,80,100,100,100+k//2,140+k//2,70,15}
    elseif p==25 then return {80,100,80,110,100,100+k//2,120+k,70,15}
    elseif p==6 then return {90,90,90,110,90,100,110,120+k,10}
    elseif p==16 then return {80,90,80,110,90,80,80,140,15}
    elseif p==26 then return {90,100,80,110,90,100,100,140,15}
    elseif p==7 then return {75,80,75,90,110+k//2,85,100,50,10}
    elseif p==17 then return {60,100,60,100,130,90,85,60,15}
    elseif p==27 then return {80,90,80,90,130,80,85,60,15}
    elseif p==8 then return {90,85,100,66+k,90,90,80,50,5}
    elseif p==18 then return {90,90,100,80+k//4,100,90,100,60,20}
    elseif p==19 then return {90+k//2,90,90,75+k//4,90,90,80,60,20}
    elseif p==28 then return {90,90,90,85+k//4,90,90,100,60,20}
    elseif p==9 then return {1,80,1,90+k//2,100,110+k*2,120,100,10} end
    return {100,100,100,100,100,100,100,100,0}
end

local function offer(e: api.OfficerCareer, r: api.OfficerCareerResult, p: number, k: number): number
    if k==0 or p>=10 then return p end
    local choices: {number} = {}
    if p==0 then
        r.prompt="Choose a Commander class. Right-click a class to inspect its mastery."
        choices={1,2,3,4,5,6,7}
        if e.leader.career.skills[ids.skill.necromancy]>0 then table.insert(choices,8) end
        if bit32.btest(r.unlock,1) then table.insert(choices,9) end
    elseif k>=30 then
        r.prompt="Choose a specialization for your "..names[p].."."
        if p~=9 then choices={p+10,p+20} end
        if p==8 then table.insert(choices,19) end
        if bit32.btest(r.unlock,2) then table.insert(choices,29) end
    end
    if #choices==0 then return p end
    local answer=e.answer
    if not e.leader.human and e.advance then
        answer=if p==0 then aiClass[e.npc.faction+1] else choices[1+e.roll%#choices]
        if not table.find(choices,answer) then answer=choices[1] end
    end
    if table.find(choices,answer) then return answer end
    for _,id in choices do r.candidates[id]=true end
    return p
end

local function career(e: api.OfficerCareer, r: api.OfficerCareerResult, flags: number)
    local n,h=e.npc,e.leader
    local l,k,p=n.level+1,math.min(9999,h.kills),h.commander
    if not names[p] then p=0 end
    r.unlock,r.riddle=e.unlock,e.riddle
    for id,name in names do
        r.name[id],r.details[id]=name,text.roles[id] or ""
    end
    if e.clue>0 and not bit32.btest(e.unlock,2) and e.roll%2==1 then r.message=text.clues[e.clue] end
    if e.guess>0 then
        r.riddle=if sequence[e.riddle+1]==e.guess then e.riddle+1 else 0
        if r.riddle==9 then
            r.riddle,r.unlock=0,bit32.bor(r.unlock,2)
            r.message="You solved the riddle. Ancient is available when a Commander specializes."
        end
    end
    for i=0,7 do r.ancient[i]=e.ancient[i] end
    local limit=3*l+17
    local extra=if h.hero==128 then l else 0
    for i=0,5 do if n.equipment[i]==149 then extra+=30 end end
    r.maximum=if p==29 then 9999 else limit+extra
    if e.advance and k<r.maximum then
        if p==29 then
            local i=e.roll%8
            r.ancient[i]=math.min(50000,r.ancient[i]+(if k>100 then 4 else 2))
        end
        k+=1
    end
    if k>=125 and not bit32.btest(r.unlock,1) then
        r.unlock=bit32.bor(r.unlock,1)
        r.message="125 defeated stacks unlock the Fire Mage class for new Commanders."
    end
    p=offer(e,r,p,k)
    if p==29 then r.maximum=9999 end
    r.path,r.kills,r.title=p,k,names[p]
    r.master=k>(if p==29 then 100 else limit//2)
    local values=progression(p,k,l,r.master)
    local all=if r.master and (p==18 or p==19 or p==28) then 20 else 0
    if p==29 then for i=1,8 do values[i]+=r.ancient[i-1] end end
    local delta=specialists[h.hero]
    if delta then
        for i,v in delta do values[i]+=v end
        r.speed=math.clamp(1+h.level//20,0,99)
    end
    if bit32.btest(flags,128) then
        for _,id in {3,4,6,7} do values[id]-=25 end
    end
    if h.worn[151] then
        values[6]+=25
        values[7]+=25
    end
    for _,id in {155,153,161,163,166,54} do if h.worn[id] then all+=10 end end
    if h.worn[50] then all+=15 end
    for _,set in sets do
        local pieces=0
        for _,id in set do if h.worn[id] then pieces+=1 end end
        if pieces>=2 then all+=10 end
    end
    for i=0,5 do
        local gear=n.equipment[i]
        if gear==150 then values[6]+=15+n.battles[i]//2
        elseif gear==153 or gear==155 or gear==152 then all+=10 end
    end
    if p~=12 and c.has(n.abilities,9) then
        values[3]-=15
        values[1]-=15
    end
    if ranged(p) and c.has(n.abilities,4) then values[3]+=10 end
    for i=1,8 do r.traits[i-1]=math.clamp(values[i]+all,1,50000) end
    if p==25 then r.traits[6]=math.max(1,r.traits[6]//2) end
    r.resistance=values[9]
end
return {career=career, ranged=ranged}
