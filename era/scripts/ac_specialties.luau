--!strict
--@library
local api=require("./api")
local data=require("./ac_heroes")
local skills=require("./ac_data").skills
local weeks=require("./ac_weeks")
local spells=require("./ac_magic_data").spells

local commander:{[number]:string}={
    [4]="Regenerates 5% of maximum health plus one percent per two hero levels each round.",
    [36]="Can block physical damage. Both the chance and the amount blocked increase with hero level.",
    [105]="Strikes all adjacent enemies for 73% damage plus two percent per hero level.",
    [128]="Increases the Commander's maximum number of defeated stacks.",
}
local troops:{[number]:string}={
    [6]="Swordsmen",[28]="Gremlins",[54]="Devils",[66]="Black Knights",[76]="Medusas",
    [96]="Behemoths",[112]="Air Elementals",[130]="Firebirds",
}
local magic:{[number]:string}={
    [17]="Lightning Bolt",[21]="Fireball",[22]="Inferno",[57]="Titan's Lightning Bolt",
    [67]="Summon Earth Elemental",[69]="Summon Air Elemental",
}

local function champion(e:api.Champion,r:api.ChampionResult)
    local pair=data.traits[e.hero]
    if not pair then return end
    local kind,id=pair[1],pair[2]
    r.kind,r.target=kind,id
    if kind==0 then
        r.title=skills[id][1]
        r.detail="{"..r.title.."}\n"..skills[id][2]:sub(1,425)
    elseif kind==1 then
        r.title=troops[id]
        r.detail=if id==130 then "Firebirds and Phoenixes gain two health per hero level after an initial reduction of 52."
            else "Increases speed, attack, defense, damage and health of "..r.title.." and their upgrades."
    elseif id==2 then
        r.title="Commander"
        r.detail=commander[e.hero].." Gains one speed plus one per twenty hero levels."
    else
        r.title=magic[id]
        r.detail=if id>=66 then "Summons more elementals as the hero levels up."
            elseif id==57 then "The chance of a critical spell increases with hero level."
            else "Specializes in "..r.title..". Higher levels grant extra casts of this spell."
    end
end

local function start(e:api.HeroStart,r:api.HeroStartResult)
    local row=data.start[e.hero]
    if not row then return end
    if row.skills then for id,level in row.skills do r.skill[id]=level end end
    if row.spells then for id,known in row.spells do r.spell[id]=known end end
    if row.primary then for i,n in row.primary do r.primary[i-1]=n end end
    if row.machines then for _,slot in row.machines do r.machines[slot]=true end end
    if row.army then
        for _,unit in row.army do
            local slot=unit[1]
            r.unit[slot],r.count[slot]=unit[2],unit[3]+e.roll[slot]%(unit[4]-unit[3]+1)
        end
    end
end

local function creature(e:api.CreatureSpecialty,r:api.CreatureSpecialtyResult)
    if e.machine then return end
    local level=math.clamp(e.level,1,1000)
    r.replace=true
    if e.creature==130 or e.creature==131 then
        r.health=2*level-52
        return
    end
    local tier=math.clamp(e.tier+1,1,7)
    local step=level//7+2
    r.speed=1
    r.attack=math.clamp(step+level*e.attack//(20*tier),0,1000)
    r.defense=math.clamp(step+level*e.defense//(20*tier),0,1000)
    r.damage=level//({16,15,13,12,10,7,5})[tier]
    r.health=math.clamp(e.health*(9+level)//100,0,10000000)
end

local function threshold(list:{number},level:number):number
    for i,needed in list do if level<needed then return i-1 end end
    return #list
end

local bonus:{[number]:number}={}
for _,id in {10,25,59,61,77,95,108,120,139} do bonus[id]=5 end
for _,id in {9,14,24,33,40,46,63,107,137} do bonus[id]=10 end
bonus[88],bonus[129]=25,25

local divisors:{[number]:number}={[13]=10,[15]=7,[16]=8,[17]=10,[18]=16,[19]=15,
    [20]=10,[21]=10,[22]=13,[23]=12,[24]=15,[38]=12,[39]=12}
local elements:{[number]:number}={[14]=2,[15]=1,[16]=4,[17]=8}

local function offer(e:api.SpellContinuation,r:api.SpellContinuationResult,school:number,attack:boolean)
    for id=10,69 do
        if e.known[id] and (not attack or id==11 or id==13 or id>=15 and id<=26)
            and (school==0 or bit32.btest(spells[id][2],school)) then r.allowed[id]=true end
    end
end

-- Each cast can earn one continuation. The host limits the spellbook for
-- that choice, then clears the restriction with the next combat round.
local function continuation(e:api.SpellContinuation,r:api.SpellContinuationResult)
    local h=e.leader
    local level=math.max(1,h.level)
    r.expert,r.bonus,r.roundBonus,r.weekBonus=e.expert,e.bonus,e.roundBonus,e.weekBonus
    if e.casts>=64 then return end
    if weeks.cast(e,r) then
        offer(e,r,0,false)
        return
    elseif e.tome then
        r.notice="The elemental tomes grant another spell."
    elseif e.spell==64 and h.career.skills[14]>=4 and e.roll<30+h.primary[2] then
        r.notice="Remove Obstacle grants another spell."
    elseif h.career.path==2 and h.career.level==5 and e.roundBonus==0 then
        r.roundBonus=1
        r.notice="Grandmaster Mage grants another spell this round."
    elseif e.bonus<(if level>=(bonus[h.hero] or math.huge) then 1 else 0)
        +(if h.career.path==2 and h.career.level==4 then 1 else 0) then
        r.bonus+=1
        r.notice="The hero may cast another spell."
    else
        local id=h.spellSpecialty
        local step=divisors[id]
        if step and e.known[id] and e.expert<level//step then
            r.expert+=1
            r.notice="The hero may cast their specialty spell."
            if e.spell~=id then
                r.allowed[id]=true
                return
            end
        else
            local sorcery=h.specialty==25
            local school=elements[h.specialty]
            if not sorcery and not school or e.roll>=level+9 then return end
            local cap=threshold(if sorcery then {1,20,40,50,80,100} else {1,25,40,60,80,100},level)
            if e.expert>=cap then return end
            r.expert+=1
            r.notice=if sorcery then "Sorcery grants a damage spell." else "Elemental mastery grants another spell."
            if school and bit32.btest(spells[e.spell][2],school) then school=0 end
            offer(e,r,school or 0,sorcery)
            return
        end
    end
    offer(e,r,0,false)
end

local function bonusSpell(h:api.Adventurer,id:number):number
    if h.spellSpecialty~=id then return 0 end
    local v=h.level+h.primary[2]
    if id==43 or id==45 or id==46 then return v//10 end
    if id==44 or id==47 or id==55 then return (v+5)//10 end
    if id==53 then return v//20 end
    if id==41 or id==42 or id==48 then return v//25 end
    return 0
end

return {champion=champion,start=start,creature=creature,continuation=continuation,bonus=bonusSpell}
