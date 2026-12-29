--!strict
--@library
local api = require("./api")
local relics = require("./ac_relics")
local data = require("./ac_magic_data")
local worn = require("./battle_damage").worn
local count,sets = relics.count,relics.sets

-- Spellbooks and combat share these facts. Combat projects the equipped
-- slots once and has no need for the rest of the hero window.
export type SchoolLeader = {
    read level: number, read specialty: number, read spellSpecialty: number,
    read career: api.Career, read worn: {read [number]: boolean},
    read discoveries: {read [number]: number}, read victories: {read [number]: number},
}

local function leader(team: api.DamageTeam): SchoolLeader
    local h = team.leader
    return {level=h.level, specialty=h.specialty, spellSpecialty=h.spellSpecialty,
        career=team.career, worn=worn(h), discoveries=team.discoveries, victories=team.victories}
end

local function at(row:{number}, rank:number):number
    return row[rank] or 0
end

-- MSR_Determine_Spell_Type (28928) knows one school for each spell, the last
-- of air, fire, water and earth. The Magic Arrow counts as earth.
local function school(id: number): number
    for _,mask in {8,4,2,1} do if bit32.btest(data.spells[id][2],mask) then return mask end end
    return 0
end

-- H3_Calc_Normal_Spell_Damage (13692). Each part adds to the hero's percentage.
local fire,storm = {[21]=true,[22]=true,[26]=true,[13]=true,[11]=true},{[23]=true,[24]=true,[18]=true}
local function share(h: SchoolLeader,id: number,power: api.SpellPower,upgrade: number): number
    local w=h.worn
    local n=100
    local function add(item:number,bonus:number)
        if w[item] then n+=bonus end
    end
    add(124,15)
    add(128,15)
    if id==17 then add(106,25) elseif id==19 then add(106,20) end
    if id==21 then add(127,35) elseif id==22 then add(127,25) end
    if id==16 or id==20 then add(22,30) end
    if id==23 then add(28,30) elseif id==18 then add(28,20) end
    if id==15 then
        add(20,25)
        add(26,25)
    end
    if count(w,sets.dragon)==6 then n+=20 end
    if fire[id] and count(w,sets.devil)>=4 then n+=20 end
    if storm[id] and count(w,sets.battle)>=4 then n+=20 end
    if count(w,sets.light)==6 then n+=if id==25 then 70 else 20 end
    if count(w,sets.dark)==6 then n+=if id==24 then 70 else 20 end
    if count(w,sets.angels)==6 then n+=10 end
    local orbs=count(w,sets.orbs)
    if orbs>=3 then n+=if orbs==4 then 25 else 10 end
    add(76,4)
    add(77,6)
    add(78,10)
    if w[139] then n+=25+power.rings//3 end
    if h.career.path==2 and h.career.level==5 and power.mana>=power.maximum*95//100 then n+=15 end
    -- The table of bonuses asks without a spell.
    if id==0 then return n+h.discoveries[1] end
    local own=school(id)
    for j,skill in {15,14,16,17} do
        -- Air, Fire, Water, Earth.
        if own~=2^(j-1) then continue end
        if h.specialty==skill then n+=15 end
        n+=at({0,0,0,10,25},h.career.skills[skill])
    end
    if id==15 then n+=2*power.arrows end
    if power.foresight.spell==id then n+=power.foresight.power end
    return n+upgrade+h.discoveries[1]
end

-- H3_Calc_Crit_Chance_and_Damage (line 13847).
type Striker={leader: SchoolLeader, other: SchoolLeader, officer: api.Officer, week: number,
    battle: boolean, shocked: boolean, opposed: boolean}
local function critical(e: Striker): (number,number)
    local h=e.leader
    local w,ss,o=h.worn,h.career.skills,e.officer
    local chance=at({0,0,0,5,10},ss[7])+at({3,4,5,7,10},ss[8])+at({6,8,10,15,20},ss[18])+ss[24]+2*ss[25]
    local power=125+at({0,0,0,10,20},ss[7])+at({6,8,10,15,20},ss[8])+5*ss[18]+at({6,8,10,15,20},ss[24])+5*ss[25]
    for item,bonus in {[170]=10,[86]=5,[87]=5,[88]=5,[89]=5,[21]=4,[22]=6,[23]=8,[24]=15,[48]=3,[46]=3,[135]=15} do
        if w[item] then chance+=bonus end
    end
    for item,bonus in {[170]=20,[27]=5,[28]=10,[29]=15,[30]=20,[135]=20} do
        if w[item] then power+=bonus end
    end
    if count(w,sets.fortune)>=3 then chance+=10 end
    if e.week==5 then chance+=15 elseif e.week==6 then power+=25 end
    local n=count(w,sets.dragon)
    if n>=4 then chance+=5 end
    if n>=5 then power+=20 end
    if count(w,sets.light)>=4 then
        chance+=5
        power+=10
    end
    if count(w,sets.dark)>=4 then power+=10 end
    if count(w,sets.angels)>=4 then
        chance+=5
        power+=5
    end
    if count(w,sets.orbs)>=2 then power+=10 end
    n=count(w,sets.mage)
    if n>=2 then power+=10 end
    if n==3 then
        chance+=h.victories[1]//2
        power+=h.victories[1]//2
    end
    if o.master and o.path==4 or o.inherited==4 then chance+=15 end
    if o.master and o.path==14 then chance+=10 end
    if e.battle then
        if e.shocked then
            chance+=10
            power+=20
        end
        if e.opposed then
            power-=at({10,15,20,25,30},e.other.career.skills[26])
            local veil=count(e.other.worn,sets.veil)
            chance-=5*veil
            power-=({5,10,20})[veil] or 0
        end
    end
    if h.specialty==7 then
        chance=(chance+h.level)*3//2
        power=math.modf((power-100)/2)+100
        if chance>=100 then power+=chance-100 end
    elseif h.specialty==18 then
        chance+=10
        power+=10
    end
    if h.spellSpecialty==57 then
        power=(power+h.level-100)*2+100
        chance//=2
    end
    return chance+h.discoveries[2],power+h.discoveries[3]
end

local function spell(e: api.SpellShare,r: api.SpellShareResult,flags: number)
    r.percent=share(e.leader,e.spell,e.power,if bit32.btest(flags,1) then e.upgrade else 0)
    r.chance,r.power=critical({leader=e.leader, other=e.other, officer=e.officer, week=e.week, battle=e.battle,
        shocked=e.shocked, opposed=e.opposed})
end

return {leader=leader, spell=spell, share=share, school=school, critical=critical}
