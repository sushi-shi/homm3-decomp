--!strict
--@library
local api = require("./api")
local ranks = require("./ac_rates").value
local object = require("./ids").object
local workshop = require("./ac_workshop")
local say = require("./text_ac_advanced_classes_skills").say

local function enter(e: api.AdventureEnter, r: api.AdventureEnterResult)
    if not e.classes then return end
    local site = e.visit
    if site.human and site.object == object.obelisk then
        r.task = "clue"
    elseif site.object == object.treasureChest and site.subtype == 7 then
        r.task = "opal"
    end
end

local function visit(e: api.AdventureEnd, r: api.AdventureEndResult)
    if not e.arrived or not e.classes then return end
    local site = e.visit.object
    -- The Market of Time can remove a skill from a computer hero too.
    if e.market or e.visit.human and (site == object.pandorasBox or site == object.event
        or site == object.scholar or site == object.seersHut or site == object.university
        or site == object.witchHut or site == object.town and e.town == 8) then
        r.task = "review"
    end
    local rank = e.learning
    if rank < 1 or e.progress.previousFlags == e.progress.flags then return end
    local chance = ({25,28,33,35,40})[rank] + (if e.specialty == 21 then 15 else 0)
    if api.draw(0,100) >= chance then return end
    -- AC_Function_132 first draws one of all four. An Arena or School
    -- makes an independent draw even when the player chose a different stat.
    local stat = api.draw(0,3)
    if site == object.arena or site == object.schoolOfWar then stat = api.draw(0,1)
    elseif site == object.schoolOfMagic then stat = 2 + api.draw(0,1)
    elseif site == object.marlettoTower then stat = 1
    elseif site == object.gardenOfRevelation then stat = 3
    elseif site == object.mercenaryCamp then stat = 0
    elseif site == object.starAxis then stat = 2
    elseif site ~= object.libraryOfEnlightenment then return end
    if e.room[stat] < 1 then return end
    r.change.primary[stat] = 1
    r.picture.kind, r.picture.id = 31 + stat, 1
    r.text = say("AC_Misc.Learning 3",{HeroName=e.name})
end

-- A second ring neither adds to nor breaks the Vestments of Authority.
local function vestments(h: api.Adventurer): boolean
    return h.worn[66] and h.worn[67] and h.worn[68]
end

local growth={
    {6,4,3,2,1,0,0},
    {9,5,4,3,2,1,0},
    {14,6,5,4,3,2,1},
    {20,10,6,5,4,3,1},
    {25,15,10,8,6,4,2},
}
-- Hero_Nobility_Loop for a human and the HM trigger for a computer player, whose
-- heroes get nothing for their specialty and artifacts. Town_Plunder at last.
local function noble(e: api.Nobility,r: api.NobilityResult)
    local h=e.leader
    local career=h.career
    local rates
    if e.occasion=="conquest" then
        if career.path~=4 or career.level<4 then return end
        local grand=career.level==5
        rates=if grand then {80,40,35,30,25,15,4} else {40,30,25,20,15,10,2}
        r.gold=if grand then 15000 else 8000
        r.text=say("AC_Misc.Town_Plunder",{gold=r.gold})
    else
        rates=growth[career.skills[5]]
        if not rates then return end
        if e.occasion=="guest" then r.text=say("AC_Misc.Nobility Town",{["Z-1"]=e.name}) end
    end
    local human=e.occasion=="guest"
    for i=0,6 do
        if e.units[i]<0 then continue end
        local n=rates[i+1]
        if human then
            if h.specialty==5 then n=n*(100+3*h.level)//100 end
            if h.worn[68] then
                n+=6-i
                if vestments(h) then n+=math.max(1,6-i) end
            end
        end
        r.bonus[i]=n
    end
end

