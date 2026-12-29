--!strict
--@library
-- Arithmetic shared by GEM dialogs. Native input, map and window objects
-- are owned by the game and exposed through the typed events.
local api=require("./api")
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
-- Keys and parameters are copied into a fresh TownCommand event on selection.
local function button(r:api.TownMenuResult,key:string,title:string,details:string,a:number?,b:number?,c:number?)
    if r.count>=32 then return end
    local option=r.items[r.count]
    option.title,option.key,option.details=title,key,details
    option.parameters[0],option.parameters[1],option.parameters[2]=a or 0,b or 0,c or 0
    r.count+=1
end
-- Return an ordinary Luau list of decimal arguments. String matching
-- never dereferences a script-provided pointer or mutates a shared buffer.
local function numbers(text:string):{number}
    local result={}
    for digits in string.gmatch(text,"%d+") do
        table.insert(result,math.min(2147483647,tonumber(digits) or 0))
    end
    return result
end
local function replaceInt(text:string,word:string):string
    local i,j=string.find(text,"[1-9]%d*")
    if i and j then return string.sub(text,1,i-1)..word..string.sub(text,j+1) end
    return text
end
local function clock(hour:number,minute:number,second:number,battery:number):string
    local time=string.format("Local time  %02d:%02d:%02d",hour,minute,second)
    if battery>=0 then time..="\n\nBattery  "..tostring(battery).."%" end
    return time
end
return table.freeze({numbers=numbers,replaceInt=replaceInt,clock=clock,button=button,add=safeAdd,position=position,bank=bank,price=price})
