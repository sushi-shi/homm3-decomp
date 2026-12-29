--!strict
--@library
local api = require("./api")
local spellsByName = require("./ids").spell
local c = require("./commander")
local blast = require("./ac_spell_hits")
local tags = require("./text").tags
local say = require("./text_ac_advanced_classes_skills").say
local spells = require("./ac_officers").spells

local function at(row: {number},n: number): number
    return row[n] or 0
end

local function spellOf(o: api.Officer): number
    return if o.path==14 or o.path==24 then o.spell else spells[o.faction+1]
end

-- 11579 the numbers in the window of the commander: the script changes the numbers
-- before skills and artifacts, and the game adds these as always. The second
-- number of the window holds the attack or defense of the hero as well.
local function display(e: api.CommanderStats,s: api.CommanderStatsResult)
    local n,o=e.npc,e.officer
    local v=o.traits
    -- Axe of Smashing, Hardened Shield and Boots of Haste grow by the battles
    -- this hero has won with them.
    local function gear(id: number,won: number,trait: number): number
        return if c.gear(n,id) then math.modf(won*v[trait]/100)-won else 0
    end
    local ranks={3,7,12,18,25}
    local raw=c.base(n,e.enhanced)
    local function strengthen(i: number,id: number,won: number)
        local own=at(ranks,n.skills[i])+(if i==0 then e.heroAttack else e.heroDefense)
        raw[i+1]=(raw[i+1]+own)*v[i]//100-own+gear(id,won//12+5,i)
    end
    strengthen(0,146,e.axe)
    strengthen(1,154,e.shield)
    raw[3]=raw[3]*v[3]//100
    raw[4]=raw[4]*v[2]//100
    local haste=at({1,2,3,4,6},n.skills[5])
    raw[6]=(raw[6]+haste)*v[4]//100+o.constant-haste+gear(151,e.boots//20+1,4)
    -- The class modifier uses S4 (19270), but the native bonus
    -- subtracted before opening the window uses S6 (11646-11651).
    raw[7]=o.golem+at({10,15,20,30,40},n.skills[4])+at({10,15,20,25,30},e.heroResistance)
        -at({5,10,15,25,35},n.resistanceRank)
    local values=c.grown(n,raw,e.enhanced,nil)
    s.attack,s.defense=math.clamp(values[1],0,1000),math.clamp(values[2],0,1000)
    s.hp,s.high=math.max(1,values[3]),math.max(0,values[4])
    s.low=if c.has(n.abilities,2) then s.high else s.high//2
    s.speed,s.resistance=math.clamp(values[6],0,99),math.clamp(values[7],0,100)
    s.title=if o.path==0 then s.title else say("AC_Misc.Commander_Opt_"..o.path)
    s.description=string.format("{%s   Level %d}\nExperience %d\nAttack %d   Defense %d   Health %d\nDamage %d-%d   Speed %d\nSpell %d%%   Passive %d%%   Aura %d%%   Resistance %d%%",
        s.title,o.level,n.experience,s.attack,s.defense,s.hp,s.low,s.high,s.speed,v[5],v[6],v[7],s.resistance)
end

-- The level choice, army estimate and read-only sheet retain the base
-- numbers. The panel and the starting stack use different class bonuses.
local function training(e: api.CommanderStats,r: api.CommanderStatsResult)
    local o=e.officer
    if o.level==0 or (e.context~="panel" and e.context~="deployment") then return end
    r.spell=spellOf(o)
    if e.context=="panel" then
        display(e,r)
        return
    end
    local p=o.path
    if o.faction==7 then r.share=50 end
    -- 36777, 36643 and 36692.
    r.closeShot=p==12 and o.master
    r.slayer=p==11
    r.bless,r.prayer=p==21 and o.master,p==21 and o.master
end