-- Earlier listeners have already applied the Hermit's lesson. The
-- price shown after Plunder includes each increase exactly once.
local function chest(e: api.AdventureQuote, r: api.AdventureQuoteResult)
    local h, goods = e.leader, e.goods
    if goods.kind ~= "chest" then return end
    local rank = h.career.skills[5]
    if rank < 1 then return end
    local extra = if rank >= 3 then 2 else 1
    if h.worn[67] then
        extra += 1
        if vestments(h) then extra += 1 end
    end
    if rank == 5 then extra += 1 end
    r.increase = math.min(goods.limit - goods.quantity, extra)
    r.prompt = say(198783,{Y4=r.increase*goods.unit})
end

-- Calc_Diplomacy_values: chance of an offer, largest share that joins (above
-- the least 2%), and the part of the price that is left.
local function appeal(h: api.Adventurer): (number, number, number)
    local chance,extra,price=ranks[4][h.career.skills[4]],4,100
    local set=vestments(h)
    if h.worn[66] then price-=if set then 30 else 15 end
    if h.worn[67] then chance+=if set then 20 else 10 end
    if h.worn[68] then extra+=if set then 4 else 2 end
    if h.specialty==4 then
        chance+=1+h.level//4
        extra+=1+h.level//10
        price-=1+h.level//2
    end
    return chance,extra,price
end

