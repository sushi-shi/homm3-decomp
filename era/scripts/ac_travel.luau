--!strict
--@library
local api = require("./api")
local object = require("./ids").object
local skills = require("./ac_data").skills

local ranks = {"Basic","Advanced","Expert","Master","Grandmaster"}
local function time(e: api.TimeMarket,r: api.TimeMarketResult)
    r.rank=e.rank
    if e.rank==0 then return end
    local name=skills[e.skill][1]
    local cost=1000
    local heading=string.format("{Market of Time}\n%s %s\n%d %s, %d gold spent.\n",
        ranks[e.rank],name,e.attempts,if e.attempts==1 then "attempt" else "attempts",cost*e.attempts)
    if e.gold<cost then
        r.prompt=heading.."You need 1,000 gold for another attempt."
        return
    end
    r.prompt=heading.."Each attempt has a 1 in 3 chance to remove one skill rank."
    if e.roll<0 then return end
    r.cost=cost
    if e.roll==2 then
        r.rank-=1
        if r.rank==0 then r.prompt="You have forgotten "..name.."." end
    end
end

local function plunder(e: api.Plunder,r: api.PlunderResult)
    local c=e.career
    if (c.path~=4 and c.path~=5) or c.level<4 then return end
    if e.object==object.monster and (c.path~=4 or c.level<5) then return end
    if e.chance<50 then
        -- Plunder_Ability returns all of a short step. From 150 points
        -- onward the game deducts half the cost with integer division.
        r.cost=if e.cost<150 then 0 else e.cost//2
    elseif e.object==object.campfire or e.object==object.resource then
        r.extra=math.min(e.month,e.bonus)
    elseif e.object==object.treasureChest then
        r.extra=e.treasure
    elseif e.object==object.creatureBank then
        r.gold=(1+math.min(e.month,e.bonus))*1000
    end
end

local function medal(e: api.BankMedal,r: api.BankMedalResult)
    local h=e.leader
    if not h.worn[66] then return end
    r.gold=(1000+200*h.level)*(if h.worn[67] and h.worn[68] then 2 else 1)
end

local function report(changes: {read number}): string
    local text="{Kingdom resources}\nChanges since the end of your previous turn\n"
    for i,name in {"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold","Mithril"} do
        if i<8 or changes[7]~=0 then text..=string.format("\n%s   %+d",name,changes[i-1]) end
    end
    return text
end

return {time=time,plunder=plunder,medal=medal,report=report}
