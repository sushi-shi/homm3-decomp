--!strict
-- WoG 11. The command deducts 300 movement, despite 400 in its file header.
local api = require("./api")
local names = require("./visits").item
local draw = require("./framework").draw
local seed = require("./wog").seed
local resources = {"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold","Mithril"}

local function register(e: api.Landmark,r: api.LandmarkResult)
    if e.id~=33 then return end
    r.name,r.hint="Palace of Dreams","Try the resource or artifact slot machines for 100 gold."
end

local function play(e: api.Visit,r: api.VisitResult,artifacts: boolean,game: number)
    local candidates: {number} = {}
    if artifacts then
        for i=7,170 do
            if e.prices[i]>=0 and e.rarity[i]>1 and i~=144 and i~=145 then table.insert(candidates,i) end
        end
        if #candidates==0 then r.prompt="There are no prizes available."; return end
    end
    local wheels: {number}={}
    local rng = seed(e.roll[15],e.x,e.y,e.z)+e.state[0]+e.week
    local function random(max: number): number
        local v
        rng,v=draw(rng,0,max)
        return v
    end
    local label = if artifacts then names else resources
    for i=1,3 do
        if artifacts then
            local item = candidates[1+random(#candidates-1)]
            if e.rarity[item]==16 and random(1)==1 then item=candidates[1+random(#candidates-1)] end
            wheels[i]=item
        else
            wheels[i]=random(if e.mithril then 7 else 6)
        end
    end
    local odds=if artifacts then math.clamp(8-#candidates//100,4,8) else 15
    for i=1,3 do if random(odds)==0 then wheels[i]=wheels[if i==1 then 3 else i-1] end end
    local line: {string}={}
    for i,w in wheels do line[i]=label[if artifacts then w else w+1] or tostring(w) end
    r.prompt=table.concat(line,"   |   ")
    r.funds[6]=-100
    local prize=wheels[1]
    if prize==wheels[2] and prize==wheels[3] then
        if artifacts then
            r.artifact=prize
            r.prompt..="\nYou win "..(names[prize] or "an artifact").."."
        else
            local n=if prize==6 then e.day*100+4000+random(100) else e.day//7+4+random(4)
            r.funds[prize]+=n
            r.prompt..="\nYou win "..tostring(n).." "..resources[prize+1].."."
        end
    end
    r.state[0]=(e.state[0]+1)%2147483647
    if game<100 and e.funds[6]+r.funds[6]>=100 and (e.human or random(1)==1) then
        r.action="again"
        r.phase=1000+(if artifacts then 200 else 0)+game
    end
end

local function visit(e: api.Visit,r: api.VisitResult)
    if e.site~=33 then return end
    if e.phase==0 then
        if e.movement<=300 then r.prompt="You need more than 300 movement points."; return end
        r.movement-=300
        r.action,r.phase="again",1
    elseif e.funds[6]<100 then r.prompt="A game costs 100 gold."
    elseif e.phase==1 and e.human then
        r.prompt,r.action,r.phase="Choose a machine. Each play costs 100 gold.","menu",2
        r.choices[0],r.choices[1]="Resources","Artifacts"
    elseif e.phase>=1000 and e.human then
        r.action,r.phase,r.prompt="menu",e.phase-1000+10,"Play again for 100 gold?"
        r.choices[0],r.choices[1]="Play","Leave"
    elseif e.phase>2 then
        if not e.human or e.choice==0 then
            local n=(e.phase%1000)-(if e.human then 10 else 0)
            play(e,r,n>=200,n%200+1)
        end
    elseif e.human or e.roll[0]%2==1 then play(e,r,e.human and e.choice==1,1) end
end
return {onLandmark=register,onVisit=visit}