-- The overview quotes a base of 100. Real offers keep the game's two rounds down.
local function goldPrice(base:number,flags:number,percent:number):number
    local markup=if bit32.btest(flags,256) then 250 else 200
    return (base*markup//100)*percent//100
end

local function attract(e: api.BattleRecipient,r: api.FieldAward,flags: number,wallet: api.Wallet)
    r.recruit=-1
    local h=e.leader
    if h.career.skills[4]==0 then return end
    local chance,extra,price=appeal(h)
    if api.draw(0,100)>chance then return end
    -- 3965. A place in the army is drawn until a stack fits. The hundredth draw
    -- ends it, whatever it finds. A lone survivor cannot attract reinforcements.
    local slot,tries=0,0
    repeat
        slot=api.draw(0,6)
        tries+=1
        if tries==100 then return end
    until e.troops[slot].unit>=0 and e.crowd[slot]>0 and e.troops[slot].count>=2
    local t=e.troops[slot]
    local count=math.clamp(t.count*(2+api.draw(0,extra))//100,1,1000)
    if t.level<=4 and count<=1 then count=api.draw(2,4) end
    if t.level<=3 and count<=2 then count=api.draw(3,6) end
    if t.level<=1 and count<=5 then count=api.draw(5,10) end
    -- The markup is for gold only, the discount also for the rare resource.
    -- Diplomacy uses the last non-gold cost in the traits table.
    local material=0
    local costs=e.materials[slot].units
    for i=0,5 do
        if costs[i]>0 then material=i end
    end
    local units=costs[material]*count*price//100
    local gold=goldPrice(t.price*count,flags,price)
    if gold>2147483647 or units>2147483647 or units<0 then return end
    r.kind,r.recruit="offer",slot
    r.count=count
    r.cost[6]=math.max(1,gold)
    r.cost[material]=units
    -- An offer requires a positive balance of both goods after payment.
    r.denied=r.cost[6]>=wallet.resources[6] or (costs[material]>0 and units>=wallet.resources[material])
    if r.denied then r.compensation=1500 end
    local name=e.names[slot]
    r.offer=if units==0 then say("AC_Misc.Diplomacy 1",{gold=r.cost[6],value=count,Z2=name})
        else say("AC_Misc.Diplomacy 3",{gold=r.cost[6],value=count,Z2=name,amount=units,type=material})
    r.insult=say("AC_Misc.Diplomacy 2",{Z2=name})
end

-- 6480 the health First Aid can bring back after a battle, "base" from 5 to 40.
local function relief(h: api.Adventurer,plan: api.Engineering,rank: number,base: number): number
    local _,efficiency=workshop.shots(h,plan)
    local factor=1+rank+(if h.worn[5] then 1 else 0)+(if h.specialty==27 then 1 else 0)
    local n=(base+2*h.level)*factor*efficiency//100
    return if plan.levels[7]==3 then 2*n else n
end

-- Improved_FirstAid_Bonus. The passes: a worn tent, a second one for a
-- specialist of level 20, and one at least as good as Expert for a Druid, who
-- needs no tent. Each looks from a random slot on for survivors it can add to.
local function rescue(e: api.BattleRecipient,r: api.FieldAward)
    for i=0,2 do r.slot[i]=-1 end
    local h=e.leader
    local rank=h.career.skills[27]
    local specialist=h.specialty==27
    local tent=if h.worn[6] and rank>0 then (if specialist and h.level>=20 then 2 else 1) else 0
    local attempts=tent+(if h.career.path==6 then 1 else 0)
    if attempts==0 then return end
    local restored: {number}={}
    for attempt=0,attempts-1 do
        local natural=attempt>=tent
        local skill=if natural then math.max(rank,3) else rank
        local pool=relief(h,e.plan,skill,api.draw(5,40))
        local first=api.draw(0,6)
        for step=0,6 do
            local slot=(first+step)%7
            local lost=e.lost[slot]-(restored[slot] or 0)
            local hp=e.vitality[slot]
            if lost>0 and hp>0 and hp<=pool and e.troops[slot].count>0 then
                local n=math.min(lost,pool//hp)
                restored[slot]=(restored[slot] or 0)+n
                r.kind,r.slot[attempt],r.healed[attempt]="recover",slot,n
                r.notes[attempt]=if natural then say("AC_Misc.First Aid 3",{Z1=e.name,Y5=n})
                    elseif n==1 then say("AC_Misc.First Aid 1",{Z1=e.name})
                    else say("AC_Misc.First Aid 2",{Z1=e.name,Y5=n})
                break
            end
        end
    end
end

local function estates(e: api.BattleRecipient,r: api.FieldAward)
    r.item=-1
    local h=e.leader
    local n=h.career.skills[13]
    if n==0 then return end
    local good=api.draw(0,9)
    if good>=8 then return end
    if good==7 then good=6 end
    if api.draw(0,100)<4 and e.mithril then good=7 end
    local bonus=h.level//10+math.max(0,n-2)
    local rank=math.min(n,3)
    local amount=1
    if good==6 then
        amount=bonus*250+api.draw(0,({300,400,250})[rank])
    elseif good<6 then
        amount=bonus+(if rank==1 then 1 elseif rank==2 then api.draw(1,2) else api.draw(0,2))
    end
    r.kind,r.item,r.amount="resource",good,amount
    if good==6 then r.credit="estates" end
    if e.atTurn then r.show="map" end
    r.text=say("AC_Misc.Estates Bonus",{["Z-10"]=e.name})
end

-- The accepted encounter has three checkpoints around the other post-
-- battle rewards. Each continuation gets a fresh hero and army. A catalog
-- request resumes the same step, after the listener has returned.
local function reward(b: api.BattleReward,out: api.BattleRewardResult,flags: number)
    local e,r=b.recipient,out.field
    if b.stage=="recovery" then
        local active=e.id>=0 and e.owner>=0
        if b.step==0 then
            if active and e.atTurn then attract(e,r,flags,b.wallet) end
            if b.human then out.next="attacker" end
        elseif b.step==1 then
            if e.retained then estates(e,r) end
            out.next="attacker"
        elseif b.step==2 or b.step==3 then
            if active then rescue(e,r) end
            out.next=if b.step==2 then "defender" else "attacker"
        else
            if active and e.retained and e.seated then workshop.prize(e,r) end
            if b.step==4 then out.next="defender" end
        end
    elseif b.stage=="trophies" then
        if e.retained then
            local _,mana=workshop.recovery(e.leader,e.plan,e.mana,e.maximum)
            r.kind,r.mana="mana",mana
        end
    elseif b.stage=="supplies" then
        if b.step<2 then
            workshop.repair(b,out)
            if b.step==0 then out.next="defender"
            elseif b.human and b.interactive then out.next="attacker" end
        elseif b.human and b.interactive and e.retained then
            workshop.goblins(b,out)
        end
    end
end

return {relief=relief,enter=enter,visit=visit,noble=noble,chest=chest,reward=reward,appeal=appeal,goldPrice=goldPrice}
