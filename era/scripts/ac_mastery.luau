--!strict
--@library
-- What the spells of a Master or Grandmaster do in a fight. One blow or shot
-- passes the handlers of "advanced classes skills.erm" one after the other, so
-- the order below is the order of its lines. A blocked hit deals no damage,
-- but the later handlers still run and tell their messages.
local api = require("./api")
local memory = require("./ac_battle_memory")
local equipment = require("./battle_damage").worn
local ids = require("./ids")
local say = require("./text_ac_advanced_classes_skills").say
local spell = ids.spell

local limit = 2147483647
local fire, air, water, earth = 14, 15, 16, 17

local function put(list: {[number]: string},last: number,text: string)
    for i=0,last do
        if list[i]=="" then
            list[i]=text
            return
        end
    end
    error("the blow has more messages than the event can hold")
end

-- The two wards use the same capacity and have independent charges.
local function capacity(rank:number, power:number, doubled:boolean):number
    local value=if rank==5 then power*15+150 else power*10+100
    return if doubled then value*2 else value
end

-- The rank of a magic school, 4 for a Master and 5 for a Grandmaster.
local function school(s: api.DamageTeam,skill: number): number
    return if s.leader.hero>=0 then s.career.skills[skill] else 0
end

local function machine(unit: number): boolean
    return unit>=145 and unit<=149
end

