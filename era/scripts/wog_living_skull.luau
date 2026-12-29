--!strict
-- WoG 12. The first consultation each week reveals a random artifact.
local api = require("./api")
local names = require("./visits")
local rare = {"Mercury","Mercury","Sulfur","Sulfur","Crystal","Gems","Crystal","Gems"}
local resources = {1,1,3,3,4,5,4,5}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 50 then
        r.name = "Living Skull"
        r.hint = "Find an unclaimed artifact, a spell scroll or Pandora's Box."
    end
end

local function key(s: string): string
    return (string.gsub(string.lower(s), "[^%w]", ""))
end

local function lookup(items: {string}, query: string, last: number): number?
    for id=0,last do
        if id==144 or id==145 or not items[id] then continue end
        local name = key(items[id])
        if name == query or string.find(name,query,1,true) then return id end
    end
    return nil
end

local function question(r: api.VisitResult, text: string, phase: number)
    r.action,r.phase,r.prompt = "menu",phase,text
    r.choices[0],r.choices[1] = "Yes","No"
end

local function request(e: api.Visit,r: api.VisitResult)
    local s=key(e.query)
    if s=="" then return end
    local id=tonumber(s)
    if e.phase==3 then
        if s=="box" or string.find(s,"pandora",1,true) or id==171 then
            question(r,"Search for Pandora's Box for 100 gold?",399)
            return
        end
        if s=="spell" or s=="scroll" or s=="spellscroll" or id==1 then
            r.action,r.phase,r.prompt="input",4,"Enter a spell name or number."
            return
        end
        local art=id or lookup(names.item,s,170)
        if art and art<=170 and art~=144 and art~=145 and art~=1 then
            question(r,"Search for "..(names.item[art] or s).." for 100 gold?",20+art)
            return
        end
    end
    local spell=id or lookup(names.spell,s,69)
    if spell and spell<=69 then
        question(r,"Search for a scroll of "..(names.spell[spell] or s).." for 100 gold?",220+spell)
    else
        r.prompt="The skull does not recognize that name."
    end
end

local function price(e: api.Visit): number
    if not e.mithril or not e.found or e.search=="box" then return 0 end
    if e.search=="scroll" then return 6 end
    local rarity=e.rarity[e.match]
    return if rarity==2 or rarity==4 or rarity==8 then 3*rarity else 0
end

local function show(e: api.Visit,r: api.VisitResult)
    local name=if e.search=="box" then "Pandora's Box" elseif e.search=="scroll" then
        "Scroll of "..(names.spell[e.match] or "?") else names.item[e.match] or "Artifact"
    local place=if e.targetZ==0 then "surface" else "underground"
    r.prompt=string.format("%s at (%d, %d), %s.",name,e.targetX,e.targetY,place)
    r.expose=1
    if price(e)>0 then r.action,r.phase="again",16 end
end

local function visit(e: api.Visit,r: api.VisitResult)
    if e.site~=50 or not e.human then return end
    local count=if e.state[0]==e.day and e.state[1]==e.player then e.state[2] else 0
    local resourceIndex=1+e.roll[1]%8
    local resource=resources[resourceIndex]
    local phase=e.phase
    if phase==0 then
        if e.state[0]==0 or (e.state[0]-1)//7+1<e.week then
            r.state[0],r.state[1],r.state[2]=e.day,e.player,0
            r.action,r.phase="again",1
        elseif count>=3 then r.prompt="You have already made three searches here today."
        else r.action,r.phase,r.prompt="input",3,"Enter an artifact, spell, box or item number." end
    elseif phase==1 then
        r.action,r.phase,r.search,r.target,r.pick="find",2,"artifact",-1,e.roll[0]
    elseif phase==2 then
        if e.found then show(e,r) else r.prompt="There are no unclaimed artifacts left." end
    elseif phase==3 or phase==4 then request(e,r)
    elseif phase>=20 and phase<400 and e.choice==0 then
        if e.funds[6]<100 then r.prompt="A search costs 100 gold."; return end
        r.funds[6]=-100
        r.state[0],r.state[1],r.state[2]=e.day,e.player,count+1
        r.action,r.phase="again",phase+400
    elseif phase>=420 then
        r.action,r.phase="find",6
        if phase==799 then r.search,r.target="box",0
        elseif phase>=620 then r.search,r.target="scroll",phase-620
        else r.search,r.target="artifact",phase-420 end
    elseif phase==6 then
        if not e.found then r.prompt="The skull found nothing."; return end
        local place=if e.targetZ==0 then "on the surface" else "underground"
        question(r,"Found "..place..". Pay 2 "..rare[resourceIndex].." for directions?",7)
    elseif phase==7 and e.choice==0 then
        if e.funds[resource]<2 then r.prompt="You lack the required resources."; return end
        r.funds[resource]=-2
        local x,y=e.targetX-e.x,e.targetY-e.y
        r.prompt=string.format("%d %s, %d %s.",math.abs(x),if x<0 then "west" else "east",
                              math.abs(y),if y<0 then "north" else "south")
        r.action,r.phase="again",8
    elseif phase==8 then question(r,"Reveal the location for 1,000 gold?",9)
    elseif phase==9 and e.choice==0 then
        if e.funds[6]<1000 then r.prompt="You need 1,000 gold."; return end
        r.funds[6]=-1000
        show(e,r)
    elseif phase==16 then question(r,"Have the skull deliver it for "..tostring(price(e)).." Mithril?",17)
    elseif phase==17 and e.choice==0 then
        local due=price(e)
        if due<=0 then return end
        if e.funds[7]<due then r.prompt="Insufficient Mithril."; return end
        r.bring,r.funds[7],r.prompt=due,-due,"The skull delivers the item and leaves the Mithril in its place."
    end
end
return {onLandmark=register,onVisit=visit}
