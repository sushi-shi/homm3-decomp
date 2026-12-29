--!strict
--@library
-- What a hero's specialty is worth now: the message behind its picture in the
-- hero window. A left click shows a message, a right click a popup.
local api=require("./api")
local say=require("./text_ac_advanced_classes_skills").say

type Values={[string]:string|number}
local skillPicture,spellPicture,unitPicture=20,9,21

-- 12839 uses the rank table, with the final halving for Necromancy.
local worth = require("./ac_rates").value
-- Three percent of the skill's value per level, five for Estates.
local function gain(h:api.Adventurer,skill:number):number
    local row=worth[skill]
    local value=if row then row[h.career.skills[skill]] or 0 else 0
    if skill==12 then value//=2 end
    return h.level*(if skill==13 then 5 else 3)*value//100
end

-- 28697: hero levels for one more cast of a damage spell and of the two that raise the dead.
local levels:{[number]:number}={[13]=10,[15]=7,[16]=8,[17]=10,[18]=16,[19]=15,[20]=10,[21]=10,[22]=13,[23]=12,[24]=15}
local casting:{[number]:string}={[13]="Fire Wall",[15]="Magic Arrow"}
-- The effect of the others: a share of Spell Power and level. Weak creatures gain more.
local effects:{[number]:{any}}={
    [41]={"Bless",25,0,0},[42]={"Curse",25,0,0},[43]={"Bloodlust",10,0,0},[44]={"Precision",10,5,0},
    [45]={"Weakness",10,0,0},[46]={"Stoneskin",10,0,0},[47]={"Disrupting Ray",8,5,2},[48]={"Prayer",25,0,0},
    [53]={"Haste",20,0,0},[55]={"Slayer",10,5,0},
}
local schools:{[number]:string}={[14]="Fire",[15]="Air",[16]="Water",[17]="Earth"}
local plain:{[number]:string}={
    [1]="Archery",[2]="Logistics",[3]="Scouting",[9]="Luck",
    [12]="Necromancy",[22]="Offense",[23]="Armorer",[24]="Intelligence",[26]="Resistance",
}

local function single(n:number):number
    local x=string.unpack("<f",string.pack("<f",n))
    return x::number
end

-- 9863 and 9951. "tier" counts from 0. The game works with single precision
-- numbers, which now and then lose a point.
local function stats(level:number,tier:number,attack:number,defense:number):(number,number,number,number)
    level=math.max(1,level)
    local share=single(single(single(level)/(tier+1))*single(0.05))
    local base=level//7+2
    return base+math.floor(single(share*attack)),base+math.floor(single(share*defense)),
        level//(({[0]=16,15,13,12,10,7,5})[tier] or 5),level+9
end