local function blow(event: api.BattleDamage, result: api.BattleDamageResult)
    local hit,impact=event.hit,event.hit.impact
    local a,d=impact.source.stack,impact.target.stack
    if a.side<0 or d.side<0 or hit.battle.controller<0 or impact.kind=="behind" then return end
    local p,fx=hit.physical,result.physical
    local e,r=p.reaction,fx.reaction
    local direct=impact.direct and impact.source.active and p.aimed
    local reply=impact.role=="counter" or impact.role=="extraCounter"
    local mark=event.targetMark
    local hint=""
    local own,foe=hit.teams[a.side],hit.teams[d.side]
    local cast,other,against=e.casts[a.side],e.casts[1-a.side],e.casts[d.side]
    local melee,around=impact.kind=="melee",impact.kind=="around"
    local shot,fires=impact.kind=="shot",impact.kind=="fireball" or impact.kind=="cloud"
    local plain=melee or around or shot
    local order=p.order~="none"
    local visible=not hit.battle.quick
    local n=result.damage
    local function note(key: string,values: {[string]: string|number}) put(fx.notes,14,say("AC_Misc."..key,values)) end
    local function sound(name: string) put(fx.sounds,9,name..".wav") end
    local function show(effect: number)
        for i=0,5 do
            if fx.shown[i]==0 then
                fx.shown[i]=effect
                return
            end
        end
        error("the blow has more pictures than the event can hold")
    end
    local function dodge()
        n,result.stop=0,true
        sound("AIRSHELD")
        note("Air Dodge",{})
    end

    if visible and plain then
        -- 21420 Sorrow: a weaker attacker of a cursed side hits stronger stacks less.
        if order and other.battle[spell.sorrow] and p.source.turns[spell.sorrow]~=0 and school(foe,earth)>=4 and impact.target.tier>impact.source.tier then
            local cut=n*(100-5*(impact.target.tier-impact.source.tier))//100
            note("Sorrow reduce",{damage=n-cut})
            if cut>0 then n=cut end
        end
        -- 21471 Disrupting Ray
        if p.target.turns[spell.disruptingRay]~=0 and school(own,air)>=4 then
            local more=a.count*e.rays*(if school(own,air)==5 then 2 else 1)
            if more~=0 then
                n+=more
                note("Ray Damage",{damage=more})
            end
        end
        -- 21512 Stone Skin: every second blow hardens the stack by one point.
        if against.battle[spell.stoneSkin] and p.target.turns[spell.stoneSkin]~=0 and school(foe,earth)>=4 then
            if bit32.btest(mark,memory.stoneHit) then
                mark-=memory.stoneHit
                fx.defense+=1
                sound("SHIELD")
                show(54)
            else
                mark+=memory.stoneHit
            end
        end
        -- 21551 Prayer
        if order and cast.battle[spell.prayer] and p.source.turns[spell.prayer]~=0 and school(own,water)>=4 and impact.target.undead then
            local share=math.min(125,own.power*2//5+(if school(own,water)==5 then 105 else 100))
            local more=n*share//100-n
            n+=more
            note("Prayer Damage",{damage=more})
        end
        -- 21738. Weakness rests on the cast round, then grows by four
        -- percent per completed round, independent of spell duration.
        if e.weakRounds>0 and p.source.turns[spell.weakness]~=0 and school(foe,water)>=4 and n>0 then
            local cut=math.max(1,n*(100-4*e.weakRounds)//100)
            note("Weakness Damage",{damage=n-cut})
            n=cut
        end
        -- 21755 Shield takes up the first blow against a stack.
        if other.battle[spell.shield] and p.target.turns[spell.shield]~=0 and not bit32.btest(mark,memory.physicalWard) and not impact.target.summoned and school(foe,earth)>=4 then
            local value=capacity(school(foe,earth),foe.power,equipment(foe.leader)[39]==true)
            if n>value then
                n-=value
                note("Shield block",{damage=value})
            else
                note("Shield block",{damage=n})
                n,result.stop=0,true
            end
            sound("CRUSDFND")
            mark+=memory.physicalWard
        end
        -- 21869 Curse counts the harmful spells on the attacker.
        if other.battle[spell.curse] and p.source.turns[spell.curse]~=0 and school(foe,fire)>=4 then
            local count=1
            for _,id in {45,47,50,52,54,61,62} do if p.source.turns[id]~=0 then count+=1 end end
            local cut=n*(100-5*count)//100
            note("Curse reduce",{damage=n-cut})
            n=cut
        end
        -- 21924 Misfortune
        if other.battle[spell.misfortune] and p.source.turns[spell.misfortune]~=0 and school(foe,fire)>=4 and api.draw(0,99)<25 then
            local grand=school(foe,fire)==5
            local share=math.min(if grand then 60 else 50,foe.power//2+(if grand then 25 else 20))
            n-=n*share//100
            sound("MISFORT")
            r.sourceShown=48
            note("Misfortune Damage",{damage=share})
        end
        -- 21981 Fortune steals from the target for the rest of the battle.
        if order and cast.battle[spell.fortune] and p.source.turns[spell.fortune]~=0 and school(own,air)>=4 and
            not machine(a.unit) and not machine(d.unit) then
            local chance=own.power//2+(if school(own,air)==5 then 30 else 20)
            if api.draw(0,99)<chance and e.vulnerable then
                local kind=api.draw(1,4)
                local taken=0
                if kind==1 and d.attack>1 then taken=d.attack-math.max(1,d.attack-4)
                elseif kind==2 and d.defense>1 then taken=d.defense-math.max(1,d.defense-4)
                elseif kind==3 and d.speed>3 then taken=1
                elseif kind==4 and impact.target.low>1 then taken=1 end
                if taken>0 then
                    if kind==1 then r.steal="attack"
                    elseif kind==2 then r.steal="defense"
                    elseif kind==3 then r.steal="speed"
                    else r.steal="damage" end
                    r.stolen=taken
                    hint=say("AC_Misc.Fortune Steal "..kind,{num=taken})
                    sound("MAGCHDRN")
                end
            end
        end
    end
    -- 22242. Hypnotize gives the commanding hero one roll on the
    -- selected target. The engine applies Blind after damage lands.
    if visible and direct and not reply and a.controller==hit.battle.controller and a.side~=a.controller and
        p.source.turns[spell.hypnotize]>0 and ((p.order=="attack" and (melee or around)) or
        (p.order=="shoot" and (shot or fires))) then
        local h=hit.teams[a.controller]
        local rank=school(h,air)
        if rank>=4 then
            fx.blind=api.draw(0,99)<h.power+(if rank==5 then 40 else 20)
        end
    end
    -- 22306. The first successful animation grants one leech to that
    -- stack. Killing the last creature includes an exact lethal hit.
    if e.pool>0 and melee and own.leader.hero>=0 then
        r.leech=true
        local rate=own.power
        if n>=e.pool and school(own,earth)==5 then rate+=15 end
        local missing=math.max(0,impact.source.maximum-impact.source.hp)
        r.healing=math.min(missing,e.pool,n*rate//100)
        if r.healing>0 then
            hint=say("AC_Misc.Animate leech",{})
            sound("ANIMDEAD")
            r.healingShown=74
        end
    end
    if visible then
        -- 22405 Mirth
        if plain and order and cast.battle[spell.mirth] and p.source.turns[spell.mirth]~=0 and school(own,water)>=4 and e.mirth then
            local more=n*(own.power//2+(if school(own,water)==5 then 110 else 100))//100-n
            n+=more
            r.mirth=true
            hint=say("AC_Misc.Mirth Damage",{damage=more})
        end
        -- 22481 Fire Shield calls Fire Elementals. All victims of a blow around
        -- the attacker roll for the shield of the first.
        if (melee or around) and e.flame and e.aim.side>=0 and not e.crowded then
            local s=hit.teams[e.aim.side]
            if school(s,fire)>=4 then
                local grand=school(s,fire)==5
                local power=s.power
                local chance=math.min(if grand then 65 else 50,power//2+(if grand then 20 else 10))
                if api.draw(0,99)<chance then r.fire=power end
            end
        end
        -- 22729 Air Shield
        if (shot or fires) and p.order=="shoot" and against.battle[spell.airShield] and p.target.turns[spell.airShield]~=0 and
            school(foe,air)>=4 then
            if api.draw(0,99)<=foe.power//10+(if school(foe,air)==5 then 8 else 5) then dodge() end
        end
    end
    -- 24951 Bless adds the spell points of the hero to one blow.
    if plain and cast.round[spell.bless] and e.blessed and p.source.turns[spell.bless]~=0 and own.leader.hero>=0 and own.mana>0 then
        n+=own.mana
        r.blessed=true
        note("Bless_SP_Damage",{damage=own.mana})
    end
    -- 25017. Precision uses the power of the shooting stack's hero.
    if (shot or fires) and p.order=="shoot" and own.leader.hero>=0 and school(own,air)>=4 and p.source.turns[spell.precision]~=0 and
        e.precise then
        show(53)
        r.precise=true
        r.splash=math.clamp(n*(own.power//5+20)//100,0,limit)
    end
    -- 25081 Frenzy and 25120 Counterstrike. Only the actual response
    -- against the original attacker counts, including a Hydra's main hit.
    local answer=reply and direct and (melee or around)
    if answer and p.order=="attack" and p.target.turns[spell.frenzy]~=0 and school(foe,fire)>=4 then
        if foe.power//5+(if school(foe,fire)==5 then 30 else 20)>api.draw(0,99) then dodge() end
    end
    if answer and cast.battle[spell.counterstrike] and school(own,air)>=4 and
        p.source.turns[spell.counterstrike]~=0 and p.source.rank[spell.counterstrike]>=3 then
        local more=n*(own.power//3+(if school(own,air)==5 then 120 else 110))//100-n
        if more>0 then
            n+=more
            hint=say("AC_Misc.Counterstrike_Avoid",{damage1=more})
        end
    end
    -- 27045 what a Fire Shield will return.
    if melee or around then
        r.reflection.write,r.reflection.value=true,math.clamp(n,0,impact.target.hp)
    end
    -- 27573 living Earth and Water Elementals.
    if plain and order then
        if against.earth then n=n*95//100 end
        if cast.water then n=n*105//100 end
    end
    if hint~="" then fx.notes[15]=hint end
    if mark~=event.targetMark then
        result.targetMark.write,result.targetMark.value=true,mark
    end
    result.damage=math.clamp(n,0,limit)
end

-- 21816 Shield takes up the first damage spell of the enemy hero.
local function ward(e: api.BattleDamage, r: api.BattleDamageResult)
    local hit=e.hit
    local target=hit.impact.target
    if hit.battle.quick or hit.spell<10 or r.damage<=0 or target.stack.side<0 or target.summoned or
        bit32.btest(e.targetMark,memory.magicWard) then return end
    local team=hit.teams[target.stack.side]
    local rank=team.career.skills[earth]
    if team.leader.hero<0 or rank<4 then return end
    local taken=math.min(r.damage,capacity(rank,team.power,equipment(team.leader)[39]==true))
    if taken<=0 then return end
    r.targetMark.write,r.targetMark.value=true,e.targetMark+memory.magicWard
    r.damage-=taken
    r.cue.message=say("AC_Misc.Shield block 2",{damage=taken})
    r.cue.sound="CRUSDFND.wav"
end

-- 22595 Slayer: a Crushing Blow against the mightiest creatures.
type StrikeStats = {read count:number, read attack:number, read defense:number, read speed:number}

local function crushingBlow(rank:number, power:number, d:StrikeStats, tier:number, name:string):(number,number,number,string)
    if rank<4 or d.count<=0 then return 0,0,0,"" end
    if api.draw(0,99)>=power//2+(if rank==5 then 30 else 20) or tier<6 then return 0,0,0,"" end
    if d.attack<=1 and d.defense<=1 and d.speed<=3 then return 0,0,0,"" end
    local kind=api.draw(0,6)
    local function less(old: number,by: number): number
        return math.max(old-by,if old<1 then old else 1)-old
    end
    local a,b,s=0,0,0
    if kind==0 or kind==3 or kind==4 or kind==6 then a=less(d.attack,5) end
    if kind==1 or kind==3 or kind==5 or kind==6 then b=less(d.defense,5) end
    if kind==2 or kind>=4 then s=less(d.speed,3) end
    if a==0 and b==0 and s==0 then return 0,0,0,"" end
    -- Subtraction preserves the printed zero for an unchanged stat.
    return a,b,s,say("AC_Misc.crushingBlow",{mon=name,atk=0-a,def=0-b,spd=0-s})
end

local function crush(e: api.BattleStrike, r: api.BattleStrikeResult)
    if not e.slayer then return end
    local index = e.impact.source.stack.side
    if index < 0 then return end
    local s, d, o = e.teams[index], e.impact.target, r.target
    o.attack, o.defense, o.speed, o.cue.message = crushingBlow(s.career.skills[fire], s.power, d.stack, d.tier, d.name)
    if o.cue.message ~= "" then o.cue.sound, o.cue.effect, o.cue.delay = "DWRFDFND.wav", 14, 100 end
end

-- The part of the hero in a Fire Shield.
local function flames(skills: {read [number]: number},power: number,orb: boolean,upgrade: number): number
    local rank=skills[fire]
    -- Advanced ranks multiply the Expert base.
    local base=50*(1+math.min(rank,3))
    local magic=(power*15+base)*(if rank==5 then 125 elseif rank==4 then 115 else 100)//100+50*upgrade
    magic=magic*(100+10*skills[25])//100
    return if orb then magic*125//100 else magic
end

-- 27136 Fire_Shield_Calculation. The shield bearer supplies the magic.
-- The attacker and its controlling hero supply personal protection.
local function reflect(e: api.BattleDamage, r: api.BattleDamageResult)
    local hit=e.hit
    local source,target=hit.impact.source.stack,hit.impact.target.stack
    if source.side<0 or target.controller<0 then return end
    local shield,foe=hit.teams[source.side],hit.teams[target.controller]
    local n=hit.base//5
    if hit.school.cast and shield.leader.hero>=0 then
        local orb=equipment(shield.leader)[81]==true
        n+=flames(shield.career.skills,shield.power,orb,hit.school.upgrade)
    end
    if foe.leader.hero>=0 then
        local officer=target.unit>=ids.creature.commanderFirstA and target.unit<=ids.creature.commanderLastD
        local worn=equipment(foe.leader)
        local rank=foe.career.skills[26]
        if not officer then n=n*({100,90,85,80,75,70})[rank+1]//100 end
        local chance=({0,10,15,20,25,30})[rank+1]
        for item,bonus in {[57]=10,[58]=15,[59]=20} do if worn[item] then chance+=bonus end end
        if api.draw(0,100)<=chance then n=0 end
        for _,item in {37,39,43} do if worn[item] then n-=50 end end
        n=math.max(0,n)
        if officer then
            local o=foe.officer
            local golem=o.golem+(({10,15,20,30,40})[o.magic] or 0)+(({10,15,20,25,30})[rank] or 0)
            n=n*(100-golem)//100
        end
    end
    if hit.school.guarded then n//=2 end
    r.damage=math.clamp(n,1,limit)
end

-- 22869. The last Incinerate belongs to the field, fire arrows to this stack.
local function burn(e: api.BattleDamage, r: api.BattleDamageResult)
    r.damage=math.min(limit,r.damage+e.hit.school.accumulated)
    r.cue.message=say("AC_Misc.Burn Damage",{damage=r.damage})
end

-- 27473 the elementals of a commander.
local function call(e: api.BattleCast,r: api.BattleCastResult)
    local id=e.cast.spell
    local side=e.battle.controller
    if id<66 or id>69 or side<0 then return end
    if e.armies>=20 then
        r.notice=say("AC_Misc.Summon_2",{})
        return
    end
    -- Two columns behind the army. Test both hexes in each row before
    -- continuing to the next row so the same roll picks the same place.
    for row=0,10 do
        for offset=0,1 do
            local hex=row*17+1+side*13+offset
            if e.vacant[hex] then
                r.hexes[r.locations]=hex
                r.locations+=1
            end
        end
    end
    if r.locations==0 then
        r.notice=say("AC_Misc.Summon_3",{})
        return
    end
    local mask=({2,8,4,1})[id-65]
    local n=(e.order.officer.magic+1)*(if bit32.btest(e.cast.terrain,mask) then 3 else 2)
    if e.leader.worn[({81,80,82,79})[id-65]] then n=n*5//4 end
    r.quantity=n
    r.creature=({114,113,115,112})[id-65]
end

return {flames=flames, blow=blow, ward=ward, crush=crush, reflect=reflect, burn=burn, call=call}
