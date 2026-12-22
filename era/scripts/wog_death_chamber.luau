--!strict
-- WoG 70. Guarded bank with an Undead King and timed reinforcements.
local api = require("./api")
local util = require("./visits")
local m = require("./ids").creature

local function register(e: api.Landmark,r: api.LandmarkResult)
    if e.id==15 then r.name,r.hint="Death Chamber","Defeat the Undead King to claim the chamber's treasure." end
end

local function visit(e: api.Visit,r: api.VisitResult)
    if e.site~=15 or not e.human then return end
    if e.state[0]<0 then r.prompt="The Death Chamber lies empty."; return end
    local d = if e.state[0]>0 then e.state[0] else 1+e.roll[0]%4
    if e.phase==0 then
        r.action,r.phase,r.state[0]="again",1,d
    elseif e.phase==1 then
        r.action,r.phase="menu",2
        r.prompt,r.choices[0],r.choices[1]="Do you dare challenge the Undead King?","Enter","Leave"
    elseif e.phase==2 and e.choice==0 then
        r.action,r.phase,r.enemy,r.quantity,r.severity="battle",3,m.powerLich,1,d
    elseif e.phase==3 and e.victory then
        r.state[0]=-1
        r.funds[6]=6000+3000*d
        if e.mithril then r.funds[7]=2*d+2 end
        r.prompt=string.format("The Undead King is defeated. You find %d gold.",r.funds[6])
        if e.mithril then r.prompt..="\nMithril +"..tostring(r.funds[7]) end
        if e.expanded and util.add(e,r,m.ghost,(d+1)*10) then
            r.prompt..="\n"..tostring((d+1)*10).." Ghosts join your army."
        end
    end
end

local function battle(e: api.SiteBattle,r: api.SiteBattleResult)
    if e.site~=15 then return end
    local d,n=e.severity,0
    local function add(id: number,qty: number,positions: {number})
        for _,hex in positions do
            local stack=r.stacks[n]
            stack.unit,stack.count,stack.hex=id,math.min(1000000,qty),hex
            n+=1
        end
    end
    if e.stage=="setup" then
        r.terrain,r.noTactics=4,true
        r.hp,r.speed,r.counters,r.twice=400+200*d,50,5000,true
        r.flying,r.melee,r.adjacent,r.freeAttack,r.fire=d>=3,d>=3,d>=4,d>=4,d>=6
        r.bonus=2*d*(if d>=4 then 3 elseif d>=3 then 2 else 1)
        local k=0
        local function wall(id: number,positions: {number})
            for _,hex in positions do
                r.walls[k].id,r.walls[k].hex=id,hex
                k+=1
            end
        end
        wall(65,{59,127,89,97})
        wall(34,{3,5,7,9,11,13,173,175,177,179,181,183})
        wall(62,{21,24,26,27,30,157,160,162,163,166})
        wall(61,{75,79,109,113})
        add(m.dreadKnight,d+1,{41,47,143,149})
        add(m.wraith,2*d+1,{6,8,10,176,178,180})
        add(m.lich,10*d,{94})
    elseif e.stage=="action" then
        if e.side==1 and e.index==0 then
            for i=0,math.min(3,d)-1 do r.waves[i]=d+math.max(0,d-3)+i%2 end
            if e.round==1 then
                r.clear=true
                add(m.lich,1+e.roll%10+d,{60,128,90,98})
            elseif e.round>1 then
                r.age=true
                if e.expanded and e.round==2 then add(m.ghost,6*d*e.level+e.round,{4,12,174,182}) end
            end
        elseif e.side==1 then
            r.ward,r.power=true,math.min(d,20)
        elseif e.action~="other" then
            local spells = {52,47,45,50}
            r.weaken,r.power=spells[if d<=4 then d else 1+e.roll%4],math.min(d,20)
        end
    end
end
return {onLandmark=register,onVisit=visit,onSiteBattle=battle}