local function skillText(e:api.HeroDetail):(string?,number,number)
    local h,skill=e.leader,e.subject
    local level,name,own=h.level,e.name,say(if e.female then "AC_Misc.her" else "AC_Misc.his")
    local function told(key:string,values:Values):(string?,number,number)
        values["Z-1"],values["Z-5"]=name,own
        return say("AC_Misc."..key.." Specialist",values),skillPicture,3*skill+5
    end
    if skill==0 then return told("Pathfinding",{Y49=level//2+5,Y47=level//15+1})
    elseif skill==4 then return told("Diplomacy",{Y48=level//4+1,Y49=level//10+1,Y50=level//2+1})
    elseif skill==5 then return told("Nobility",{Y48=3*level})
    elseif skill==7 then return told("Wisdom",{})
    elseif skill==8 then return told("Mysticism",{Y50=level//2+1})
    elseif skill==13 then return told("Estates",{Y71=gain(h,skill),Y50=level//10+1})
    elseif skill==18 then return told("Scholar",{Y48=level//5+1})
    elseif skill==19 and (e.leader.hero==131 or e.leader.hero==118) then return told("Warfare",{})
    elseif skill==21 then return told("Learning",{Y71=gain(h,skill)})
    elseif skill==27 then return told("First Aid",{Y47=level+10,Y48=(level+10)//15+1})
    elseif skill==25 or schools[skill] then
        local times=1+(if level>=25 then 1 else 0)+(if level>=40 then 1 else 0)
            +(if level>=60 then 1 else 0)+(if level>=80 then 1 else 0)
        local values:Values={Y16=math.min(100,level+9),Y17=times}
        if skill==25 then
            values.Y71=gain(h,skill)
            return told("Sorcery",values)
        end
        values.Z3=say("AC_Misc."..schools[skill])
        return told("Elemental",values)
    end
    -- Leave unsupported custom specialties to the hero's own description.
    local title=plain[skill]
    if not title then return nil,-1,0 end
    local values:Values={["Z-1"]=name,["Z-3"]=say("AC_Misc."..title),["Z-5"]=own}
    if skill==9 then
        if h.hero~=127 then return nil,-1,0 end
        values.Y49=level+10
        return say("AC_Misc.Luck_Specialists",values),-1,0
    elseif skill==3 then
        values.bonus=4*level+75
        return say("AC_Misc.Specialist 2",values),-1,0
    end
    values.Y71=gain(h,skill)
    return say(if skill==24 then "AC_Misc.Specialist 3" else "AC_Misc.Specialist 1",values),-1,0
end

local function commanderText(e:api.HeroDetail):string?
    local level=e.leader.level
    local values:Values={["Z-1"]=e.name,Y50=level//20+1}
    local kind
    if e.leader.hero==4 then kind,values.Y53=1,level//2+5
    elseif e.leader.hero==36 then
        kind,values.Y54,values.Y53=2,math.clamp(level//2+30,30,100),math.clamp(level//2+50,50,95)
    elseif e.leader.hero==105 then kind,values.Y53=3,2*level+73
    elseif e.leader.hero==128 then kind,values.Y53=4,level
    else return nil end
    return say("AC_Misc.Commander Specialist_"..kind,values)
end

local function spellText(e:api.HeroDetail):(string?,number,number)
    local h,spell=e.leader,e.subject
    local level,power=h.level,h.primary[2]
    if spell==2 then return commanderText(e),-1,0 end
    local own=say(if e.female then "AC_Misc.her" else "AC_Misc.his")
    local values:Values={["Z-1"]=e.name,["Z-2"]=own,Z3=if spell>=0 and spell<70 then api.name("spell",spell) else ""}
    local key
    if levels[spell] then
        key=casting[spell] or "Spell"
        values.Y16,values.casts=level//levels[spell],levels[spell]
    elseif effects[spell] then
        local row=effects[spell]
        key=row[1]
        local n=(power+level+row[3])//row[2]+row[4]
        values.Y16,values.Y17,values.Y18,values.Y19=n,n+3,n+2,n+1
    elseif spell==38 or spell==39 then
        key=if spell==38 then "Resurrection" else "Animate"
        values.Y16,values.casts=(power+level)*20,12
    elseif spell==57 then key="Crit Damage"
    elseif h.hero==88 or h.hero==129 then
        key="Summoning Earth"
        values.Health=25+3*level
    elseif h.hero==25 then key="Cure"
    elseif h.hero==40 then key="Hypnotize"
    else return nil,-1,0 end
    return say("AC_Misc."..key.." Specialist",values),spellPicture,spell
end

-- Set_Creature_Upgrades_ACM, line 10076. The Conflux upgrades are
-- separated from their base units in the creature table.
local successors: {[number]: number} = {
    [128]=121,[132]=121,[129]=125,[133]=125,[130]=129,[134]=129,[131]=123,[135]=123,[141]=127,
}

local function talent(e:api.HeroDetail,r:api.DetailNote)
    local h=e.leader
    local level=h.level
    local text:string?,picture,item=nil,-1,0
    if e.ability==0 then text,picture,item=skillText(e)
    elseif e.ability==3 then text,picture,item=spellText(e)
    elseif e.ability==2 then
        -- 9737
        text=say("AC_Misc.Economy Specialist",{["Z-1"]=e.name,Y50=level//10+1})
    elseif e.ability==1 and e.subject==146 then
        -- 9529 and 9547
        picture,item=skillPicture,65
        text=if h.hero==81 then say("AC_Misc.Warmachine Specialist",{["Z-1"]=e.name,Y48=level+14})
            else say("AC_Misc.Artillery Specialist",{["Z-1"]=e.name,Y48=level//20+1})
    elseif e.ability==1 and e.subject==130 then
        picture,item=unitPicture,130
        text=say("AC_Misc.Firebird Specialist",{["Z-1"]=e.name,Y47=2*level-52})
    elseif e.ability==1 then
        -- 9822
        local attack,defense,damage,health=stats(level,e.tier,e.attack,e.defense)
        local upgrade=successors[h.hero] or e.subject+1
        local unitName=if e.subject>=0 and e.subject<=196 then api.name("units",e.subject) else ""
        local upgraded=if upgrade>=0 and upgrade<=196 then api.name("units",upgrade) else ""
        text=say("AC_Misc.Creature Specialist_0",{["Z-3"]=unitName,["Z-4"]=upgraded,
            attack=attack,defense=defense,damage=damage,health=health})
    else
        -- 9885
        local key=({[144]="SirMullich",[147]="Dracon",[148]="Gelu",[151]="Mutare",[153]="Mutare"})[h.hero]
        if key then text=say("AC_Misc."..key.."_Specialist",{["Z-1"]=e.name}) end
    end
    if text then r.text,r.picture,r.item=text,picture,item end
end

return {talent=talent,stats=stats,single=single}
