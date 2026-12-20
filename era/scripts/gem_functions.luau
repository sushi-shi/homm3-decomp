--!strict
--@library
-- Arithmetic shared by GEM dialogs. Native input, map and window objects
-- are owned by the game and exposed through the typed events.
local object=require("./ids").object
local function safeAdd(a:number,b:number):number
    return math.clamp(a+b,-2147483648,2147483647)
end
local function position(center:number,size:number,screen:number):number
    return math.max(0,math.min(screen-size,math.max(8,center-size//2)))
end
local function bank(kind:number,subtype:number):number
    if kind==object.creatureBank then return subtype
    elseif kind==object.shipwreck then return 7
    elseif kind==object.derelictShip then return 8
    elseif kind==object.crypt then return 9
    elseif kind==object.dragonUtopia then return 10 end
    return -1
end
-- The adventure market trades at the five-market rate of 40%.
local values={125,250,125,250,250,250,1}
local function price(cost:number,resource:number):number
    if resource<0 or resource>6 or cost<=0 then return 0 end
    return math.floor(cost/(values[resource+1]*0.4)+0.5)
end
return table.freeze({add=safeAdd,position=position,bank=bank,price=price})
