--!strict
--@library
-- The rules of "advanced classes skills.erm" for the damage of a spell, in the
-- order of the script.
local api = require("./api")
local say = require("./text_ac_advanced_classes_skills").say
local relics = require("./ac_relics")
local damage = require("./ac_spell_damage")
local worn = require("./battle_damage").worn
local tags = require("./text").tags

local function at(row: {number},n: number): number
    return row[n] or 0
end

local function officer(unit: number): boolean
    return unit>=174 and unit<=191
end

-- 12120 ACM_Calc_Commander_Spell_damage: the damage and the cost of a
-- commander's spell.
local factor: {[number]: number} = {[15]=75,[16]=90,[17]=100,[18]=140,[19]=75,[20]=70,[21]=50,[22]=70,[23]=75,[24]=60,[25]=60,[26]=100}
local extra: {[number]: number} = {[15]=1,[16]=2,[17]=3,[18]=15,[19]=12,[20]=5,[21]=5,[22]=7,[23]=7,[24]=9,[25]=9,[26]=15}
local golem: {[number]: number} = {[32]=60,[33]=40,[116]=20,[117]=5}
local function protected(n: number,h: damage.SchoolLeader): number
    for _,item in {37,39,43} do if h.worn[item] then n-=50 end end
    return math.max(0,n)
end

type CommanderCaster = {read leader: damage.SchoolLeader, read officer: api.Officer, read mana: number}
local function commander(caster: CommanderCaster,share: number,id: number,unit: number,
    enemy: damage.SchoolLeader?,preview: boolean?): (number,number,number)
    local o=caster.officer
    local l,m=o.level,o.magic
    local step=if l>50 then 6 elseif l>45 then 5 elseif l>40 then 4 elseif l>30 then 3 elseif l>20 then 2 else 1
    local n=({20,20,30,60,100,200})[m+1]+step*l
    n=n*(100+10*caster.leader.career.skills[25])//100
    n=n*(share+o.traits[5]-100+l)//100
    n=n*(factor[id] or 0)//100
    -- 11734 wants two more points, but this number replaces them (11743, 12205).
    local cost=m+(extra[id] or 0)
    if caster.mana<cost then n//=2 end
    n=n*(golem[unit] or 100)//100
    if enemy then
        local skill=enemy.career.skills[26]
        n=n*(100-at({10,15,20,25,30},skill))//100
        n=protected(n,enemy)
        local chance=at({10,15,20,25,30},skill)
        for item,bonus in {[57]=10,[58]=15,[59]=20} do if enemy.worn[item] then chance+=bonus end end
        if not preview and api.draw(0,99)<chance then n=0 end
    end
    return n,cost,factor[id] or 0
end

local school = damage.school

local function bolt(id: number): boolean
    return id>=15 and id<=26 or id==57
end

local leader = damage.leader

-- Spell help uses the live spell's training, mana and enemy. No target is
-- assumed for the Commander's shortcut and previewing never rolls resistance.
local function preview(e: api.DamageContext, flags: number): (number,number,number)
    local side,m = e.battle.controller,e.school
    local own,foe = e.teams[side],e.teams[1-side]
    local actor = {leader=leader(own), officer=own.officer, mana=own.mana}
    local enemy = if foe.leader.hero >= 0 then leader(foe) else nil
    local share = damage.share(actor.leader,e.spell,m.power,if bit32.btest(flags,1) then m.upgrade else 0)
    return commander(actor,share,e.spell,e.impact.target.stack.unit,enemy,true)
end

-- 29978 the week of magic.
local function weekly(n: number, w: number, own: api.DamageTeam, id: number, live: api.BattleDamageResult?): number
    if w==36 then n+=own.mana end
    -- Every stack a spell hits gives back three points.
    if w==8 and live then live.school.mana=3 end
    local kind=school(id)
    if kind==4 and (w==3 or w==16) or kind==2 and (w==4 or w==18) or kind==1 and (w==2 or w==14) or
        kind==8 and (w==1 or w==12) then n=n*125//100 end
    if w==7 then n=n*75//100 elseif w==10 then n=n*110//100 elseif w==42 then n=n*120//100
    -- Dead in the original (never true, 29587): no week has this number.
    elseif w==43 then
        local ss,k=own.career.skills,100
        for i=14,17 do if ss[i]>0 then k+=5 end end
        n=n*k//100
    elseif w==45 then n=n*(100+own.leader.level)//100 end
    if id==15 then
        if w==9 then n*=2 elseif w==13 then n*=3 elseif w==15 then n*=5 end
    end
    if w==11 and id==18 then n=n*130//100 end
    if w==17 and id==17 or w==19 and id==16 or w==21 and id==21 then
        -- An estimate uses the mean multiplier without advancing the battle's rolls.
        n=n*(if live then api.draw(120,200) else 160)//100
    end
    return n
