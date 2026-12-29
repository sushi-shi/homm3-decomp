--!strict
-- WoG 30. A cave has one to four branches. Each branch stores the
-- original six-bit encounter and a seventh bit for a cleared chamber.
local api = require("./api")
local v = require("./visits")
local grid = require("./cave_layouts")
local m = require("./ids").creature
local function register(e: api.Landmark,r: api.LandmarkResult)
    if e.id==57 then r.name,r.hint="Adventure Cave","Explore tunnels, meet hermits and seek treasure." end
end

local function challenge(r: api.VisitResult,unit: number,count: number,layout: number,phase: number)
    r.action,r.phase,r.enemy,r.quantity,r.severity="battle",phase,unit,count,layout
end
local function menu(r: api.VisitResult,text: string,phase: number,yes: string,no: string)
    r.action,r.phase,r.prompt="menu",phase,text
    r.choices[0],r.choices[1]=yes,no
end
local function alignment(id: number): number
    return if id<48 then 1 elseif id<96 then -1 else 0
end

local needs={"wealth","retaliation","extra spellcasting","stealing enemy abilities"}
local healing={6,94,95,96}
local function cure(e: api.Visit): number?
    if e.mastery[27]==3 then return -1 end
    for _,id in healing do
        for slot=0,18 do if e.worn[slot]==id then return slot end end
    end
    return nil
end
local function hermit(e: api.Visit,r: api.VisitResult,branch: number,code: number,step: number)
    local need,lesson=code//4%4,code//16
    if e.personal[4]==e.day then r.prompt="You have already studied today."; return end
    if e.personal[lesson]>=3 then r.prompt="You have mastered this lesson."; return end
    if need==1 then
        local slot=cure(e)
        if not slot then r.prompt="The hermit needs Expert First Aid, a tent, a healing ring or a vial."; return end
        if step==10 then
            menu(r,if slot<0 then "Use Expert First Aid to help the hermit?" else
                "Give the hermit "..(v.item[e.worn[slot]] or "a healing item").."?",
                branch*100+11,"Help","Leave")
        elseif e.choice==0 then
            if slot>=0 then r.consume[slot]=true end
            r.state[branch]=code-4
            r.action,r.phase="again",branch*100+10
        else r.morale=-2*alignment(e.hero) end
        return
    elseif need==2 then
        for i=1,e.state[0] do
            local room=e.state[i]
            if i~=branch and room<64 and room%4~=3 then
                r.prompt="The hermit wants to be alone. Clear the other chambers."; return
            end
        end
        r.state[branch]=code-8
    elseif need==3 then
        for i=0,18 do
            if (i<13 or i==18) and e.worn[i]>=0 then
                r.prompt="The hermit asks you to remove your artifacts."; return
            end
        end
    end
    if step==10 then
        menu(r,"Study "..needs[lesson+1].." with the hermit?",branch*100+12,"Study","Leave")
    elseif step==12 and e.choice==0 then
        local progress=e.personal[lesson]+1
        r.personal[lesson],r.personal[4]=progress,e.day
        r.prompt="Lessons in "..needs[lesson+1].." ("..tostring(progress).."/3)."
        if progress==3 then r.state[branch]+=64 end
    end
end

