--!strict
--@library
-- What the Advanced Classes Mod adds to one blow or shot. The original does it
-- in dozens of handlers that read and write the damage one after the other, so
-- the order below is the order of its lines. A blocked hit deals no damage,
-- but the later handlers still run and tell their messages.
local api = require("./api")
local ids = require("./ids")
local relics = require("./ac_relics")
local say = require("./text_ac_advanced_classes_skills").say
local spell = ids.spell
local worn = require("./battle_damage").worn
local potency = require("./ac_spell_damage")
local cells = require("./ac_battle_memory")
local place = require("./ac_reinforcements").place

local function write(slot: api.MemoryEdit, value: number)
    slot.write, slot.value = true, value
end

local limit = 2147483647
local fireproof = {[33]=true,[52]=true,[53]=true,[82]=true,[83]=true,[114]=true,[116]=true,[117]=true,[121]=true,
    [125]=true,[129]=true,[130]=true,[131]=true,[155]=true,[158]=true,[164]=true,[195]=true}
-- Vampire Lords, Ghosts and Blood Dragons drain by themselves.
local drains = {[63]=true,[159]=true,[154]=true}

local function officer(unit: number): boolean
    return unit>=174 and unit<=191
end

local function machine(unit: number): boolean
    return unit>=145 and unit<=149
end

-- An Ancient can keep the mastery of its former class.
local function mastery(o: api.Officer,id: number): boolean
    return (o.path==id and o.master) or o.inherited==id
end

local function single(n: number): number
    local x=string.unpack("<f",string.pack("<f",n))
    return x::number
end

-- The commander of a town, or the Arcanist's second ability.
local function gift(unit: number,o: api.Officer,town: number): boolean
    return (unit-174)%9==town or bit32.btest(o.second,bit32.lshift(1,town))
end

type Reply = {[number]: string}

local function put(list: Reply,last: number,text: string)
    for i=0,last do
        if list[i]=="" then
            list[i]=text
            return
        end
    end
    error("the hit has more messages than the event can hold")
end

local function show(r: api.HitResult,effect: number)
    for i=0,3 do
        if r.shown[i]==0 then
            r.shown[i]=effect
            return
        end
    end
    error("the hit has more pictures than the event can hold")
end

local function cast(r: api.HitResult,id: number,turns: number,rank: number)
    for i=0,3 do
        local c=r.casts[i]
        if c.turns==0 then
            c.spell,c.turns,c.rank=id,turns,rank
            return
        end
    end
    error("the hit has more spells than the event can hold")
end

-- ACM_Calc_Physical_Crit, 7971.
local function critical(h: api.Adventurer): (number,number)
    local chance,power=0,120
    if bit32.btest(h.career.path,1) then
        chance=if h.career.level==5 then 20 elseif h.career.level>=4 then 10 else 0
    end
    if relics.count(h.worn,relics.sets.warrior)==3 then
        chance+=h.victories[0]//3
        power+=h.victories[0]//3
    end
    if h.worn[7] then chance+=5 end
    if h.worn[48] then chance+=3 end
    if h.worn[46] then chance+=3 end
    if relics.count(h.worn,relics.sets.fortune)>=3 then chance+=5 end
    if relics.count(h.worn,relics.sets.light)>=4 then
        chance+=5
        power+=10
    end
    if relics.count(h.worn,relics.sets.dark)>=4 then power+=10 end
    local dragon=relics.count(h.worn,relics.sets.dragon)
    if dragon>=4 then chance+=5 end
    if dragon>=5 then power+=20 end
    return chance+h.discoveries[4],power+h.discoveries[5]
end

