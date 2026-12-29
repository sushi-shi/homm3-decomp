--!strict
--@library
local api = require("./api")
local memory = require("./ac_battle_memory")
local inventory = require("./inventory")
local upgrades = require("./ac_workshop_data")
local relics = require("./ac_relics")
local crew = require("./ac_officers")
local say = require("./text_ac_advanced_classes_skills").say
local tags = require("./text").tags
type Levels = {read [number]: number}

local function at(row: {number}, n: number): number
    return row[n] or 0
end

local function machine(unit: number): boolean
    return unit>=145 and unit<=148
end

-- 18825 and 38823. The cards and the battle share the final shot count.
local function shots(h: api.Adventurer,plan: api.Engineering): (number, number)
    local ss,id=h.career.skills,h.hero
    local rate=100+5*ss[10]+plan.maintained+plan.resisted+relics.efficiency(h)
    for i=0,23 do
        local n=plan.levels[i]
        if n>0 then rate+=upgrades[i][n].efficiency end
    end
    if plan.levels[9]==3 then rate+=5*(ss[10]+ss[20]+ss[27]) end
    for _,item in {45,42,61,65} do if h.worn[item] then rate+=10 end end
    -- Advanced already fires twice. Master and Grandmaster each add a shot.
    local count=({[0]=1,1,2,2,3,4})[ss[20]]+plan.levels[1]
    if h.worn[142] then
        rate+=15
        count+=1
    end
    if id==6 or id==97 or id==54 then count+=1+math.clamp(h.level//20,0,5) end
    if id~=81 then return count,math.clamp(rate-5*count,1,2000) end
    rate+=14+h.level
    local function extra(n: number): number
        return if n>=395 then 3 elseif n>=295 then 2 elseif n>=195 then 1 else 0
    end
    -- Charge each shot once (18915), then use the remaining efficiency
    -- for Arlach's additional shots (6103).
    rate-=5*(count+extra(rate-5*count))
    return count+extra(rate),math.clamp(rate,1,2000)
end

local function trained(ss: Levels, needs: {{number}}): boolean
    for _,need in needs do
        if ss[need[1]]<need[2] then return false end
    end
    return true
end

local function describe(id: number, level: number): string
    return say("AC_Warmachine.upgrades."..id..".levels."..level..".description",
        {upgradeName=say("AC_Warmachine.upgrades."..id..".name")})
end

-- What a level brings.
local function lesson(e: api.HeroLevel,r: api.EquipmentLesson)
    local h,levels=e.leader,e.plan.levels
    if e.human then
        -- 19713 and 19773. The last piece raises the chance from 20% to 50%.
        local pieces=relics.count(h.worn,relics.sets.honor)
        if pieces<2 then return end
        if api.draw(0,99)<(if pieces==4 then 50 else 20) then
            local id=api.draw(0,23)
            local old=levels[id]
            local second=api.draw(0,1)==1
            if old==0 or (old==1 and second) then
                r.upgrade.index,r.upgrade.expected,r.upgrade.rank=id,old,old+1
                r.note=say("AC_Warmachine.Champions_Honor_Set_WM").."\n\n\n  "..describe(id,old+1)
            end
        end
        if api.draw(0,99)<(if pieces>=3 then 25 else 0) then
            r.primary=api.draw(1,4)
            r.praise=say("AC_Warmachine.Champions_Honor_Set_Skill")
        end
        return
    end
    -- 31406: The computer tries enchantments first in the random table.
    if e.level<=5 or e.level>50 then return end
    for _=1,e.level do
        local id=(api.draw(0,23)+12)%24
        if levels[id]==0 and trained(h.career.skills,upgrades[id][1].skills) then
            r.upgrade.index,r.upgrade.rank=id,1
            return
        end
    end
end

-- 16669 ACM_After_Combat_SP_reg: the points in the text and the spell points
-- of the hero after the battle.
local function recovery(h: api.Adventurer,plan: api.Engineering,mana: number,maximum: number): (number, number)
    local v=plan.levels
    local cart,helm=h.worn[5],h.worn[19]
    if not cart and not helm then return 0,mana end
    -- AC 16687 counts two spell points for the Cart. Apply the whole
    -- recovery once, so an exact refill and a partial refill agree.
    local _,efficiency=shots(h,plan)
    local gain=(if cart then 2 else 0)+(if helm then 5 else 0)+at({5,10,30},v[16])
    if v[3]==3 then gain+=20 end
    gain+=efficiency//20-5
    local limit=if v[16]==3 then math.max(maximum,999) else maximum
    local now=math.max(mana,math.min(limit,mana+gain))
    return now-mana,now
end

-- 6721 the hit points a First Aid Tent heals. "rank" 0 only counts in texts.
local function healing(h: api.Adventurer,plan: api.Engineering,o: api.Officer?): number
    local rank=h.career.skills[27]
    local n=({[0]=20,30,50,75,150,250})[rank]
    if rank>0 then n+=h.level*(if h.level<25 then 8 else 12) end
    if h.specialty==27 then n=n*(110+h.level)//100 end
    if o and crew.passive(o,1) then n+=o.level*5*o.traits[6]//100 end
    n=n*({[0]=100,125,150,150})[plan.levels[6]]//100
    local _,efficiency=shots(h,plan)
    return n*efficiency//100
end

-- 32767 and 32779 the right button on a machine.
local cards={[0]="Bal","Cart","Tent","All"}
local function card(e: api.GearDetails, m: number, about: string, field: api.StackDescription?): string
    local h=e.leader
    local count,efficiency=shots(h,e.plan)
    local line
    if field then
        -- 38749 on the battlefield.
        local n=if m==2 then healing(h,e.plan,if field.commanded then field.officer else nil) else 0
        local low=n//2
        line=tags(say("AC_Misc.ACM_"..({[0]="Ballista","AmmoCart","Aid_Tent","Catapult"})[m].."_Battle_Desc",
            {effi=efficiency, shots=count, low=if low==0 then 20 else low, high=if n==0 then 40 else n, capa=field.capacity})).." "
    elseif m==0 then line="Number of ballista shots in combat: {"..count.."}"
    elseif m==1 then line="Regenerates spell points after combat: {"..recovery(h,e.plan,e.mana,e.maximum).."}"
    elseif m==2 then line="Amount of HP healed during the last battle: {"..e.healed.."}"
    else line="Warmachine efficiency: {"..efficiency.."%}" end
    -- 32790: the full description indents the number and every upgrade.
    local indent=if field then "" else "  "
    local lines=if field then {line} else {about,"",indent..line,""}
    for i=0,5 do
        local n=e.plan.levels[3*m+i%3+12*(i//3)]
        local text=say("AC_Warmachine."..cards[m]..(if i<3 then "_Upg_" else "_Ench_")..(i%3+1),
            {level=({[0]="","","II","III"})[n]})
        table.insert(lines,indent..tags("{~"..(if n==0 then "Grey" elseif n==3 then "Orange" else "Gold").."}"..text.."{~}"))
    end
    return table.concat(lines,"\n")
end

local function inspect(e: api.HeroCommand,r: api.HeroCommandResult)
    local m=e.slot-13
    if e.phase~="start" or not e.right or e.artifact.packed or not e.artifact.gear.present
        or m<0 or m>3 or inventory.selected(e)~=(if m==3 then 3 else 4+m) then return end
    r.action,r.prompt="notice",card(e.artifact.gear,m,e.description,nil)
end

local function describeStack(e: api.StackDescription,r: api.StackDescriptionResult)
    local unit=e.stack.unit
    if e.commander then
        crew.note(e,r)
    elseif e.gear.present and machine(unit) then
        local m=({3,0,2,1})[unit-144]
        r.text=card(e.gear,m,"",e)
    end
end

-- The field follows ordinary deployment. Either human participant enables
-- both effects, including a defending garrison or a quick battle (BF&1000).
local function field(e: api.BattleDeploy,r: api.BattleDeployResult)
    -- 32212. NextArmy opens a real battlefield even in quick combat.
    -- A simulation has no such snapshot. Each retry starts with empty cells.
    if e.stage=="opened" then
        for side=0,1 do
            local leader=e.leaders[side]
            local cells=if side==0 then r.left else r.right
            local mask=0
            if leader.id>=0 and leader.plan.levels[10]>0 then
                for i=0,2 do
                    if leader.worn[4+i] then mask+=bit32.lshift(1,i) end
                end
            end
            cells[memory.machineHero].write,cells[memory.machineHero].value=true,leader.id+1
            cells[memory.equipment].write,cells[memory.equipment].value=true,mask
        end
        return
    end
    if e.stage~="field" or not (e.human[0] or e.human[1]) then return end
    -- 31554 Artificial Glory applies only to Ballistas already on the field.
    for side=0,1 do
        local leader=e.leaders[side]
        if leader.id>=0 and leader.plan.levels[0]>=1 then
            for i=21*side,21*side+10 do
                if e.stacks[i].unit==146 then r.stacks[i].morale=true end
            end
        end
    end

    -- 32258 Versatility. Claim the first free slot and reserve only the
    -- cells the machine occupies. A second empty cell can also be required.
    local reserved: {[number]: boolean}={}
    local function blocked(hex: number): boolean
        return e.blocked[hex] or reserved[hex]==true
    end
    local function join(side: number,index: number,hex: number,extra: number)
        if not e.leaders[side].worn[4+index] or blocked(hex) or (extra>0 and blocked(extra)) then return end
        local unit=({[0]=146,148,147})[index]
        local wide=e.wide[unit-146]
        local front=hex+(if side==0 then 1 else -1)
        if wide and blocked(front) then return end
        for i=21*side,21*side+19 do
            local change=r.stacks[i]
            if e.vacant[i] and change.unit==0 then
                change.unit,change.hex,change.extra=unit,hex,extra
                reserved[hex]=true
                if wide then reserved[front]=true end
                return
            end
        end
    end
    local attacker,defender=e.leaders[0],e.leaders[1]
    local level=if attacker.id>=0 then attacker.plan.levels[11] else 0
    if level>=1 then
        join(0,0,51,52)
        join(0,1,18,0)
        join(0,2,153,0)
    end
    if level==3 and e.surrounded then
        join(0,0,119,120)
        join(0,1,168,0)
        join(0,2,32,33)
    end
    if defender.id>=0 and defender.plan.levels[11]>=1 then
        join(1,0,67,66)
        join(1,1,32,0)
        join(1,2,169,0)
    end
    -- Tier II strengthens the raiding party, including new machines.
    if e.surrounded and level>=2 then
        for i=0,20 do
            local change=r.stacks[i]
            if machine(if change.unit>0 then change.unit else e.stacks[i].unit) then
                change.health,change.attack,change.defense=400,10,10
            end
        end
    end
end

-- 6623. With whole survivors the tent would otherwise lose its turn.
local function activate(e: api.BattleAction,r: api.OrderChange)
    local side=e.actor.side
    if e.battle.quick or e.actor.unit~=147 or side<0 then return end
    if (if side==0 then e.attacker else e.defender)<0 then return end
    for i=0,20 do
        local ally=e.allies[i]
        r.wound[i]=ally.generation>0 and not ally.temporary and ally.count>0
            and ally.wound==0 and ally.count~=ally.initial
    end
end

local spell = require("./ids").spell
local harms = {spell.curse,spell.weakness,spell.sorrow,spell.misfortune,spell.slow,
    spell.berserk,spell.hypnotize,spell.forgetfulness,spell.blind,70,71,72,73,74,75}

local function modifiers(e: api.BattleAction,out: api.BattleActionResult)
    local a,r=e.actor,out.change
    if a.side<0 or e.battle.controller<0 then return end
    local v=e.army.plan.levels
    local tent=a.unit==147 and e.order=="cure"
    if tent and e.target.count>0 then
        -- 6651. Herbalism helps immediately. Follow the actual pair of
        -- stacks until the next turn for the larger First Aid treatment.
        r.follow=e.army.leader.career.skills[27]>0
        if v[18]>=1 then
            for _,id in harms do r.dispel[id]=true end
        end
        if v[18]==2 then r.attack,r.defense=3,3
        elseif v[18]==3 then r.attack,r.defense,r.speed,r.health=5,5,1,2 end
    end
    -- Artificial Glory draws for every human battle order, even a move
    -- during placement. Only a single shooting Ballista can use it.
    if e.human then
        r.morale=api.draw(0,99)<(if v[0]>=1 then at({10,20,20},v[0]) else 0)
            and e.order=="shoot" and a.unit==146 and a.count==1
    end
    if e.battle.placement then return end
    local reasons=0
    if not e.spent[0] and e.battle.round<=0 and v[0]==3 and (a.unit==146 or tent) then
        reasons+=1
    end
    if not e.spent[1] and v[6]==3 and tent then reasons+=2 end
    local old=if a.side==0 then e.left else e.right
    if reasons==0 and old[memory.orderActor]==0 then return end
    local edits=if a.side==0 then out.left else out.right
    edits[memory.orderActor].write,edits[memory.orderActor].value=true,if reasons>0 then a.generation else 0
    edits[memory.extraOrders].write,edits[memory.extraOrders].value=true,reasons
end

-- 31609 and 31653. Both reasons are spent on the same extra order.
local function acted(e: api.BattleAction,out: api.BattleActionResult)
    local a,r=e.actor,out.change
    if a.side<0 then return end
    local old=if a.side==0 then e.left else e.right
    if old[memory.orderActor]==0 then return end
    local edits=if a.side==0 then out.left else out.right
    edits[memory.orderActor].write,edits[memory.orderActor].value=true,0
    edits[memory.extraOrders].write,edits[memory.extraOrders].value=true,0
    if e.battle.placement or a.count==0 or a.generation~=old[memory.orderActor] then return end
    for i=0,1 do
        r.again[i]=not e.spent[i] and bit32.btest(old[memory.extraOrders],bit32.lshift(1,i))
    end
    if r.again[1] then r.note="{Improved Tent ultimate upgrade allows the tent to act a second time.}" end
end

local cripple={{50,25,10},{75,30,15},{100,35,20}}
local losses={{20,1},{50,2},{75,3},{100,4},{200,5},{400,10},{600,15},{1000,25},{100000,100},{1000000,1000}}
-- Creatures that no fire arrow burns.
local cold: {[number]: boolean}={}
for _,unit in {33,52,53,82,83,114,116,117,121,125,129,130,131,155,158,164,195} do cold[unit]=true end

local damage = require("./ac_spell_damage")

local function volley(e: api.BattleDamage, r: api.BattleDamageResult, side: number)
    local hit,extra=e.hit,r.secondary
    local own,foe=hit.teams[side],hit.teams[1-side]
    if own.leader.hero<0 then return end
    local v=hit.physical.plans[side].levels
    -- 31678: the first ultimate shot of each round uses Inferno.
    local n=v[12]
    if n>0 then
        local old=if side==0 then e.left else e.right
        local edits=if side==0 then r.left else r.right
        local inferno=n==3 and old[memory.firedVolley]==0
        extra.effect=if inferno then 9 else 53
        extra.nearby=r.damage//at({5,3,2},n)
        extra.radius=if inferno then 2 else 1
        edits[memory.firedVolley].write,edits[memory.firedVolley].value=true,1
    end
    -- 31787: all Magic Arrows roll. Ultimate uses the hero's spell
    -- critical chance, including Electric Shock on the struck stack.
    n=v[13]
    if n>0 then
        r.damage+=at({20,30,50},n)+own.power*at({5,10,15},n)
        local roll=api.draw(0,99)
        if n==3 then
            local chance,power=damage.critical({leader=damage.leader(own),other=damage.leader(foe),
                officer=own.officer,week=hit.school.week,battle=true,opposed=foe.leader.hero>=0,
                shocked=hit.physical.target.turns[spell.chainLightning]>0})
            if roll<chance then
                r.damage=r.damage*math.max(0,power)//100
                extra.flash=82
            end
        end
        r.damage=math.clamp(r.damage,0,2147483647)
    end
    -- 31829: the Ballista casts a fixed-strength spell on the target.
    n=v[14]
    if n>0 and api.draw(0,99)<at({15,20,50},n) then
        local index=api.draw(0,6)//2
        extra.spell=15+index
        extra.power=math.max(1,own.power//at({4,2,1},n))*at({20,30,50,80},index+1)
    end
end

-- 31945: a floor stops further loss without raising a lower stat.
local function weaken(e: api.BattleDamage,r: api.BattleDamageResult,owner: number)
    local hit,change=e.hit,r.physical
    local n=hit.physical.plans[owner].levels[2]
    if n==0 or hit.teams[owner].leader.hero<0 then return end
    local hits=bit32.rshift(bit32.band(e.targetMark,memory.cripplingMask),memory.cripplingShift)
    local chance=cripple[n][math.min(3,1+hits)]
    if chance~=100 and api.draw(0,99)>=chance then return end
    local t=hit.impact.target.stack
    change.attack=-math.clamp(t.attack-1,0,4)
    change.defense=-math.clamp(t.defense-1,0,4)
    change.speed=-math.clamp(t.speed-3,0,1)
    if n==3 then
        local loss=1
        for _,band in losses do
            if t.health<=band[1] then
                loss=band[2]
                break
            end
        end
        r.secondary.health=-math.clamp(t.health-3,0,loss)
    end
    -- Retain the two independent Shield flags and the signed high bits.
    if hits<3 then
        r.targetMark.write=true
        r.targetMark.value=e.targetMark+bit32.lshift(1,memory.cripplingShift)
    end
    change.shown[0],r.cue.sound=14,"DWRFDFND.wav"
end

local function blow(e: api.BattleDamage, r: api.BattleDamageResult)
    local hit=e.hit
    local actor,victim=hit.impact.source,hit.impact.target
    local a,t,owner=actor.stack,victim.stack,hit.battle.controller
    if a.side<0 or t.side<0 or owner<0 then return end
    local side=hit.teams[a.side]
    local shot=hit.impact.ranged and not hit.physical.opening and hit.battle.order==7
    local kind=hit.impact.kind
    if shot and kind=="shot" and a.unit==146 then
        volley(e,r,a.side)
        weaken(e,r,owner)
    end
    -- 32038: the Orb adds five percentage points to the fire damage.
    local arrows=hit.physical.plans[a.side].levels[17]
    local protection=hit.physical.target
    if shot and (kind=="shot" or kind=="fireball") and side.leader.hero>=0 and arrows>0 and not cold[t.unit]
        and not (protection.turns[31]>0 and protection.rank[31]==3) then
        local worn=damage.leader(side).worn
        if worn[5] then
            local percent=at({10,15,30},arrows)+(if worn[81] then 5 else 0)
            r.physical.burn=r.damage*percent//100
            if r.physical.burn>0 then
                -- Slot zero counts down its effects before the first tick.
                local fire=r.physical.casts[0]
                fire.spell,fire.rank=spell.fireball,3
                fire.turns=if t.side==0 and t.slot==0 then 2 else 1
            end
        end
    end
    -- 32113: tiers I and II protect the Cart. Ultimate protects all four
    -- machines. A trap fires only when the last machine is destroyed.
    local n=hit.physical.plans[t.side].levels[15]
    local trapped=n>0 and (t.unit==148 or (n==3 and machine(t.unit)))
    if trapped and hit.teams[t.side].leader.hero>=0 and hit.physical.human and not hit.impact.ranged
        and (kind=="melee" or kind=="around") and victim.hp>0 and r.damage>=victim.hp then
        local rank=if side.leader.hero>=0 then side.career.skills[26] else 0
        local extra=r.secondary
        extra.recoil=math.min(2147483647,(a.count*a.health//4+at({2000,2500,3500},n))*(100-5*rank)//100)
        extra.cue.message=say("AC_Warmachine.Ammo_Cart_Booby_Trap",{cart=victim.name})
        extra.cue.sound,extra.cue.effect,extra.cue.delay="ExplosionMine.wav",9,100
    end
end

local revived={{6,5,4,3,2,1,1},{10,7,6,5,3,2,2},{20,10,10,8,5,4,3}}
-- 6682 and 6721: treatment first closes the top creature's wound.
local function treat(b: api.BattleAction,r: api.OrderRecovery)
    if b.battle.quick or b.previous.unit~=147 or not b.army.present then return end
    local e,t=b.army,b.target
    local h,v=e.leader,e.plan.levels
    r.improve=-1
    r.initial,r.count,r.wound,r.capacity=t.initial,t.count,t.wound,math.max(0,e.capacity)
    local rank=h.career.skills[27]
    if rank==0 or e.capacity<=0 then return end
    local n=healing(h,e.plan,if e.commanded then e.officer else nil)
    local count,initial,hp=t.count,t.initial,t.health
    if count>initial or initial==0 or hp<=0 or (count==initial and t.wound==0) then return end
    n//=2
    n+=api.draw(0,n)
    local left=e.capacity-n
    -- Divide only the excess to avoid rounding large stacks. A whole
    -- multiple of HP leaves zero wounds and no extra creature.
    local excess=n-t.wound
    local raised=math.min(initial-count,math.max(0,math.ceil(excess/hp)))
    r.count,r.wound,r.healed=count+raised,math.max(0,raised*hp-excess),n
    r.note=say("AC_Misc.Battle Heal",{Heal=n, Res=raised})
    -- 7044: permanent Treatment uses Attack, Defense, HP, damage, speed.
    local coin=api.draw(0,1)
    if v[8]==3 and coin==1 and left>0 then
        local kind=api.draw(0,6)
        r.improve=({[0]=0,0,1,1,2,3,4})[kind]
        r.learned=say("AC_Warmachine.Treatment_HealUpgr"..({[0]="Att","Def","HP","Dmg","Speed"})[r.improve])
    end
    left=math.max(0,left)
    local over=v[19]
    if over>0 and count<initial and not e.marked and (t.unit<174 or t.unit>191) then
        local extra=math.min(2147483647-initial,at(revived[over],e.tier+1))
        local chance=at({80,75,70,65,63,58,35},e.tier+1)+at({0,10,25},over)
        if chance>api.draw(0,99) and left>0 and extra>0 then
            r.count+=extra
            r.initial=initial+extra
            left=math.max(0,left-(extra*hp+100))
            r.extra=say("AC_Warmachine.Tent_Overheal",{num=extra})
        end
    end
    r.capacity=left
    if left<=0 then r.empty=say("AC_Warmachine.Tent_Depleted",{hero=e.name, tent=e.tent}) end
end

local function action(e: api.BattleAction,r: api.BattleActionResult)
    if e.stage=="round" and not e.battle.placement then
        for side=0,1 do
            local old=if side==0 then e.left else e.right
            if old[memory.firedVolley]~=0 then
                local edits=if side==0 then r.left else r.right
                edits[memory.firedVolley].write,edits[memory.firedVolley].value=true,0
            end
        end
    elseif e.stage=="activate" then activate(e,r.change)
    elseif e.stage=="modifiers" then modifiers(e,r)
    elseif e.stage=="acted" then acted(e,r)
    elseif e.stage=="selected" then treat(e,r.recovery) end
end

-- After the battle.
local function prize(e: api.BattleRecipient,r: api.FieldAward)
    local n=e.plan.levels[8]
    if n>0 and e.leader.worn[6] and e.healed>0 then
        r.kind,r.item,r.credit,r.show="resource",6,"treatment","coins"
        r.amount=math.min(2147483647,e.healed*at({1,3,5},n))
        r.text=say("AC_Misc.Treatment_Text")
    end
end

-- 32234. A defeated hero still owns their equipment. Movement and service
-- follow only the machines the same hero actually lost in this attempt.
local function repair(b: api.BattleReward,out: api.BattleRewardResult)
    local e,r=b.recipient,out.field
    local kept=if e.side==0 then b.left else b.right
    local cells=if e.side==0 then out.left else out.right
    if kept[memory.machineHero]==0 then return end
    cells[memory.machineHero].write,cells[memory.machineHero].value=true,0
    cells[memory.equipment].write,cells[memory.equipment].value=true,0
    local n=e.plan.levels[10]
    if e.id<0 or kept[memory.machineHero]~=e.id+1 or n==0 then return end
    for i=0,2 do
        local bit=bit32.lshift(1,i)
        if bit32.btest(kept[memory.equipment],bit) and e.vacant[i] and not e.leader.worn[4+i] then
            r.kind="restore"
            r.restore+=bit
            r.service+=1
            if n==1 and b.human then r.time+=300 end
        end
    end
    r.time=math.min(r.time,e.movement)
    r.service=math.min(r.service,1000-e.plan.maintained)
end

-- 3869 pick_a_monster: it draws until the creature may be found.
local function stray(allowed: {read [number]: boolean}): number
    for _=1,10000 do
        local unit=api.draw(0,196)
        if allowed[unit] then return unit end
    end
    return -1
end

-- The growth roll belongs to the original species before the day limits
-- substitute a less powerful recruit.
local function recruit(e: api.BattleRecipient,r: api.FieldAward)
    local grade,h=e.plan.levels[4],e.leader
    local unit=stray(e.strays)
    local own=api.draw(0,2)
    if grade==2 and own==1 then own=api.draw(0,2) end
    if grade==3 then own=2 end
    if own==2 then
        unit=h.profession//2*14+api.draw(0,13)
        if unit==122 or unit==124 then unit=127 end
        for _=1,2 do
            local troop=e.troops[api.draw(0,6)]
            if troop.unit>=0 and troop.count>0 then
                unit=troop.unit
                break
            end
        end
    end
    local kin=api.draw(0,2)
    if h.hero==48 and kin~=0 then unit=45+kin end
    local swamp=api.draw(84,97)
    if h.hero==109 and kin~=0 then unit=swamp end
    local extra=api.draw(0,2)
    if unit<0 then return end
    local tier=e.tier[unit]
    r.kind,r.amount="creature",e.growth[unit]+extra
    if e.day<22 and unit>=132 and unit<=135 then unit=138 end
    if tier==6 and e.day<16 then unit=137 end
    if tier==5 and e.day<8 then unit=138 end
    r.item=unit
end

-- 3811. Unknown, enabled spells in spellbook order. Ultimate rolls twice,
-- replacing the first result even if the second pool is empty.
local function unknown(e: api.BattleRecipient,low: number,high: number): number
    local pool: {number}={}
    for i=0,69 do
        if e.spells[i]>=low and e.spells[i]<=high then table.insert(pool,i) end
    end
    return if #pool>0 then pool[api.draw(0,#pool-1)+1] else -1
end

-- 32545 and 32567. An extra request only loads a catalog for the chosen
-- kind. Reserve the ordinary artifact before drawing for a better class.
local function goblins(b: api.BattleReward,out: api.BattleRewardResult)
    local e,r=b.recipient,out.field
    local grade,h=e.plan.levels[4],e.leader
    if grade==0 or not h.human then return end
    local name=""
    if b.request=="creatures" then
        name="Creature"
        recruit(e,r)
    elseif b.request=="spells" then
        local id=unknown(e,1,4)
        if grade==3 then id=unknown(e,3,5) end
        if id<0 or e.spells[id]>2+e.wisdom then return end
        r.kind,r.item,name="spell",id,"Spell"
    elseif b.request=="artifact" then
        local n=api.draw(0,5)
        r.kind,name="artifact","Artifact"
        if grade==2 and n==3 or grade>=2 and n==4 then r.quality=8
        elseif grade>=2 and n==5 then r.quality=16 end
    else
        if api.draw(0,99)>=at({15,20,35},grade) then return end
        local pick=api.draw(0,if grade==1 then 15 else 16)
        local late=e.day>170
        if pick<=3 then
            r.kind,r.item,r.credit,name="resource",6,"loot","Gold"
            r.amount=api.draw(1,h.level+1)*300+200
            r.amount+=api.draw(0,5000)+(if late then 2000 else 0)+at({0,2000,5000},grade)
        elseif pick<=7 then
            r.kind,name="resource","Res"
            r.item=api.draw(0,5)
            local n=api.draw(1,13)+(if late then 2 else 0)+at({0,2,5},grade)
            r.amount=if r.item==0 or r.item==2 then n*3//2 else n
        elseif pick<=10 then
            out.next="creatures"
            return
        elseif pick<=13 then
            r.kind,name="experience","Exp"
            local n=h.level*150+api.draw(0,1000)
            n+=(if late then api.draw(0,2000) else 0)+at({0,10000,20000},grade)
            for _,level in {15,20,40,50} do if h.level>level then n*=2 end end
            r.amount=n
        elseif pick==14 then
            out.next="artifact"
            r.quality=if api.draw(0,2)==2 then 4 else 2
            return
        elseif pick==15 then
            if h.worn[0] then out.next="spells" end
            return
        else
            r.kind,name="primary","Skill"
            r.item,r.amount=api.draw(0,3),1
        end
    end
    r.show="find"
    r.hint=say("AC_Warmachine.Goblin_Support_"..name.."_0")
    r.text=say("AC_Warmachine.Goblin_Support_"..name.."_1")
end

return {stray=stray,shots=shots,healing=healing,recovery=recovery,trained=trained,describe=describe,lesson=lesson,
    inspect=inspect,describeStack=describeStack,field=field,action=action,blow=blow,prize=prize,repair=repair,goblins=goblins}
