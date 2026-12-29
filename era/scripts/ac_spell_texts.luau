--!strict
--@library
-- The descriptions of the spells with the numbers of their hero (25252 and
-- 25565 to 26466 of "advanced classes skills.erm"), written at the turn of a
-- stack and for an open spell book.
local api = require("./api")
local say = require("./text_ac_advanced_classes_skills").say
local tags = require("./text").tags
local data = require("./ac_magic_data")
local relics = require("./ac_relics")
local casting = require("./ac_casting")
local flames = require("./ac_mastery").flames
local power = require("./ac_spell_damage")
local count,sets,spells = relics.count,relics.sets,data.spells

-- Name of the text, its variants, the line of the Spell Trainer, what one
-- upgrade is worth, and the spells that keep the upgrades and the lessons.
-- Variant 1 knows Master and all others; 2 also Expert; 3 also Advanced; 4 is
-- Resurrection.
type Entry={[number]: any}
local list: {[number]: Entry}={
    [10]={"Quicksand",1},[11]={"Land_Mine",1,"Damage_Casts",50},[12]={"Force_Field",1},[13]={"Fire_Wall",1,"Damage_Casts",35},
    [14]={"Earthquake",1},[16]={"Ice_Bolt",1,"Damage"},[17]={"Lightning",1,"Damage"},[18]={"Implosion",1,"Damage"},
    [19]={"Chain",1,"Damage"},[20]={"Frost_Ring",1,"Damage"},[21]={"Fire_Ball",1,"Damage"},[22]={"Inferno",1,"Damage"},
    [23]={"Meteor",1,"Damage"},[24]={"Death_Ripple",1,"Damage"},[25]={"Destroy",1,"Damage"},[26]={"Armageddon",1,"Damage"},
    [27]={"Shield",2,"Damage_Reduction_Casts",1},[28]={"Air_Shield",2,"Damage_Reduction_Casts",1},
    [29]={"Fire_Shield",1,"Damage_Casts",50},[30]={"Air_Protect",2,"Damage_Reduction_Casts",1},
    [31]={"Fire_Protection",2,"Damage_Reduction_Casts",1,30,30},[32]={"Water_Protection",2,"Damage_Reduction_Casts",1,30,30},
    [33]={"Earth_Protection",2,"Damage_Reduction_Casts",1,30,30},[34]={"Anti_Magic",1},[35]={"Disple",3},
    [36]={"Magic_Mirror",1},[37]={"Cure",2,"HP_Casts",5},[38]={"Resurrection",4,"HP_Casts",80},
    [39]={"Animate_Dead",1,"HP_Casts",100},[40]={"Sacrifice",1},[41]={"Bless",2,"MaxDmg_Casts",1},
    [42]={"Curse",2,"MinDmg_Casts",1},[43]={"Bloodlust",2,"Attack_Casts",1},[44]={"Precision",2,"Attack_Casts",1},
    [45]={"Weakness",2,"Attack2_Casts",1},[46]={"Stone_Skin",2,"Defense_Casts",1},[47]={"Disrupting",1,"reduce_Casts",1},
    [48]={"Prayer",2,"Prayer_Casts",1},[49]={"Mirth",2,"Morale_Casts",1},[50]={"Sorrow",2,"Morale_Casts",1},
    [51]={"Fortune",2,"Luck2_Casts",1},[52]={"Misfortune",2,"Luck1_Casts",1},[53]={"Haste",2,"Haste_Casts",1},
    [54]={"Slow",2,"Speed_Reduction_Casts",1},
    [55]={"Slayer",3,"Attack_Casts",1},[56]={"Frenzy",1,"Attack_Casts",5},[58]={"Counterstrike",2},[59]={"Berserk",2},
    [60]={"Hypnotize",1},[61]={"Forgetfulness",3},[62]={"Blind",2},[63]={"Teleport",3},[64]={"Remove",1},[65]={"Clone",1},
    [66]={"Fire_Element",1,"HP_Casts_Sum",4},[67]={"Summon_Earth",1,"HP_Casts_Sum",4,66,66},
    [68]={"Summon_Water",1,"HP_Casts_Sum",4,66,66},[69]={"Summon_Air",1,"HP_Casts_Sum",4,66,66},
}
local scaled: {[number]: boolean}={}
for _,id in {27,28,29,30,31,32,33,36,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,58} do scaled[id]=true end
local names={[0]="Normal","Basic","Advanced","Expert","Master","Grandmaster"}
local colors={[0]="g","g","g","g","DodgerBlue","r"}
local elements={[66]={"Fire","Energy"},[67]={"Earth","Magma"},[68]={"Water","Ice"},[69]={"Air","Storm"}}