-- 11842 the effect of a spell while a commander casts it.
local function scaling(id: number,mod: number): (number?,boolean)
    if id==27 or id==28 then return math.clamp(100-mod//5,20,80),false
    elseif id==29 then return math.clamp(mod//10+8,2,100),false
    elseif id==38 or id==39 then return mod*10,true
    elseif id==48 then return math.clamp(mod//40,2,100),false
    elseif id==53 then return math.clamp(mod//30,2,100),false
    elseif id==54 then return math.clamp(100-mod//4,20,90),false
    elseif id==60 then return mod*20,true end
    return nil,false
end

-- 10468 what the Soul Eater heals, and 12095 the elemental of the Astral Spirit.
local function nourishment(o: api.Officer): number
    return ({85,100,150,200,250,350})[o.magic+1]*o.traits[5]//100
end

local function elemental(o: api.Officer,scroll: boolean): number
    local l=o.level
    local factor=if l>=55 then 25 elseif l>=50 then 20 elseif l>=30 then 10 else 5
    local hp=math.max(1,(30+factor*l)*o.magic*o.traits[5]//100)
    if o.hero==88 or o.hero==129 then hp=hp*(3*l+122)//100 end
    return if scroll then hp+1000 else hp
end

-- 11154
local function haste(mod: number): number
    return if mod>=500 then 5 elseif mod>=350 then 4 elseif mod>=250 then 3 elseif mod>=175 then 2
        elseif mod>=125 then 1 else 0
end

local function spell(e: api.OfficerSpell,r: api.OfficerSpellResult)
    local o,id=e.officer,e.casting
    local l,m,mod=o.level,o.magic,o.traits[5]
    local effect,flat=scaling(id,mod)
    if effect then r.scaled,r.effect,r.flat=true,effect,flat end
    if e.target then
        r.charge=(o.faction==1 and id==spellsByName.shield) or (o.faction==6 and id==spellsByName.bloodlust)
        if o.faction==4 then
            -- 10434 and 10468 what the Soul Eater heals, whatever it casts.
            r.heal=nourishment(o)
        elseif o.faction==7 then
            r.haste=haste(mod)
        end
    end
    if o.faction==8 then
        r.summonedHP=math.clamp(elemental(o,e.scroll),1,1000000)
        r.low=math.clamp((2+l)*m*mod//150,1,1000000)
        r.high=math.clamp((8+l)*m*mod//100,1,1000000)
    end
end

-- 37078 to 37360 the spells of the Arch Mage and the Warden.
local caster={11,13,15,16,17,18,19,20,21,22,23,24,25,26}
local warden={27,28,29,35,38,39,48,53,54,59,60,62,65,66}

-- 37159 the words of a right click in battle. The spells of the Warden have
-- no text of their own in the language files.
local function gauge(id: number,mod: number): string
    local function line(what: string,n: number,unit: string,how: string): string
        return tags("\n"..what..": {~r}"..n..unit.."\nScales with "..how.." spell modifier ("..mod..")")
    end
    if id==27 then return line("Melee damage reduction is",math.clamp(mod//5,20,80),"%{~}","1% per 5")
    elseif id==28 then return line("Range damage reduction is",math.clamp(mod//5,20,80),"%{~}","1% per 5")
    elseif id==29 then return line("Returns damage",math.clamp(mod//10+8,10,90),"%{~}","8+1% per 10")
    elseif id==38 then return line("Resurrects a total of",mod*10,"{~}HP","10HP per 1")
    elseif id==39 then return line("Animates a total of",mod*10,"{~}HP","10HP per 1")
    elseif id==48 then return line("Increases stats by",mod//40,"{~}","+1 per 40")
    elseif id==53 then return line("Increases speed by",mod//30,"{~}","+1 per 30")
    elseif id==54 then return line("Slows down until",math.clamp(100-mod//4,20,80),"{~}","1% per 4")
    elseif id==60 then return line("Total HP",mod*20,"{~}","+20HP per 1")
    elseif id==66 then return line("Summons Fire Elementals",mod//10+5,"{~}","5 +1 element per 10")
    end
    return "\nCasts at advanced level."
end

local function sheet(e: api.HeroSheet, r: api.HeroSheetResult)
    local s,book = e.study,r.book
    if s.path ~= 14 and s.path ~= 24 then return end
    local school = if s.path == 14 then caster else warden
    book.available,book.initial = true,spells[s.faction+1]
    book.title = say("AC_Misc.Commander_Caster_DL")
    book.confirm = say("AC_Misc.Commander_Opt_Hint_Play")
    for i,id in school do book.spells[i-1] = id end
end

local function study(e: api.HeroCommand, r: api.HeroCommandResult)
    local s = e.study
    if s.path ~= 14 and s.path ~= 24 then return end
    local school = if s.path == 14 then caster else warden
    local id,initial = s.spell,spells[s.faction+1]
    if not table.find(school,id) then return end
    if id ~= initial and not s.known then
        local level = math.clamp(s.level,1,5)
        local price,required = ({5000,8000,10000,15000,20000})[level],({5,10,20,30,50})[level]
        if e.phase == "start" then
            r.action,r.price,r.amount = "confirm",price,required
            r.prompt = say("AC_Misc.ACM_Com_Buy_Spell",{Y4=price,Y7=required})
            return
        elseif s.gold < price then
            r.action,r.prompt = "notice",say("AC_Misc.ACM_Com_Buy_Spell_1")
            return
        elseif s.kills < required then
            r.action,r.prompt = "notice",say("AC_Misc.ACM_Com_Buy_Spell_2")
            return
        end
        r.price,r.amount,r.study.sound = price,required,"gold"
    end
    -- A picture buys the spell. Its box also selects it. Checking the
    -- active spell again restores the Commander's starting spell.
    r.action = "study"
    r.study.selected = if not s.mark then s.current elseif s.current == id then initial else id
end

local function preview(e: api.DamageContext, flags: number): string
    local own = e.teams[e.battle.controller]
    if own.officer.path == 24 then return gauge(e.spell,own.officer.traits[5]) end
    if own.officer.path ~= 14 then return "" end
    local n,cost,factor = blast.preview(e,flags)
    return say("AC_Misc.ACM_Com_Buy_Spell_3",{Y52=factor,Y50=n,Y51=cost})
end

-- 17968 to 18055 Aura of Command.
local function aura(e: api.OfficerAura,r: api.OfficerAuraResult)
    local o=e.officer
    r.active=o.path==6 or e.helm or o.inherited==6
    if not r.active then return end
    r.strength,r.speed=4*o.traits[7]//100,2*o.traits[7]//100
    r.radius=if o.path==6 and o.master then 3 else 2
end

return {sheet=sheet,study=study,preview=preview,training=training,spell=spell,aura=aura,nourishment=nourishment,elemental=elemental,haste=haste}
