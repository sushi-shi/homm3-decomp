--!strict
--@library
-- The table of all bonuses of a hero (14809 to 15365 of "advanced classes
-- skills.erm"), with the windows behind its fields.
local cells = require("./ac_battle_memory")
local api = require("./api")
local say = require("./text_ac_advanced_classes_skills").say
local tags = require("./text").tags
local relics = require("./ac_relics")
local casting = require("./ac_casting")
local potency = require("./ac_spell_damage")
local blast = require("./ac_spell_hits")
local combat = require("./ac_combat")
local journey = require("./ac_adventure")
local workshop = require("./ac_workshop")
local officers = require("./ac_officers")
local crew = require("./ac_officer_combat")
local hits = require("./ac_hits")
local window = require("./window")
local count,sets = relics.count,relics.sets

type Values = {[string]: string | number}
type Table = api.BonusTable
type Texts = api.BonusTableResult

local names = officers.towns

-- The released campaign has no Arena, Raid Boss or Battle Commander
-- income counters. Omit those rows by placeholder in any translation.
local absent = "<unused>"
local function sheet(key: string,values: Values): string
    local text=say("AC_Misc.Bonus_Table_"..key,values)
    if not string.find(text,absent,1,true) then return text end
    local rows: {string}={}
    for _,line in string.split(text,"\n") do
        if not string.find(line,absent,1,true) then table.insert(rows,line) end
    end
    return table.concat(rows,"\n")
end

local function magic(e: Table,flags: number): string
    local s=e.side
    local h=s.leader
    local chance,power=potency.critical({leader=h, other=h, officer=s.officer, week=e.week, battle=false, shocked=false, opposed=false})
    local quota,lesson=casting.training(h)
    return sheet("Magic",{Y61=casting.strength(s,e.week,e.area,e.boosted,flags),
        Y98=potency.share(h,0,e.power,0)+10*h.career.skills[25], Y16=math.min(100,chance), Y99=power,
        Y95=quota, Y96=lesson, Y74=blast.piercing(h)})
end

local function skills(e: Table): string
    local h=e.side.leader
    local rank=h.career.skills[27]
    local _,efficiency=workshop.shots(h,e.plan)
    local low,high=combat.volley(h,efficiency,e.specialtyKind,e.specialtySubject)
    local heal=workshop.healing(h,e.plan,if e.commanded then e.side.officer else nil)
    local text=sheet("Skills",{Y58=low, Y59=high, Y62=combat.bolt(h,efficiency,0), Y63=combat.bolt(h,efficiency,49),
        Y66=if heal//2==0 then 20 else heal//2, Y67=if heal==0 then 40 else heal,
        Y64=journey.relief(h,e.plan,rank,5), Y65=journey.relief(h,e.plan,rank,40),
        Y68=e.capacity, Y94=e.necromancy, Y60=efficiency})
    -- Without a step since the last rest there is no chance at all.
    local chance=17/(if e.limit==0 then 99999999 else e.limit)*100
    return (string.gsub(text,"%%E1",string.format("%.3f",chance)))
end

local function artifacts(e: Table): string
    local h=e.side.leader
    local one,l=h.worn,h.level
    local function sum(items: {number},n: number): number
        local total=0
        for _,id in items do if one[id] then total+=n end end
        return total
    end
    local shield=sum({163},50)+(if h.career.path==6 then 4*l else 0)
    local dodge=if one[97] and one[69] and one[99] then 10 else sum({97,69},3)
    local pieces=count(h.worn,sets.dragon)
    local fire=(if pieces>=4 then 50 else 0)+(if pieces>=5 then 100 else 0)
    local orb=if one[81] then 2 else 1
    return sheet("Artifacts",{Y70=(if one[31] then 2*l+5 else 0)+shield, Y71=(if one[25] then 2*l else 0)+shield,
        Y72=sum({37,39,43},50), Y73=dodge,
        Y75=((if one[38] then 2*l+5 else 0)+fire)*orb, Y79=((if one[38] then 2*l+105 else 0)+fire)*orb,
        Y76=if one[9] then 2*l+30 else 0, Y77=if one[8] then 2*l+25 else 0,
        Y78=if one[60] then 4*l else 0, Y85=absent})
end

local function classes(h: api.Adventurer): string
    local chance,power=hits.critical(h)
    local v=h.victories
    local function won(set: {number},n: number): number return if count(h.worn,set)==3 then n else 0 end
    local growth=won(sets.traveler,v[2]//20)
    return sheet("Class_Sets",{Y13=chance, Y14=power, Y10=won(sets.warrior,v[0]//3), Y11=won(sets.mage,v[1]//2), Y12=growth,
        Y15=(if h.worn[133] then 3 else 0)+(if h.career.path==4 and h.career.level==5 then 3 else 0)+growth})
end

-- 14950 to 15009 what the ability and the spell of a commander are worth now.
local function commander(e: Table,flags: number): string
    local s=e.side
    local o=s.officer
    local l,m=o.level,o.magic
    local spell,passive=o.traits[5],o.traits[6]
    local v: Values={Y42=o.kills, Y97=o.maximum, Y17=if o.path==29 then 100 else o.maximum//2}
    local function damage(id: number): number
        local upgrade=if bit32.btest(flags,1) then e.upgrade[id] else 0
        return (blast.commander(s,potency.share(s.leader,id,e.power,upgrade),id,-1,nil))
    end
    local kind=o.faction
    if kind==0 then
        v.Y52,v.Y54=(5*l+200)*passive//100,(math.modf((spell-100)/4))+0
    elseif kind==1 then
        v.Y52,v.Y53,v.Y54=15*l*passive//100,5*l*passive//100,30*l*passive//100
        v.Y55=(2*l*m+50)*spell//100
    elseif kind==2 then
        v.Y52,v.Y51=(if l>=50 then 6 elseif l>=35 then 4 elseif l>=20 then 3 else 2)*passive//100,damage(17)
    elseif kind==3 then
        v.Y52,v.Y51=e.threshold,damage(21)
    elseif kind==4 then
        v.Y52,v.Y54=20*passive//100,crew.nourishment(o)
    elseif kind==5 then
        v.Y52,v.Y51=80*passive//100,damage(15)
    elseif kind==6 then
        v.Y52,v.Y53,v.Y54=15*l*passive//100,(l//9+1)*passive//100,(3*l*m+50)*spell//100
    elseif kind==7 then
        v.Y53,v.Y52,v.Y54=25*passive//100+100,(l//2+40)*passive//100,crew.haste(spell)
    else
        v.Y52,v.Y54=passive//20+l//5+1,crew.elemental(o,s.leader.worn[143])
    end
    return sheet(names[kind+1],v)
end

local function ability(e: Table,path: number,full: boolean,aura: number?): string
    local o=e.side.officer
    return officers.ability({path=path, kills=if full then o.kills else 0, master=full and o.master, speed=5, aura=aura or o.traits[7],
        total=o.total, unlocked=bit32.btest(e.unlock,2), chance=e.chance, distance=e.distance, strength=e.reserve[cells.strength],
        spell=e.spell, line=if full then "\n" else "", table=full})
end

-- The chance to resist spells and the protection from them, with all that the
-- hero adds (19248).
local function resistance(h: api.Adventurer,o: api.Officer): (number,number)
    local rank=h.career.skills[26]
    local skill=if rank>0 then ({10,15,20,25,30})[rank] else 0
    local chance=o.dwarf+skill+(if h.worn[64] then 10 else 0)
    for id,n in {[57]=10,[58]=15,[59]=20} do if h.worn[id] then chance+=n end end
    return chance,o.golem+(if o.magic>0 then ({10,15,20,30,40})[o.magic] else 0)+skill
end

local function overview(e: Table,r: Texts,flags: number)
    local s=e.side
    local h,o,t=s.leader,s.officer,r.text
    t[1]=magic(e,flags)
    t[2]=sheet("Battle",{Y38=e.battles, Y83=e.chambers, Y82=absent, Y39=e.heroes, Y88=absent, Y84=absent,
        Y40=e.weapons, Y41=e.spells, Y9=e.minutes})
    t[3]=skills(e)
    t[4]=commander(e,flags)
    t[5]=sheet("Header",{["Z-9"]=s.name})
    t[6]=artifacts(e)
    t[7]=classes(h)
    local v={}
    for i=0,7 do v[i+1]=o.traits[i] end
    v[9]=o.constant
    v[10],v[11]=resistance(h,o)
    t[8],t[9]=officers.columns(v)
    t[10]=ability(e,o.path,true)
    t[11]=sheet("Income",{Y30=e.found[0], Y35=e.found[1], Y31=e.found[2], Y32=absent, Y33=e.found[3], Y34=e.found[4]})
    t[12]=if o.path>0 then say("AC_Misc.Commander_Opt_"..o.path) else say("AC_Misc.Commander_Opt_No_Class")
    local function hint(items: {number},words: string)
        for _,item in items do r.hint[item]=tags("{~r}"..words.."{~} (right click for more information)") end
    end
    hint({1},"Magic")
    hint({7},"Class Bonus")
    hint({6},"Artifacts")
    hint({3},"Skills")
    hint({4,12,8,9,10},"Commander")
    hint({11},"Income")
    hint({2},"Battle Stats")
    r.hint[0]="Exit"
end

-- 15077 the class of the commander.
local function class(e: Table,r: Texts,flags: number)
    local o=e.side.officer
    if o.path==0 then
        r.plain=true
        r.more=say("AC_Misc.Commander_Opt_Text").."\n"..say("AC_Misc.Commander_Opt_Expl_Masteries")
        return
    end
    local path=o.path
    local former=officers.mastery[o.inherited]
    r.text[1]=say("AC_Misc.Play_Com_Opt_"..o.path,{Z20=if path==29 and former then say("AC_Misc.Ancient_"..former) else ""})
    local stats=officers.preview(path,bit32.btest(flags,128))
    r.text[2],r.text[3]=officers.columns(stats)
    r.text[4]=sheet("Commander_ClassIII",{Z5=say("AC_Misc.Commander_Opt_"..path)})
    r.text[5]=ability(e,path,false,stats[8])
    if path==17 then
        local v: Values={}
        for i=0,6 do v["Y"..40+i]=e.goods[i] end
        r.more=say("AC_Misc.Scout_Res_Generation",v)
    elseif path==9 then r.more=say("AC_Misc.FireMage_Fireball_Text") end
end

local function write(e: Table,r: Texts,flags: number)
    if e.part=="table" then overview(e,r,flags)
    elseif e.part=="class" then class(e,r,flags)
    -- 15088 to 15095. Only field 10 changes after the spell picker.
    elseif e.part=="spell" then r.text[10]=ability(e,e.side.officer.path,true)
    else
        -- 15211 the ability and the spell the commander has by its town.
        for i,kind in {"Name","Passive","Spell"} do
            r.text[i]=say("AC_Misc.Bonus_"..kind.."_"..names[e.side.officer.faction+1])
        end
    end
end

-- 15280 the explanations, by the number of the field.
local function about(what: string,words: string): string return "{~orange}"..what.."{~}: "..words end
local pages: {[number]: {string}}={
    [1]={"{~r}Magic{~}",
        about("Magic Strength","Influences the effectiveness of your buff/debuff and summons spells. For balance reason, the total value is dependant on map size."),
        about("Spell damage","Shows the sum of all spell damage bonuses, including Sorcery."),
        about("Spell crit chance","The chance by which offensive spells deal extra damage."),
        about("Spell crit damage","The damage increase if spells hit critical."),
        about("Spell Upgrades","The number how often you can level spells during a single combat. If zero, no upgrades can be performed."),
        about("Upgrade Chance","The chance by which casting a spell counts towards spell upgrades. If low, it will take very long to upgrade spells."),
        about("Magic Pierce","Reduces the MR of enemy units. Makes immune creatures targetable with spells, but the chance to succeed is usually low.")},
    [7]={"{~r}Class Bonus{~}",
        about("Physical crit chance","The chance by melee or ranged attackes deal extra damage."),
        about("Physical crit damage","The damage increase if a spell was a critcal hit."),
        about("Creature growth","Adventurer class perk in percent by which the army grows each week.")},
    [6]={"{~r}Artifacts{~}",
        about("Artillery pre-damage","Refers to the damage dealt by the ballista at the start of the battle."),
        about("Eagle Eye pre-damage","Also known as Magic Artillery. Damage can be enhanced with spell power, artifacsts and some skills."),
        about("Tent Heal","Heal amount of the First Aid tent during combat. Increases with level and First Aid skill."),
        about("Tent Heal after combat","With First Aid skill, some creatures will get resurrected after every battle."),
        about("Heal Capacity","Value based on your total army HP value. Once this value is depleted, no more troops can be resurrected during combat with healing."),
        about("Chance for Scouting Event","Chance by which an scouting event is triggered with every step."),
        about("Warmachine efficiency","Value can be raised by skills and WM upgrades.")},
    [3]={"{~orange}Warmachine efficiency{~}:",
        "Value can be raised by some skills and WM upgrades/enchantments or artifacts. This new modifier increases the following parameters:",
        "- Damage of the ballista (e.g. your WM efficiency is 150% your damage will be 50% more than before) and the pre-damage shot of your ballista.",
        "- The health points of all your warmachines.",
        "- Heal of first aid tent during and after combat.",
        "- The amount of regenerated spell points by your ammo cart (+1 SP reg for 20% efficiency).",
        "- The damage of your castle arrow towers and the moat.",
        "- The damage of the Magic Artillery perk, provided by Eagle Eye secondary skill."},
    [11]={"{~r}Income{~}","Gold this hero has earned from scouting, Estates, the Brute, treatment and Goblin support."},
    [2]={"{~r}Battle Stats{~}","This hero's victories, cleared chambers, defeated heroes and damage dealt.",
        "Time played counts the player's completed turns shorter than one hour."},
}

local function page(e: api.Window,r: api.WindowResult)
    if e.action~="open" then return end
    local lines=pages[e.subject]
    for i=1,8 do window.text(r,9+i,if lines[i] then tags(lines[i]) else "") end
end

return {write=write, page=page}