-- 18940, what a commander's class, a spell of its own or an artifact adds.
local function lessons(e: api.Hit,n: number): number
    local a,d,x=e.attacker,e.target,e.sides[e.attacker.side]
    local o,h=x.officer,x.leader
    local k=o.kills
    if officer(a.unit) then
        local path=o.path
        if path==11 and d.tier>=6 then n=n*(100+2*k+10)//100 end
        if path==12 then
            -- A creature with more than 5000 health loses half as much.
            local share=math.min(50,k//7+7)
            n+=d.count*d.health*share//(if d.health>5000 then 200 else 100)
        end
        if path==21 and not d.living then n=n*(100+2*k+10)//100 end
        if path==27 then n=n*(100+x.distance*math.min(5,k//50+1))//100 end
    end
    if not e.shooting and e.bloodlust and a.turns[spell.bloodlust]>0 then
        n+=(50+d.count*d.health*2//100+o.magic*o.level*3)*o.traits[5]//100
    end
    if h.career.path==4 and h.career.level==5 then n+=a.count end
    if e.shooting then
        if h.worn[60] then n+=4*h.level end
    else
        if d.living and h.worn[8] then n+=2*h.level+25 end
        if d.undead and h.worn[9] then n+=2*h.level+30 end
    end
    local devil=relics.count(h.worn,relics.sets.devil)
    if devil>=3 then n+=50 end
    if devil>=4 then n+=100 end
    return n
end

-- The rules of OnStackToStackDamage.
local function weigh(e: api.Hit,r: api.HitResult)
    local a,d=e.attacker,e.target
    local x,y,holder=e.sides[a.side],e.sides[d.side],e.sides[a.control]
    local n=e.damage
    -- 17369 the Hardened Shield takes half of the first hit of a battle.
    if not e.preview and n>0 and y.hardened and y.present and y.leader.worn[154] then
        local half=math.max(1,n//2)
        if n>half then
            show(r,86)
            put(r.notes,15,say("AC_Misc.Hardened_Shield_Block",{damage=n-half}))
            r.hardened=true
            n=half
        end
    end
    -- 17398 Mithril Mail, 17426 Sword of Sharpness and Dragon Eye Ring.
    if n>0 and y.present and y.leader.worn[147] and d.tier==0 then
        n=math.min(n,math.max(1,n-e.constant//2))
    end
    if n>0 and holder.present then
        if holder.leader.worn[148] and d.health>=500 then n+=e.constant//4 end
        if holder.leader.worn[153] and d.dragon then n+=e.constant//4 end
    end
    if x.present and a.unit==146 and e.shooting then n=n*x.efficiency//100 end
    if x.present and not e.preview then n=lessons(e,n) end
    r.damage=math.clamp(n,0,limit)
end

local function reduction(value: number,cut: number,floor: number): number
    return math.min(cut,math.max(0,value-floor))
end

local function strike(e: api.Hit,r: api.HitResult)
    local a,d=e.attacker,e.target
    local x,y=e.sides[a.side],e.sides[d.side]
    local chief=officer(a.unit)
    local n=e.damage
    local function note(text: string) put(r.notes,15,text) end
    local function sound(name: string) put(r.sounds,7,name..".wav") end
    local function block()
        n,r.blocked=0,true
    end

    if e.luck==-1 then n=math.max(1,n//2) elseif e.luck>0 then n=n*e.luck//100 end
    -- Only the table of the hero (12223) counts the second victim of a breath.
    if e.kind=="behind" then
        if e.action~="none" and e.sides[e.acting].present then r.dealt=math.min(n,d.life) end
        api.draw(0,100) -- 17027 draws before it asks for the kind of the hit.
        r.damage=math.clamp(n,0,limit)
        return
    end
    local kind=e.kind
    local usual=kind=="melee" or kind=="shot" or kind=="around"
    local fought=e.action~="none"
    local attack=e.action=="attack"

    -- The counterattack scope excludes a preemptive Gnoll strike.
    if usual and kind~="shot" and attack and e.answer and y.present
        and bit32.btest(y.leader.career.path,1) and y.leader.career.level==5 then
        n//=2
        sound("CRUSDFND")
        note(say("AC_Misc.Damage Avoid",{damage1=n}))
    end
    -- 7936 only an order to strike brings critical hits, never one to shoot.
    if usual and attack and x.present then
        local chance,power=critical(x.leader)
        local more=n*power//100
        if chance>api.draw(0,100) and more>n then
            sound("slayer")
            note(say("AC_Misc.Critical Hit",{damage2=more-n}))
            n=more
        end
    end
    -- 8702 only tells what the damage above already holds.
    if usual and x.present and x.leader.career.path==4 and x.leader.career.level==5 and a.count~=1 then
        note(say("AC_Misc.Coordinated_Damage",{damage=a.count}))
    end
    -- 8940
    if usual and fought and y.present and not d.summoned and y.leader.career.path==6 and y.leader.career.level>=4 then
        local shield=math.min(4*y.leader.level,n)
        note(say("AC_Misc.Natural Resistance",{name=y.name,damage=shield}))
        if shield>=n then
            sound("CRUSDFND")
            block()
        else
            n-=shield
        end
    end
    -- 10550 the Shield of the Hierophant breaks at the first contact.
    if usual and e.shield and d.turns[spell.shield]>0 and not d.summoned then
        local o=y.officer
        local total=(50+d.count*d.health//100+o.magic*o.level*2)*o.traits[5]//100
        sound("CRUSDFND")
        note(say("AC_Misc.Shield block",{damage=math.min(n,total)}))
        if n>total then n-=total else block() end
        r.shield=true
    end
    -- 10636
    if usual and kind~="shot" and e.bloodlust and a.turns[spell.bloodlust]>0 and x.present then
        local o=x.officer
        note(say("AC_Misc.Oger_Damage",
            {damage=(50+d.count*d.health*2//100+o.magic*o.level*3)*o.traits[5]//100}))
        r.bloodlust=true
    end
    -- 10732. A full pool earns nothing and a surplus is never spent.
    local z=e.sides[e.acting]
    if usual and fought and chief and x.present and z.present and gift(a.unit,z.officer,2) then
        local l=z.officer.level
        local gain=(if l>=50 then 6 elseif l>=35 then 4 elseif l>=20 then 3 else 2)*z.officer.traits[6]//100
        r.mana=math.max(0,math.min(gain,z.maximum-z.mana))
        if r.mana>0 then
            note(say("AC_Misc.Temple Guardian",{points=r.mana,hero=z.name}))
        end
    end
    local dealt=math.min(n,d.life)
    -- 10822. Surrounding attacks earn 80 percent of the usual payment.
    if usual and fought and chief and x.present and gift(a.unit,x.officer,5) and dealt>0 and x.gold<1000000 then
        local gold=dealt*80//100
        if kind=="around" then gold=gold*80//100 end
        local total=math.clamp(x.gold+gold*x.officer.traits[6]//100,0,1000000)
        if total>x.gold then
            r.gold=total-x.gold
            note(say("AC_Misc.Brute",{gold=total}))
        end
    end
    -- 10938
    if usual and fought and chief and x.present and gift(a.unit,x.officer,0) and dealt>0 and x.experience<10000000 then
        local lesson=if e.action=="shoot" then dealt//2 else dealt
        local own,mod=single((x.officer.level*5+200)/100),single(x.officer.traits[6]/100)
        local gain=math.floor(single(single(lesson*own)*mod))
        local total=math.clamp(x.experience+gain,0,10000000)
        if total>x.experience then
            r.experience=total-x.experience
            note(say("AC_Misc.Paladin 2",{Experience=total}))
        end
    end
    -- 11382 the fire of the Magogs spares their own side.
    if kind=="fireball" and not e.aimed and e.acting==d.side then r.blocked=true end
    -- 12223 the damage for the hero's table, before the rules that follow.
    if fought and z.present then r.dealt=math.min(n,d.life) end
    -- 16318
    if usual and fought and y.present and not d.summoned and y.leader.worn[163] then
        if n<=50 then block() else n-=50 end
    end
    -- 16839 Pendant of Holiness, 16876 Pendant of Free Will.
    if usual and fought and x.present and not e.quick then
        if x.leader.worn[102] and api.draw(0,99)<20 and not d.undead and d.turns[spell.curse]<3 then
            cast(r,spell.curse,2,3)
            show(r,40)
            sound("CURSE")
        end
        if x.leader.worn[105] and api.draw(0,if e.action=="shoot" then 180 else 130)<=6 and not d.steadfast then
            cast(r,spell.hypnotize,1,3)
            show(r,21)
            sound("HYPNOTIZ")
        end
    end
    -- 16951 Armor of Wonder, 16988 Breastplate of Petrified Wood, 17024 Targ
    -- of the Rampaging Ogre.
    local armored=y.present and not officer(d.unit) and not machine(d.unit) and not d.summoned
    if armored then
        local w,l=y.leader.worn,y.leader.level
        local plate=0
        if e.action=="shoot" and (kind=="shot" or kind=="fireball" or kind=="cloud") and w[31] then plate=2*l+5 end
        if attack and kind=="melee" and w[25] then plate=2*l end
        if plate>0 then
            if plate>=n then
                sound("CRUSDFND")
                block()
            else
                n-=plate
            end
        end
    end
    if api.draw(0,100)<=7 and armored and attack and kind=="melee" and y.leader.worn[16] and n//2>0 then
        n//=2
        sound("CRUSDFND")
        note(say("AC_Misc.Targe_Ramping_Ogre_Block",{damage=n}))
    end
    -- 17168 Red Dragon Flame Tongue, stronger with the Dragon's Fire.
    local flame=kind=="melee" and attack and not e.quick and api.draw(0,1)==1
    if kind=="melee" and attack and not e.quick and x.present and not d.fireproof and not fireproof[d.unit] then
        local h=x.leader
        local orb=h.worn[81]
        if flame and d.turns[spell.protectionFromFire]==0 and h.worn[38] then
            local pieces=relics.count(h.worn,relics.sets.dragon)
            local fire=api.draw(5,105)+2*h.level
            if pieces>=4 then fire+=50 end
            if pieces>=5 then fire+=100 end
            if orb then fire*=2 end
            n+=fire
            note(say("AC_Misc.Red Dragon Flame",{damage3=fire}))
        end
        -- 17212 the whole Dragon's Fire sets the victim on fire.
        if (d.turns[spell.protectionFromFire]==0 or d.rank[spell.protectionFromFire]~=3)
            and relics.count(h.worn,relics.sets.dragon)==6 and n*25//100~=0 then
            r.burn=n*25//100
            cast(r,spell.fireball,if e.first then 2 else 1,3)
        end
    end
    -- 17246
    if usual and fought and y.present then
        local s=y.leader.worn
        local chance=(if s[97] then 3 else 0)+(if s[69] then 3 else 0)
        if s[97] and s[69] and s[99] then chance=10 end
        if (y.leader.worn[97] or y.leader.worn[69]) and api.draw(0,100)<chance then
            sound("AIRSHELD")
            block()
            note(say("AC_Misc.Air Dodge",{}))
        end
    end
    -- These two ask for the attacker itself.
    local own=e.attacker
    local holder=e.sides[own.control]
    -- 17771 what the attacker drains after the blow.
    if (kind=="melee" or kind=="around") and n>0 and d.living and not drains[own.unit] then
        local share=0
        if holder.present and holder.leader.worn[55] then
            share=1+(if holder.leader.worn[54] and holder.leader.worn[56] then 4 else 0)
        end
        if officer(own.unit) and e.sides[own.side].present and e.sides[own.side].officer.path==19 then share+=25 end
        r.drain=n*share//100
    end
    -- 19160 a commander strikes the stacks around with half its power.
    if kind=="around" and chief and not e.aimed then
        local share=if holder.present and holder.leader.hero==105 then 2*holder.leader.level+73 else 50
        if n*share//100>0 then n=n*share//100 end
    end
    -- Weak stacks already at or below the floor cannot be weakened further.
    if usual and fought and chief and x.present and mastery(x.officer,3) and api.draw(0,1)==1 then
        local cut=api.draw(1,2)
        r.speed=-reduction(d.speed,cut,3)
        r.attack=-reduction(d.attack,cut,1)
    end
    -- 19328
    if usual and fought and api.draw(0,99)<=x.chance and chief and x.present and x.officer.path==17 and n>0 then
        local good=api.draw(0,5)
        local amount=(api.draw(1,2)+(if x.officer.master then 1 else 0))*(100+x.officer.kills)//100
        r.goods[good]=amount
        r.chance=math.max(20,x.chance-10)
        note(say("AC_Misc.Com_Scout_Res",{amount=amount,resources="~>SMALRES.def:"..good}))
    end
    r.damage=math.clamp(n,0,limit)
end

local function finish(e: api.Hit,r: api.HitResult)
    local a,d=e.attacker,e.target
    local x,y=e.sides[a.side],e.sides[d.side]
    local chief,hit=officer(a.unit),officer(d.unit)
    local fought=e.action~="none"
    local kind=e.kind
    local n=e.damage
    r.blocked=e.blocked
    if kind~="melee" and kind~="shot" and kind~="around" then
        r.damage=n
        return
    end
    local function note(text: string) put(r.notes,15,text) end
    local function sound(name: string) put(r.sounds,7,name..".wav") end

    -- 35888 a commander blocks half of the damage.
    if fought and hit and e.block then
        local chance,share=30,50
        if y.present and y.leader.hero==36 then
            chance=math.clamp(y.leader.level//2+30,30,100)
            share=100-math.clamp(y.leader.level//2+50,50,95)
        end
        if api.draw(0,99)<chance then
            n=n*share//100
            sound("CRUSDFND")
            show(r,84)
        end
    end
    -- 36612
    if fought and hit and y.present and a.tier>=6 and y.officer.path==11 and y.officer.master then n//=2 end
    -- A Sniper has one shot per round, whether or not a cart supplied it.
    r.spent=kind=="shot" and e.action=="shoot" and chief and x.present and x.officer.path==12
    -- Apply the bonus once to each answer, including the mastery follow-up.
    if e.answer and kind~="shot" and e.action=="attack" and chief and x.present and x.officer.path==13 then
        n=n*(100+x.officer.kills+5)//100
    end
    -- An Avenger absorbs the damage after its reduction. The first fatal
    -- transfer leaves a master on one HP, even when the hit is exactly lethal.
    if fought and e.guard>0 then
        n=math.min(e.guard,n*math.max(10,100-(y.officer.kills//4+5))//100)
        if n==e.guard and e.saver and y.officer.master then
            note(say("AC_Misc.ACM_Com_Avenger_Revive",{}))
            r.saved=true
            n=e.guard-1
        end
        r.transfer=n
        n=1
        r.absorbed=say("AC_Misc.ACM_Com_Avenger_Absorb",{Y50=r.transfer})
    end
    -- 37988
    if fought and hit and y.present and y.officer.path==7 then
        local s=d.speed
        local chance=if s>=100 then 75 elseif s>80 then 60 elseif s>65 then 55 elseif s>50 then 50 else s
        if api.draw(0,99)<=chance then
            sound("AIRSHELD")
            n,r.blocked=0,true
            note(say("AC_Misc.Air Dodge",{}))
        end
    end
    -- 38150
    if kind=="shot" and e.action=="shoot" and not e.answer and chief and x.present and x.officer.path==18 and n~=0 then
        -- Even a one-point shot makes the cloud and calls BM:K0.
        r.cloud=true
        r.splash=math.min(limit,n//2*(100+x.officer.kills+10)//100)
    end
    r.damage=math.clamp(n,0,limit)
end

local function hit(e: api.Hit,r: api.HitResult)
    if e.part=="weigh" then weigh(e,r) elseif e.part=="strike" then strike(e,r) else finish(e,r) end
end

-- Each continuation sees what the last request actually changed, including
-- a nested cast or retaliation. The party that owns the stack supplies its
-- commander. Only the weapon uses the current controller's equipment.
local stun, fire, learn, answer, shaman, weapon, slayer, summon = 0,1,2,3,4,5,6,7

local function weaken(foe: string, r: api.StrikeChange, attack: number, defense: number, speed: number)
    if attack == 0 and defense == 0 and speed == 0 then return end
    r.attack, r.defense, r.speed = -attack, -defense, -speed
    local cue = r.cue
    cue.message = say("AC_Misc.crushingBlow", {mon=foe, atk=attack, def=defense, spd=speed})
    cue.sound, cue.effect, cue.delay = "DWRFDFND.wav", 14, 100
end

-- 17125. The Ogre's Club is installed last and stuns before the other effects.
local sounds = {[0]="wood weapon vs leather01l.wav", "wood weapon vs leather02m.wav",
    "wood weapon vs leather03h.wav", "wood vs metal01l.wav", "wood vs metal02m.wav", "wood vs metal03h.wav"}
local function club(e: api.BattleStrike, r: api.BattleStrikeResult, team: api.DamageTeam)
    if e.impact.ranged or not e.impact.source.active or team.leader.hero < 0 then return end
    local items = worn(team.leader)
    if not items[10] then return end
    local chance = if relics.count(items,relics.sets.basilisk) == 4 then 12 else 6
    local d = e.impact.target
    if api.draw(0,99) <= chance and d.stack.count > 1 and d.living and not d.acted then
        local change = r.target
        change.endTurn, change.clearAnswers = true, true
        if e.visible then change.cue.sound = sounds[api.draw(0,5)] end
        change.cue.effect, change.cue.delay = 49, 100
    end
end

-- 11218. A Fire Mage uses the hero's share of the spell and the officer's
-- own power bonus. HE:A2 distinguishes exactly one Orb of Tempestuous Fire.
local function burst(e: api.BattleStrike, r: api.BattleStrikeResult, team: api.DamageTeam, flags: number)
    local q = e.quote
    if q.spell == 0 then return end
    local orbs = 0
    for i = 0, 18 do
        if team.leader.worn[i] == 81 then orbs += 1 end
    end
    local share = potency.share(potency.leader(team), q.spell, q.power, if bit32.btest(flags,1) then q.upgrade else 0)
    if orbs == 1 then share += 25 end
    local plain = if q.spell == spell.inferno then 90 else 60
    local extra = 5 * team.power * share // 100 * team.officer.traits[5] // 100 - plain
    local area = r.area
    area.spell, area.rank, area.hostile = q.spell, 3, true
    area.quantity = math.clamp(q.factor * 3 + math.clamp(extra, 0, 1073741823), 0, limit)
end

-- 17807. The wound is part of the current stack, even above its initial size.
local function drain(e: api.BattleStrike, r: api.BattleStrikeResult)
    local a = e.impact.source.stack
    if e.drain == 0 or a.count < 1 or a.health < 1 then return end
    local gain = math.min(e.drain, math.max(0, a.initial - a.count) * a.health + a.wound)
    if gain < 1 then return end
    local risen = (gain - a.wound + a.health - 1) // a.health
    local text = say(if a.count == 1 then "AC_Misc.Drain_0" else "AC_Misc.Drain_1",
        {atkMon=e.impact.source.name,defMon=e.impact.target.name,num=gain})
    if risen > 0 then
        text ..= say(if risen == 1 then "AC_Misc.Drain_Rise_0" else "AC_Misc.Drain_Rise_1", {num=risen})
    end
    r.source.restore = gain
    local cue = r.source.cue
    cue.message, cue.sound, cue.effect, cue.delay = text, "DRAINLIF.wav", 74, 100
end

-- 38255. Each qualifying rank draws again, replacing the previous choice.
local function undead(e: api.BattleStrike, r: api.BattleStrikeResult, team: api.DamageTeam)
    local o = team.officer
    local right = e.impact.source.stack.side == 1
    local kept = if right then e.right else e.left
    if e.battle.quick or o.path ~= 28 or kept[cells.summons] <= 0 then return end
    local k, unit = o.kills, 0
    if o.master then unit = api.draw(56,69)
    else
        unit = 56 + 2 * api.draw(0,2)
        for i, need in {20,30,40,50} do
            if k > need then unit = 56 + 2 * api.draw(0,2+i) end
        end
    end
    if e.formation.standing >= 19 then return end
    local level = team.leader.level
    local strength = 20 * e.impact.target.tier + (if level >= 50 then 2 * level else level)
        + 2 * k + e.impact.source.high // 10 + 10 * o.magic + o.traits[5]
    if place(e.formation, r.arrival, unit, strength) then
        local out = if right then r.right else r.left
        write(out[cells.summons], kept[cells.summons] - 1)
        write(out[cells.strength], strength)
    end
end

local function after(e: api.BattleStrike, r: api.BattleStrikeResult, flags: number)
    if e.stage ~= "after" then return end
    local a, d = e.impact.source.stack, e.impact.target.stack
    if a.side < 0 then return end
    local team = e.teams[a.side]
    local o = team.officer
    local chief = officer(a.unit) and team.leader.hero >= 0
    local shot = e.impact.ranged

    if e.step == stun then
        club(e, r, team)
        if not shot and chief and a.count > 0 and d.count > 0 and (o.path == 9 or o.inherited == 9) then
            r.quote = if o.master then spell.inferno else spell.fireball
            r.resume = fire
        else
            r.resume = if chief then learn else answer
        end
    elseif e.step == fire then
        burst(e, r, team, flags)
        r.resume = learn
    elseif e.step == learn then
        -- 11277, 11398 and 11458. A Fire Mage learns only from its burst.
        r.study = e.fired and o.kills < o.maximum and api.draw(0,2) == 0
        if chief and a.count > 0 and o.path ~= 9 then r.credit = math.min(4, e.kills) end
        r.resume = answer
    elseif e.step == answer then
        if shot then
            -- 36807. The allowance is spent before looking for another victim.
            local kept = if a.side == 1 then e.right else e.left
            if chief and not e.battle.quick and o.path == 22 and kept[cells.shots] > 0 then
                local out = if a.side == 1 then r.right else r.left
                write(out[cells.shots], kept[cells.shots] - 1)
                r.follow = "shot"
            end
        else
            drain(e,r)
            -- 36939. Even a commander with no extra answer draws the coin.
            local replying = e.impact.role == "counter" or e.impact.role == "extraCounter"
            if replying and api.draw(0,1) == 1 and not e.battle.quick and chief and
                o.path == 13 and o.master and e.fresh then r.follow = "counter" end
        end
        r.resume = if chief and gift(a.unit, o, 7) then shaman else weapon
    elseif e.step == shaman then
        -- 11035. The passive of the attacking commander includes the inherited gift.
        if d.count > 0 and chief and gift(a.unit, o, 7) and api.draw(0,99) < (o.level//2+40)*o.traits[6]//100
            and (d.attack > 1 or d.defense > 1 or d.speed > 3) then
            local pick, level = api.draw(0,6), o.level
            local cut = if level >= 55 then 5 elseif level >= 45 then 4 elseif level >= 30 then 3 else 2
            local slow = if level >= 25 then 2 else 1
            weaken(e.impact.target.name, r.target,
                if pick==0 or pick==3 or pick==4 or pick==6 then reduction(d.attack,cut,1) else 0,
                if pick==1 or pick==3 or pick==5 or pick==6 then reduction(d.defense,cut,1) else 0,
                if pick==2 or pick>=4 then reduction(d.speed,slow,1) else 0)
        end
        r.resume = weapon
    elseif e.step == weapon then
        -- 17306. The weapon sees the result of the Shaman's first reduction.
        if d.count > 0 and a.controller >= 0 then
            local h = e.teams[a.controller].leader
            if h.hero >= 0 and worn(h)[if shot then 152 else 146] and api.draw(0,99) < 10 then
                weaken(e.impact.target.name,r.target,reduction(d.attack,4,1),
                    reduction(d.defense,4,1),reduction(d.speed,1,3))
            end
        end
        if e.slayer then r.resume = slayer
        elseif chief and o.path == 28 then r.resume = summon end
    elseif e.step == slayer then
        if chief and o.path == 28 then r.resume = summon end
    elseif e.step == summon and chief then
        undead(e,r,team)
    end
end

local function start(e: api.HitStart,r: api.HitStartResult)
    local a,x=e.actor,e.side
    local o,h=x.officer,x.leader
    local chief=officer(a.unit) and x.present
    local striking=e.action=="attack" or e.action=="shoot"
    -- 6064 how often the stack strikes once more.
    if x.present and not e.quick then
        if chief and striking then
            local coin,luck=api.draw(0,2)==1,api.draw(0,3)==1
            local old=if o.path==29 then o.inherited else 0
            local more=0
            if e.action=="attack" then
                if coin and o.path==1 and o.master then more+=1 end
                if coin and (old==1 or old==7) then more+=1 end
            else
                if coin and o.path==2 and o.master then more+=1 end
                if coin and (old==2 or old==7) then more+=1 end
            end
            if luck and (o.path==11 or o.path==21) then more+=1 end
            if o.path==17 then more+=1 end
            if o.master and (o.path==7 or o.path==17 or o.path==27) then more+=1 end
            r.strikes+=more
        end
        -- The Ballista is not left out like the other machines.
        if (a.unit==146 or not machine(a.unit)) and relics.count(h.worn,relics.sets.devil)==5 and api.draw(0,3)==3 and striking then
            r.strikes+=1
        end
    end
    -- 10684 the Succubus charms before it strikes.
    local d=e.target
    if chief and e.action=="attack" and e.aimed and gift(a.unit,o,3) and not d.steadfast and d.turns[spell.antiMagic]==0
        and d.rank[spell.antiMagic]<=0 then
        r.charmLimit=(a.health+75*o.level)*o.traits[6]//100
        if d.count*d.health<r.charmLimit then
            r.charm=true
            r.note=say("AC_Misc.cast0",{castMon=e.name,targetMon=e.foe,spell=e.spell})
        end
    end
    -- 10907 the Paladin brings creatures back before its spell works.
    if chief and e.action=="cast" and e.aimed and (a.unit-174)%9==0 and d.count<d.initial then
        local known=d.tier>=0 and d.tier<=6
        local chance=(if known then ({85,82,80,78,75,65,45})[d.tier+1] else 0)+math.modf((o.traits[5]-100)/4)
        if api.draw(0,99)<=chance and known then r.resurrect=7-d.tier end
    end
    -- 11791 half of the casts teach a commander with a class. The draw belongs to
    -- every order of every stack.
    r.teach=api.draw(0,100)<=50 and chief and e.action=="cast" and o.path>0
    -- 38029
    if chief and o.path==27 and (e.action=="move" or e.action=="attack") then
        r.distance=if e.action=="attack" then e.distance-1 else e.distance
    end
end

local function over(e: api.HitOver,r: api.HitOverResult)
    local a,s=e.acting,e.side
    local o=s.officer
    -- 10296. A responding Soul Eater raises its own army. Choose from
    -- actual recipients, preferring Warriors, before the final casualty count.
    if e.before>e.after then
        for _,unit in {57,56} do
            local slots: {number}={}
            for i=0,7 do
                local b=e.bones[i]
                if b.unit==unit and b.room>0 then table.insert(slots,i) end
            end
            if #slots>0 then
                local slot=slots[if #slots==1 then 1 else api.draw(1,#slots)]
                local n=(e.before-e.after)//5
                if e.shooting then n//=2 end
                r.slot=slot
                r.raised=math.clamp(n*e.passive//100,1,e.bones[slot].room)
                r.note=say("AC_Misc.Soul_Eater_raise",{amount=r.raised})
                break
            end
        end
    end
    if not officer(a.unit) or not s.present then return end
    if o.path==26 then
        -- 37939
        if e.trophy and o.master and a.count>0 then
            r.cheer=true
            r.victory=say("AC_Misc.General_Com_killed",{})
        end
    end
    -- 37908. Every commander draws, but only the General frightens.
    if e.action=="move" or e.action=="defend" or e.action=="attack" then
        r.fear=api.draw(0,99)<=o.kills//10+20 and o.path==26
    end
    -- 37837 the King acts twice in each round.
    r.again=o.path==16 and o.master and e.ready and e.action~="none" and e.action~="defend"
end

-- 36760, 36833, 37664, 37828, 38077, 38235. Only the two summon
-- allowances span rounds. The other grants renew on each side.
local function regroup(e: api.BattleAction, r: api.BattleActionResult)
    local right = e.actor.side == 1
    local kept = if right then e.right else e.left
    local out = if right then r.right else r.left
    local o = e.options.officer
    local k = o.kills
    write(out[cells.shots], if o.path == 22 then k//50 + (if o.master then 2 else 1) else 0)
    write(out[cells.machineCalled], 0)
    write(out[cells.regenerated], 0)
    write(out[cells.extraTurn], 0)
    if e.battle.round == 0 then
        write(out[cells.summons], if o.path == 28 then k//10 + 3 else 0)
        write(out[cells.machines], if o.path == 15 then k//40 + 1 else 0)
    end
    if o.path == 12 and e.actor.count > 0 then r.support.reload = 1 end
    if e.battle.round > 0 and kept[cells.risen] == 0 and mastery(o, 8)
        and e.options.revivable and e.actor.health >= 4 then
        r.support.revive = e.actor.health // 4
        r.support.cue.message = say("AC_Misc.Undead_Com_revive", {})
        r.support.cue.sound = "Resurect.wav"
        write(out[cells.risen], 1)
    end
end

local function activate(e: api.BattleAction, r: api.BattleActionResult)
    if e.battle.quick or e.actor.count < 1 then return end
    local right = e.actor.side == 1
    local kept = if right then e.right else e.left
    local out = if right then r.right else r.left
    local o, h = e.options.officer, e.actor.health
    -- 35841. Lord Haart's regeneration grows every other commander level.
    if e.options.heals and kept[cells.regenerated] == 0 and e.actor.wound > 0 then
        local heal = if o.hero == 4 then h*(o.level//2+5)//100 + 20 else h*5//100 + 50
        r.support.heal = math.min(e.actor.wound, heal)
        local cue = r.support.cue
        cue.message = say("AC_Misc.Commander_Regeneration_Battle", {heal=heal})
        cue.effect, cue.delay, cue.sound = 39, 100, "Cure.wav"
        write(out[cells.regenerated], 1)
    end
    -- 37689. A blocked position does not use up a machine or a turn.
    if o.path == 15 and kept[cells.machines] > 0 and kept[cells.machineCalled] == 0 then
        local unit = ids.creature.ballista + api.draw(0, 2)
        local scale = if o.master then 100 + o.kills else 0
        if place(e.options.formation, r.support.arrival, unit, scale) then
            write(out[cells.machines], kept[cells.machines] - 1)
            write(out[cells.machineCalled], 1)
        end
    end
end

local function action(e: api.BattleAction, r: api.BattleActionResult)
    if not e.options.commander or e.battle.placement then return end
    if e.stage == "regroup" then regroup(e,r)
    elseif e.stage == "activate" then activate(e,r) end
end

local function prize(e: api.HitPrize,r: api.HitPrizeResult)
    if e.gold>0 then r.gold=say("AC_Misc.Gained Gold",{gold=e.gold}) end
    if e.experience>0 then r.experience=say("AC_Misc.Paladin",{Experience=e.experience}) end
end

return {hit=hit,after=after,start=start,over=over,action=action,prize=prize,critical=critical}