end

local function hit(e: api.DamageContext, amount: number, flags: number, live: api.BattleDamageResult?): number
    local side,id,m=e.battle.controller,e.spell,e.school
    local own,foe=e.teams[side],e.teams[1-side]
    local a,d=e.impact.source.stack,e.impact.target.stack
    local home=e.teams[d.side]
    local h,rival,o=leader(own),leader(foe),own.officer
    local guard=if home.leader.hero>=0 then (if d.side==side then h else rival) else nil
    local present,opposed=own.leader.hero>=0,foe.leader.hero>=0
    local cast=m.order=="hero" and id>=10
    local quick=e.battle.quick
    local notes=0
    local function note(text: string)
        if live then
            live.school.notes[notes]=text
            notes+=1
        end
    end
    local function show(picture: number, sound: string?)
        if live then
            live.cue.effect,live.cue.delay=picture,100
            if sound then live.cue.sound=sound end
        end
    end
    local function critical(): (number, number)
        return damage.critical({leader=h, other=rival, officer=o, week=m.week, battle=true,
            shocked=m.shocked, opposed=opposed})
    end
    if cast then
        if live and present and id<=26 then live.school.lesson=true end
        -- 5583
        if present and m.boosted then amount=amount*125//100 end
        -- 5652
        if opposed and not officer(d.unit) then
            local n=amount-at({10,15,20,25,30},rival.career.skills[26])*amount//100
            if n>0 then amount=n end
        end
        -- 8229
        if opposed and rival.career.path==2 then
            local n=amount*80//100
            if n>0 then amount=n end
        end
    end
    -- 8789. A multi-target opener carries its own spell identity throughout.
    if m.opening and present and h.career.path==3 then amount*=3 end
    local reduced=false
    if m.order=="cast" and officer(a.unit) and present then
        local actor={leader=h,officer=o,mana=own.mana}
        local trained=bit32.btest(flags,1)
        -- The Brute values a Magic Arrow against the aimed stack even
        -- when the current victim is a different stack.
        local aim=m.aim
        if live and (a.unit-174)%9==5 and m.gold<1000000 and aim.count>0 then
            local owner=if aim.side==side then h elseif opposed then rival else nil
            local arrow=damage.share(h,15,m.power,if trained then m.arrowUpgrade else 0)
            local n=commander(actor,arrow,15,aim.unit,owner,false)
            n=math.min(n,aim.count*aim.health-aim.wound)*o.traits[6]//100
            local total=math.min(1000000,m.gold+n)
            if n>0 and total>m.gold then
                live.school.gold=total-m.gold
                note(say("AC_Misc.Brute",{gold=total}))
            end
        end
        local share=damage.share(h,id,m.power,if trained then m.upgrade else 0)
        local n,cost=commander(actor,share,id,d.unit,guard,not live)
        reduced=true
        if d.side~=side and live then
            local chance,power=critical()
            if o.master and o.path==4 then chance+=15 end
            if o.master and o.path==14 then chance+=10 end
            if o.inherited==4 then chance+=15 end
            if api.draw(0,99)<chance then
                n=n*power//100
                show(82)
            end
        end
        amount=math.max(0,n)
        if live and not m.paid then live.school.cost=cost end
    end
    -- 12246 the damage for the hero's table, before the rules that follow.
    if live and cast and present and amount>0 then
        live.school.dealt=math.min(amount,e.impact.target.hp)
        if own.human and d.side~=side then
            local chance,power=critical()
            if api.draw(0,99)<chance then
                if id>=24 and id<=26 then power-=25 end
                amount=amount*power//100
                show(82)
            end
        end
    end
    -- 19210. A commander's protection can replace the whole damage value.
    if officer(d.unit) and guard then
        local g=home.officer.golem+at({10,15,20,30,40},home.officer.magic)+at({10,15,20,25,30},guard.career.skills[26])
        local n=e.base*(100-g)//100
        if n>0 then
            amount=n
            reduced=false
        end
    end
    if not reduced and guard and (id==11 or id==13 or bolt(id)) then
        amount=protected(amount,guard)
    end
    -- 21603 a Master's Land Mine cripples whoever moves, not whoever it hits.
    local fire=opposed and rival.career.skills[14]>=4
    local walks=(m.order=="move" or m.order=="attack") and not quick and a.unit>=0
    if live and id==11 and walks and fire then
        if a.speed>3 then
            local loss=if m.tier<=3 then api.draw(1,2) elseif m.tier==4 then api.draw(1,3) else api.draw(2,5)
            live.school.stride=math.max(3,a.speed-loss)-a.speed
            note(say("AC_Misc.Landmine Damage",{damage=-live.school.stride}))
        end
        -- 21652
        if m.mines>0 and api.draw(0,7)==0 then
            amount+=a.count*a.health*(foe.power//2+10)//100+1500
            live.school.mine=true
            show(9,"ExplosionMine.wav")
            note(say("AC_Misc.Landmine Damage 2",{}))
        end
    end
    -- 22094 a Master's Fire Wall burns hotter for a stack that comes again.
    if live and id==13 and walks and fire and amount>0 and a.side==d.side and a.slot==d.slot then
        local mark=live.school.influence
        if m.wall>0 and amount>10 then
            mark.spell,mark.turns,mark.rank=13,15,3
            amount*=if m.wall>5 then 4 else 2
            show(if m.wall>5 then 9 else 53, if m.wall>5 then "FIREBALL.wav" else "ExplosionMine.wav")
        elseif m.wall<=0 then
            mark.spell,mark.turns,mark.rank=13,5,3
        end
    end
    local ss=h.career.skills
    -- 22370
    if live and cast and id==15 and not quick and present and amount~=0 and math.max(ss[14],ss[15],ss[16],ss[17])>=4 then
        live.school.arrow=true
    end
    -- 22770 the traces of the Master spells
    if live and cast and own.human and present and not quick and not m.automatic and amount>0 then
        local r=live.school
        local mark=r.influence
        if id==21 or id==22 then r.burn=amount//(if ss[14]==5 then 2 else 3) end
        if (id==16 or id==20) and ss[16]>=4 then
            note(say("AC_Misc.Ice Spells",{}))
            r.speed=math.max(3,d.speed-(if ss[16]==5 then 2 else 1))-d.speed
        elseif (id==18 or id==23) and ss[17]>=4 then
            note(say("AC_Misc.Earth Spells",{}))
            r.defense=math.max(0,d.defense-(if ss[17]==5 then 4 else 2))-d.defense
        elseif (id==21 or id==22) and ss[14]>=4 then
            note(say("AC_Misc.Fire Spells",{}))
            -- 22853 stack zero loses a turn before the round's fire.
            mark.spell,mark.turns,mark.rank=21,if d.side==0 and d.slot==0 then 2 else 1,3
        elseif (id==17 or id==19 or id==57) and ss[15]>=4 then
            note(say("AC_Misc.Lightning Spells",{}))
            mark.spell,mark.turns,mark.rank=19,2,3
        end
    end
    if cast and present then amount=weekly(amount,m.week,own,id,live) end
    -- 32396 the enchantments of the war machines
    if cast and present and amount>0 and d.unit>=145 and d.unit<=148 and bolt(id) then
        if live and own.ward==3 and own.resisted<h.level and amount>d.health then
            live.school.gains=true
            note(tags(own.name.." Warmachine efficiency increased by {~r}+1%{~}"))
        end
        if guard and home.ward>=1 then amount//=2 end
    end
    return amount
end

-- 32435 the hexes next to the war machines, by side: Ammo Cart, Ballista and
-- First Aid Tent.
local beside: {[number]: {{number}}}={
    [0]={{1,19,35},{35,53,69},{137,155,171}},
    [1]={{14,15,31,48,49},{49,48,65,82,83},{151,150,167,184,185}},
}

-- 8294
local function piercing(h: damage.SchoolLeader): number
    local n=0
    if h.worn[141] then n+=5 end
    if h.worn[150] then n+=10 end
    if relics.count(h.worn,relics.sets.orbs)==4 then n+=5 end
    -- Also a Battlemage and a Druid.
    if bit32.btest(h.career.path,2) and h.career.level>=4 then n+=if h.career.level==5 then 25 else 15 end
    -- Dead in the original (never true, 8307): more as a reward of an Arena.
    return n
end

-- 38661 the line below the target of a spell, 38676 the right button on the
-- spell book.
local function castNote(e: api.SpellBook,r: api.SpellBookResult)
    local s,f=e.power,e.force
    local h=e.leader
    local chance,power=damage.critical({leader=h, other=h, officer=e.officer, week=e.week, battle=false, shocked=false, opposed=false})
    local values: {[string]: string | number}={Crit1=chance, Crit2=power, pierce=piercing(h),
        MR=if e.ward>=0 then e.ward else "<unknown>"}
    if e.view=="target" then
        values.Z1=e.hint
        r.pages[0]=say("AC_Misc.Spell_Description_Battle_Log",values)
        return
    end
    local function flag(on: boolean): number return if on then 1 else 0 end
    -- A successful elemental roll has already reopened the regular cast.
    values.casts=flag(f.grand)+f.week+flag(f.tomes)+flag(f.master)+f.expert+flag(f.special)
    values.rcast=say("AC_Misc.Spell_Book_Description_"..(if e.spent then "Disabled" else "Active"))
    values.chan=flag(h.career.path==2 and h.career.level==5 and s.mana>=s.maximum*95//100)
    values.ArPro=if s.foresight.spell>0 then e.prophecy else say("AC_Misc.Spell_Book_Description_None")
    values.damage=s.foresight.power
    values.name=e.name
    local summary=say("AC_Misc.Spell_Book_Description",values)
    if e.ward<0 then
        local unknown=api.translated("AC_Misc.NoHostileCast") or "No hostile cast yet"
        summary=string.gsub(summary,"<unknown>%%?",function() return unknown end)
    end
    r.pages[0]=tags(summary)
end

-- The resistance calculation also runs for hypothetical targets.
-- The supplied caster can differ from the hero currently taking a turn.
local function guard(e: api.BattleEstimate, r: api.BattleEstimateResult)
    local hit,check=e.hit,e.resistance
    local d,id=hit.impact.target.stack,hit.spell
    if d.side<0 then return end
    local home,other=hit.teams[d.side],hit.teams[1-d.side]
    local present=home.leader.hero>=0
    local own=present and hit.caster.hero==home.leader.hero
    local n=r.chance
    -- 8255, 8294
    if not check.friendly and hit.caster.hero>=0 and hit.caster.hero==other.leader.hero and
        (d.unit<145 or d.unit>149) and (id~=61 or check.shooter) then
        local pierce=piercing(leader(other))
        if pierce>0 then n=math.clamp(n-pierce,0,100) end
    end
    if present and not own then
        -- 8922
        if hit.battle.round==0 and home.career.path==5 then n+=50 end
        -- 19227
        if officer(d.unit) then n=math.min(100,n+home.officer.dwarf) end
        -- 19590
        local gear=worn(home.leader)
        for item,bonus in {[57]=5,[58]=5,[59]=5,[64]=10} do if gear[item] then n+=bonus end end
        -- 24985
        if home.career.skills[16]>=4 and check.antiMagic then n=math.min(100,n+15) end
    end
    -- 32380
    if present and d.unit>=145 and d.unit<=148 and bolt(id) and home.ward>=2 then n=100 end
    -- 32435. A stack between two machines counts both.
    if present and not own and home.aura>0 then
        for i,hexes in beside[d.side] do
            if check.posts[i-1] and table.find(hexes,d.hex) then n+=5+5*home.aura end
        end
    end
    r.chance=math.clamp(n,0,100)
end

return {hit=hit, preview=preview, castNote=castNote, piercing=piercing, guard=guard, commander=commander}