local enemies={137,107,79,159,116,65,43,7}
local army={70,84,56,210,70,77,175,7}
local gold={5000,7000,8000,3000,9000,5000,4000,5000}
local loot={3,1,5,4,0,1,3,2}
local goods={"rare books","mandrake roots","tulip bulbs","toys","wine","dog armor","three-handed swords","wands"}
local function monsters(e: api.Visit,r: api.VisitResult,branch: number,code: number,step: number)
    local index=code//4%8+1
    local id=enemies[index]
    if id==m.ghost and not e.expanded then id=m.wraith end
    if step==10 then
        menu(r,"A group of "..(v.unit[id] or "creatures").." guards the tunnel.",
            branch*100+11,"Fight","Leave")
    elseif step==11 and e.choice==0 then
        challenge(r,id,army[index],index+2+10*(code//32),branch*100+12)
    elseif step==12 and e.victory then
        r.state[branch]=code+64
        r.funds[6]=gold[index]
        r.prompt="Victory earns "..tostring(gold[index]).." gold"
        local item=loot[index]
        if index<=4 then r.funds[item]=5; r.prompt..=" and five resources."
        else r.journal.cargo[item]+=1; r.prompt..=" and "..goods[item+1].."." end
    end
end

local pool={41,53,27,43}
local bonuses={"Venom","Fork","Aegis","Ferocity"}
local mana={15,25,10,10}
local cache={2000,1500,1000,0}
local function wonders(e: api.Visit,r: api.VisitResult,branch: number,code: number,step: number)
    local index,kind=code//4%4,code//16
    local bit=2^index
    if kind==0 then
        r.journal.pools=bit32.bor(e.journal.pools,bit)
        r.prompt="The pool grants "..(v.spell[pool[index+1]] or "magic").." until the end of the week."
    elseif kind==1 then
        if index==0 then r.job="revealHeroes"
        elseif index==1 then r.job="revealTowns"
        elseif index==2 then r.job="hideHeroes"
        else r.job="hideTowns" end
        r.prompt=if index<=1 then "The orb reveals distant lands." else "The orb shrouds your lands."
    elseif kind==2 then
        r.journal.cargo[4+index]+=1
        r.funds[6]=cache[index+1]
        r.state[branch]=code+64
        r.prompt="You discover "..goods[5+index].." and "..tostring(r.funds[6]).." gold."
    else
        local points=mana[index+1]
        if bit32.btest(e.journal.altars,bit) then r.prompt="The altar has already blessed you."
        elseif e.mana<points then r.prompt="Insufficient spell points."
        elseif step==10 then
            menu(r,string.format("Spend %d mana for %s until the end of the week?",points,bonuses[index+1]),
                 branch*100+11,"Accept","Decline")
        elseif e.choice==0 then
            r.journal.altars=bit32.bor(e.journal.altars,bit)
            r.mana-=points
        end
    end
end

local booty={52,53,46,47,48,49,50,51,64,63,65,112,114,111,80,82,81,79,92,93,
             117,116,115,125,126,91,86,88,89,87}
local function target(e: api.RogueTarget,r: api.RogueTargetResult)
    for i=0,18 do
        local priority=table.find(booty,e.items[i])
        if priority and priority>r.priority then r.slot,r.priority=i,priority end
    end
end
local payment={1350,7500,4000,3000}
local stolen={8,14,20,26,37,45,105,107,56,52}
local function rogues(e: api.Visit,r: api.VisitResult,branch: number,code: number,step: number)
    local friendly,service=code//4%4,code//16
    local sleeping=e.roll[6]%6==5
    local hp,rogue=0,false
    for i=0,6 do
        local t=e.troops[i]
        hp+=t.hp*t.count//10
        if t.unit==m.rogue then rogue=true end
    end
    if rogue then friendly+=1 end
    if hp>200 then friendly+=1 end
    local bit=2^(branch-1)
    local mask=if e.personal[5]==e.day then e.personal[6] else 0
    if step==10 then
        menu(r,if sleeping then "The rogues are asleep." else "Rogues block your way.",
            branch*100+11,if sleeping then "Wake them" elseif friendly>0 then "Negotiate" else "Flee","Attack")
        r.choices[2]="Leave"
    elseif step==11 and e.choice==1 then
        challenge(r,m.rogue,if sleeping then 100 else 200,2,branch*100+12)
    elseif step==12 and e.victory then
        r.state[branch]=code+64
        r.funds[6],r.funds[5]=2000+100*(e.roll[7]%21),3+e.roll[8]%6
        if sleeping then r.morale=-2*alignment(e.hero) end
        r.prompt="You recover "..tostring(r.funds[6]).." gold and "..tostring(r.funds[5]).." gems."
        if e.roll[9]%100<50 then r.action,r.phase="again",branch*100+13 end
    elseif step==13 then
        r.action,r.phase,r.search,r.target,r.pick="find",branch*100+14,"obelisk",0,(branch-1)*7
    elseif step==14 and e.found then
        menu(r,"Question a captured rogue about hidden treasure?",branch*100+15,"Question","Execute")
    elseif step==15 then
        if e.choice==0 then
            r.job,r.expose="trail",3
            r.prompt=string.format("Seek the obelisk at %d, %d, level %d.",e.targetX,e.targetY,e.targetZ)
        else
            r.morale=-2*alignment(e.hero)
            local art=stolen[1+e.roll[11]%10]
            if alignment(e.hero)~=1 and e.roll[10]%100<25 and e.prices[art]>=0 then r.artifact=art end
        end
    elseif step==11 and e.choice==0 or step==16 then
        if sleeping then friendly+=1 end
        if friendly==0 then r.morale,r.prompt=-2,"Your troops flee the brigands."; return end
        if bit32.btest(mask,bit) then r.prompt="You have already dealt with these rogues today."; return end
        local ask=payment[service+1]
        local task="Hire fifteen Rogues"
        if service==1 then
            if e.mine<0 then r.prompt="No gold mine can be taken."; return end
            task="Steal another player's gold mine"
        elseif service==2 then
            if e.victim<0 then r.prompt="No enemy hero is available."; return end
            task="Send 210 Rogues against "..e.victimName
        elseif service==3 then
            local priority=table.find(booty,e.loot)
            if not priority or e.thief<0 then r.prompt="No eligible artifact can be stolen."; return end
            task="Steal "..(v.item[e.loot] or "an artifact").." from "..e.thiefName
            ask*=1+(priority-1)//10
        end
        if friendly<2 then ask*=2 elseif friendly==2 then ask=ask*3//2 end
        if step==11 then
            menu(r,task.." for "..tostring(ask).." gold?",branch*100+16,"Pay","Leave")
        elseif e.choice==0 then
            if e.funds[6]<ask then
                if code//4%4>0 and e.roll[12]%100<50 then r.state[branch]-=4 end
                r.prompt="Not enough gold."; return
            end
            if service==0 then
                if not v.add(e,r,m.rogue,15) then r.prompt="No room for Rogues."; return end
            elseif service==1 then r.job="takeMine"
            elseif service==2 then r.job="attack"
            else r.job="steal" end
            r.personal[5],r.personal[6]=e.day,bit32.bor(mask,bit)
            r.funds[6]=-ask
        end
    end
end

local directions={"Left, then left","Left, then right","Right, then left","Right, then right"}
local places={"Rogues","Hermit","Monsters","Mystery"}
local function visit(e: api.Visit,r: api.VisitResult)
    if e.site~=57 or not e.human then return end
    if e.state[0]<=0 then
        r.state[0]=1+e.roll[0]%4
        for i=1,4 do r.state[i]=e.roll[i]%64 end
        r.action,r.phase="again",0
    elseif e.phase==0 then
        menu(r,"You find a tunnel leading down into the mountain.",1,"Explore","Leave")
    elseif e.phase==1 and e.choice==0 and e.state[0]>1 and e.x%4==1 and e.state[5]==0 then
        challenge(r,m.infernalTroglodyte,70,1,2)
    elseif e.phase==2 and e.victory then
        r.state[5],r.action,r.phase=1,"again",3
    elseif e.phase==1 and e.choice==0 or e.phase==3 then
        if e.state[0]==1 then r.action,r.phase="again",110; return end
        r.action,r.phase,r.prompt="menu",4,"Choose a passage."
        local sign=e.x%4>=2
        local invert=e.x%4==3 and e.y%2==0
        if e.x%4==3 then r.prompt="The sign has fallen. Choose a passage." end
        for i=1,e.state[0] do
            local label=directions[i]
            if e.state[0]==2 then label=if i==1 then "Left" else "Right"
            elseif e.state[0]==3 and i==3 then label="Right" end
            local index=if invert then e.state[0]+1-i else i
            r.choices[i-1]=if sign then label.." ("..places[1+e.state[index]%4]..")" else label
        end
    elseif e.phase==4 then r.action,r.phase="again",100*(e.choice+1)+10
    elseif e.phase>=100 then
        local branch,step=e.phase//100,e.phase%100
        local code=e.state[branch]
        if code>=64 and step<13 then r.prompt="This chamber is empty."; return end
        local kind=code%4
        if kind==0 then rogues(e,r,branch,code,step)
        elseif kind==1 then hermit(e,r,branch,code,step)
        elseif kind==2 then monsters(e,r,branch,code,step)
        else wonders(e,r,branch,code,step) end
    end
end

local stalls: {[number]: {number}} = {[88]={0,1000},[89]={0,2000},[90]={0,3000},[112]={2,2000},
    [113]={1,5000},[98]={3,1000},[95]={4,2000},[23]={5,2000},[51]={6,2000},[47]={7,4000}}
local first={9,17,22,27,31,38,41,97,69,91}
local second={56,57,63,65,100,107,59,66,67,92}
local function sell(e: api.CaveSale,r: api.CaveSaleResult)
    if e.trail then
        if e.roll[0]%100<20 then r.prompt="The rogue lied. Nothing is hidden here."; return end
        r.prizes[0],r.prizes[1]=first[1+e.roll[1]%10],second[1+e.roll[2]%10]
        r.gold=2500+500*(e.roll[3]%6)
        r.prompt="You uncover two artifacts and "..tostring(r.gold).." gold."
        return
    end
    local offer=stalls[e.object]
    if not offer or e.object==98 and not e.market then return end
    local item=offer[1]
    if e.cargo[item]<=0 then return end
    r.item,r.gold=item,math.min(2147483647,offer[2]*e.cargo[item])
    r.prompt=string.format("Sell your %s for %d gold?",goods[item+1],r.gold)
end
local function powers(e: api.CavePowers,r: api.CavePowersResult)
    r.wealth,r.retaliate=e.lessons[0]>=3,e.lessons[1]>=3
    r.extraSpell,r.steal=e.round==0 and e.lessons[2]>=3,e.lessons[3]>=3
    if e.round==0 then
        for i=0,3 do if bit32.btest(e.pools,2^i) then r.enchant[i]=pool[i+1] end end
    end
    r.venom,r.fork=bit32.btest(e.altars,1),bit32.btest(e.altars,2)
    r.vitality=bit32.btest(e.altars,4) and e.round==0
    if bit32.btest(e.altars,8) and e.round>=1 and e.round<=20 then r.gain=2 end
end

local function battle(e: api.SiteBattle,r: api.SiteBattleResult)
    if e.site~=57 then return end
    local layout=1+(e.severity-1)%10
    local variant=e.severity>10
    if e.stage=="setup" then
        r.terrain,r.noTactics,r.noMachines,r.spread,r.mirror=6,true,true,true,layout==10
        for i,pair in grid.obstacles[layout] do r.walls[i-1].id,r.walls[i-1].hex=pair[1],pair[2] end
        for i,hex in grid.formation[layout] do r.start[i-1]=hex end
        local reinforcements=grid.reinforcements[layout]
        if reinforcements then
            for i,stack in reinforcements do
                local add=r.stacks[i-1]
                add.unit,add.count,add.hex=stack[1],stack[2],stack[3]
            end
        end
        if layout==3 then for i,hex in grid.flames do r.flames[i-1]=hex end end
        if layout==8 then for i,hex in grid.sand do r.sand[i-1]=hex end end
    elseif e.stage=="round" then
        if layout==3 and variant and e.round>=1 then
            r.volley,r.flames[0],r.flames[1]=137,63,148
        elseif layout==4 and e.round<=1 then
            r.stone=4-e.round
            if variant and e.round==1 then
                local ally=r.stacks[0]
                ally.unit,ally.count,ally.hex,ally.ally=7,30,1,true
            end
        elseif layout==6 and variant and e.round>0 and e.round<5 and e.expanded then
            local graves={1,15,185,171}
            local ghost=r.stacks[0]
            ghost.unit,ghost.count,ghost.hex=m.ghost,30,graves[e.round]
        elseif layout==7 then
            if e.round==0 then r.protect=35 else r.volley=35 end
            if e.round==1 then r.remove[0],r.remove[1],r.remove[2]=25,93,161 end
        elseif layout==8 and variant and e.round==1 then r.poison=4 end
    end
end
return {onLandmark=register,onVisit=visit,onRogueTarget=target,onCaveSale=sell,onCavePowers=powers,onSiteBattle=battle}