-- H3_Set_Spell_Descriptions (25252). The displayed rank may exceed
-- Expert but the game's spell table still holds only four entries.
local blasts={11,13,15,16,17,18,19,20,21,22,23,24,25,26,57}
local function write(e: api.SpellBook,r: api.SpellBookResult,flags: number)
    if e.view=="guild" or e.view=="commander" then
        -- 25374. Ordinary descriptions use the untrained entry.
        for id=10,69 do
            if id~=57 then r.text[id],r.places[id]=say(199690+id),1 end
        end
        return
    end
    local h=e.leader
    r.cost=h.career.skills[25]+({0,5,15,30,50,70,90,110,130,150,170})[math.min(10,e.casts)+1]
    if e.view=="price" then return end
    local s={leader=h, officer=e.officer, mana=e.power.mana, maximum=e.power.maximum}
    local ss,one=h.career.skills,h.worn
    local sp=h.primary[2]
    local ms=casting.strength(s,e.week,e.area,e.boosted,flags)
    local trainer=bit32.btest(flags,1)

    -- The rank in the four schools, with what the terrain adds.
    local ranks: {[number]: number}={}
    local top,places=0,0
    for mask,skill in casting.skills do
        local n=ss[skill]
        if n<3 and bit32.btest(e.terrain,mask) then n=3 end
        ranks[mask]=n
        top=math.max(top,n)
        places=bit32.bor(places,2^math.min(n,3))
    end

    for _,id in blasts do
        local row=spells[id]
        local n=math.min(3,if id==15 then top else ranks[power.school(id)])
        local plain=sp*row[7]+row[8+n]
        r.rank[id]=n
        r.effect[id]=if id==13 then 35*e.upgrade[id] elseif id==11 then 50*e.upgrade[id]
            else plain*power.share(h,id,e.power,if trainer then e.upgrade[id] else 0)//100-plain
    end

    -- 25565 the Magic Arrow has the best rank of all, and the text goes to
    -- every rank that one of the schools has.
    local arrow=say("AC_Spells.Magic_Arrow_"..(if top>3 then 1 else 0),
        {Z5=say("AC_Spells.Spell_"..names[top]),Z6=colors[top],Y15=2*e.power.arrows})
    if trainer then arrow..=say("AC_Spells.Trainer_Damage",{damage=e.progress[15]}) end
    r.text[15],r.places[15]=tags(arrow),places

    for id,entry in list do
        local mask=power.school(id)
        local level=ranks[mask]
        local rank=math.min(level,3)
        local master,grand=level>3,level>4
        local plus=if grand then 1 else 0
        local v: {[string]: string | number}={Z5=say("AC_Spells.Spell_"..names[level]),Z6=colors[level]}
        for i,ending in {"female","male","plural","neutral"} do
            v["Z-"..(5+i)]=if level>0 then say("AC_Spells."..names[level].."_"..ending) else ""
        end
        local gain=if trainer and entry[4] then e.upgrade[entry[5] or id]*entry[4] else 0

        -- The power of the spell in the table, with what the hero adds.
        if scaled[id] then
            local n=e.effect[4*id+casting.best(h,id)]+casting.change(h,id,ms)
            if casting.less[id] then n=100-n end
            if id==43 and count(h.worn,sets.battle)>=4 then n+=4
            elseif id==48 and count(h.worn,sets.angels)>=5 then n+=2
            elseif id==53 and one[151] then n+=2
            elseif id==27 and one[41] or id==54 and one[56] then n+=5 end
            v["Y"..id]=n+(if id==29 or id==36 or id==58 then 0 else gain)
        end
        local effect=e.effect[4*id+rank]
        if id==10 or id==11 then
            v.Y6=({4,4,6,8})[rank+1]
            v.Y7=sp//2+10
        elseif id==12 then v.Y11=if rank<2 then 2 else 3
        elseif id==14 then
            v.Y7=({2,2,3,4})[rank+1]
            v.Y14=math.min(30,sp*3//10+15)
        elseif id==16 or id==20 then v.Y20=1+plus
        elseif id==18 or id==23 then v.Y8=2+2*plus
        elseif id==19 then v.Y61=if rank<2 then 4 else 5
        elseif id==21 or id==22 then v.Y8=if grand then 40 else 27
        elseif id==27 then v.Y71=(if grand then sp*15+150 else sp*10+100)*(if one[39] then 2 else 1)
        elseif id==28 then v.Y5=sp//10+5+3*plus
        elseif id==29 then
            v.X2,v.Y29=sp,flames(h.career.skills,h.primary[2],h.worn[81],e.upgrade[29])
            v.Y92=math.min(if grand then 65 else 50,sp//2+10+10*plus)
        elseif id>=30 and id<=33 then v["Y"..({11,16,14,15})[id-29]]=math.min(75,sp//2+10+20*plus)
        elseif id==34 then v.Y9=2+rank
        elseif id==37 then
            local n=sp*spells[37][7]+effect
            v.Y9=n+gain
            if grand then n+=100 end
            v["Z-2"]="doubles"
            if h.spellSpecialty==37 then
                n*=if h.level>=50 then 4 else 2
                v["Z-2"]="{~Gold}triples{~}"
            end
            v.Y37=n+gain
        elseif id==38 or id==39 then
            local n=sp*e.revive[id-38]+effect
            if h.spellSpecialty==id then n+=(sp+h.level)*20 end
            if count(h.worn,if id==38 then sets.light else sets.dark)>=5 then n=n*3//2 end
            v.Y7,v.Y39,v.Y80=n+gain,sp,5+10*plus
        elseif id==41 then v.damage=s.mana
        elseif id==44 then v.damage=sp//5+20
        elseif id==47 then v.Y60=1+plus
        elseif id==48 then v.Y11=math.min(25,sp*2//5+5*plus)
        elseif id==49 then v.Y12=sp//2+10*plus
        elseif id==51 then v.Y77=math.min(100,sp//2+20+10*plus)
        elseif id==52 then v.Y78=math.min(if grand then 60 else 50,sp//2+20+5*plus)
        elseif id==55 then v.Y79=math.min(100,sp//2+20+10*plus)
        elseif id==56 then
            v.Y7=effect+gain
            v.damage=math.min(100,sp//5+20+10*plus)
        elseif id==58 then v.damage=sp//3+10+10*plus
        elseif id==60 then
            v.Y58=spells[60][7]*sp+effect
            v.Y60=math.min(100,sp+20+20*plus)
        elseif id==61 then v.Y61=math.min(100,sp//5+5+5*plus)
        elseif id==62 then v.Y8=(3-rank)*25
        elseif id==64 then v.Y64=math.min(100,sp+30)
        elseif id==65 then v.Y6,v.Y65=({5,5,6,7})[rank+1],25+10*plus
        elseif id>=66 then
            v.Y10=casting.summoning(h,id,ms,e.upgrade[66])
            v["Y"..id]=sp//2+10+10*plus
            v.Z7=say("AC_Spells."..elements[id][1+plus])
        end

        local kind,variant=entry[2],0
        if not master then
            if kind==1 then variant=1
            elseif kind==4 then variant=if rank>1 then 1 else 2
            else variant=math.min(4-rank,kind) end
        end
        local text=say("AC_Spells."..entry[1].."_"..variant,v)
        if trainer and entry[3] then
            local casts=e.progress[entry[6] or id]
            local n=if entry[4] then gain else casts
            text..=say("AC_Spells.Trainer_"..entry[3],{damage=n,speed=n,casts=casts})
        end
        r.text[id],r.places[id]=tags(text),2^rank
    end
end

return {write=write}
