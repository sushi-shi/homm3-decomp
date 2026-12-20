--!strict
-- WoG 212. Twelve land movement events, two requiring a human decision.
local api = require("./api")

local function step(e: api.ScoutStep,r: api.ScoutStepResult)
    if e.scouting==0 then return end
    local range = if e.scouting==1 then 1200 elseif e.scouting==2 then 800 else 600
    local n=e.draw%range
    if n==1 then r.mana=20
    elseif n==2 then r.gold=(1+e.roll[0]%25)*100
    elseif n==3 or n==4 then
        r.resource=e.roll[0]%6
        r.quantity=(if n==3 then 1 else 4)+e.roll[1]%3
        if r.resource==0 or r.resource==2 then r.quantity*=2 end
    elseif n==5 or (e.human and (n==11 or n==12)) then
        r.event=if n==5 then "recruit" elseif n==11 then "patrol" else "camp"
        r.tier=if e.week<2 then 2 elseif e.week<3 then 5 else 6
    elseif n==6 then r.morale=true
    elseif n==7 then r.luck=true
    elseif n==8 then r.experience=(e.level+e.roll[0]%21)*50
    elseif n==9 then r.movement=400
    elseif n==10 then r.radius=e.scouting*3+16
    end
end

return {onScoutStep=step}
