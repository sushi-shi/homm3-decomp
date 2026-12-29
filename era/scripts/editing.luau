--!strict
--@library
-- Typed commands shared by the WoG menu and the trainer. The host resolves
-- names against the installed language tables and commits one change.
local api = require("./api")

local function dialog(e: api.EditDialog, r: api.EditDialogResult)
    local command=e.command
    local subject=e.subject
    r.mode,r.command,r.index="add",command,e.index
    r.title=if subject=="" then "Adventure map" else subject
    local n=0
    local function add(label: string, operation: typeof(e.command), id: number?)
        r.action="menu"
        r.labels[n],r.options[n],r.ids[n]=label,operation,id or -1
        n+=1
    end
    if command=="close" then return end
    if command=="toggle" or command=="reveal" or command=="hide" then
        if e.choice==0 then
            r.action="apply"
            return
        end
        local description=if command=="toggle" then (if e.index==1 then "Disable" else "Enable").." the cheat menu?"
            elseif command=="reveal" then "Reveal the map?" else "Hide the map?"
        r.title=description.."  ("..tostring(e.uses).." changes)"
        add("Yes",command,e.index)
        add("Cancel","close")
        return
    end
    if command=="hero" then
        r.title=subject.."   Level "..tostring(e.level)
        add("Troops","troops")
        add("Stack experience","training")
        add("Artifacts and scrolls","gear")
        add("Experience","experience")
        add("Luck, morale, movement and mana","bonus")
        add("Spells","spells")
        add("Skills, owner and resources","more")
        add("Close","close")
        return
    elseif command=="town" then
        add("Change owner","owner")
        add("Construct or remove a building","building")
        add("Change resources","resources")
        add("Save script state report","report")
        add("Close","close")
        return
    elseif command=="slot" then
        add("Change stack","troops")
        add("Change stack experience","training")
        return
    elseif command=="more" then
        add("Primary skills","primary")
        add("Secondary skills","skills")
        add("Change owner","owner")
        add("Resources","resources")
        add("Save script state report","report")
        add("Back","hero")
        return
    elseif command=="bonus" then
        add("Luck","luck")
        add("Morale","morale")
        add("Movement","movement")
        add("Spell points","mana")
        return
    elseif command=="primary" and e.index<0 then
        for i,name in {"Attack","Defense","Power","Knowledge"} do add(name,"primary",i-1) end
        return
    elseif command=="resources" and e.index<0 then
        for i,name in {"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold","Mithril"} do
            add(name,"resources",i-1)
        end
        return
    elseif command=="report" then
            r.action="apply"
            return
        end

    local prompt="Enter an amount. Use - to subtract or = to set it."
    if command=="troops" then prompt="Enter a creature ID or name, optionally after a count, e.g. 45 silver pegasi."
    elseif command=="training" then prompt="Enter experience or ranks, e.g. 1000, -50, =3 ranks."
    elseif command=="experience" then prompt="Enter experience or levels, e.g. 2000, +2 levels, =12 levels."
    elseif command=="gear" then prompt="Artifact ID or name. Use - to remove, or enter scroll and a spell."
    elseif command=="spells" then prompt="Spell ID or name. Use - to remove."
    elseif command=="skills" then prompt="Skill ID or name. Prefix basic, advanced, expert or - to remove."
    elseif command=="building" then prompt="Building ID, name or all. Use - to remove."
    elseif command=="owner" then prompt="Enter a player number (0-7), color or none."
    end
    if e.answer=="" then
        r.action,r.prompt="text",prompt
        return
    end
    local text=string.lower(string.match(e.answer,"^%s*(.-)%s*$") or "")
    local token=text:sub(1,1)
    if token=="=" or token=="-" or token=="+" then
        r.mode=if token=="=" then "set" elseif token=="-" then "remove" else "add"
        text=text:sub(2):gsub("^%s+","")
    end
    local function invalid()
        r.action,r.title="cancel","Invalid entry"
    end
    if #text==0 then
            invalid()
            return
        end
    r.action="apply"
    if command=="troops" then
        if e.slot>=0 and text:match("^%d+$") then
            local number=tonumber(text) or 1000001
            if number>1000000 then
                invalid()
                return
            end
            r.value=number
            return
        end
        local count,name=text:match("^(%d+)%s+(.+)$")
        r.target=name or text
        local amount=tonumber(count or "-1") or -1
        if amount>1000000 then
            invalid()
            return
        end
        r.value=amount
    elseif command=="gear" or command=="spells" or command=="owner" or command=="building" then
        if command=="gear" and text:match("^scroll%s") then
            r.command="scroll"
            text=text:gsub("^scroll%s+","")
        end
        r.target=text
    elseif command=="skills" then
        local word,name=text:match("^(%S+)%s+(.+)$")
        local ranks: {[string]:number}={basic=1,advanced=2,expert=3,["1"]=1,["2"]=2,["3"]=3}
        local rank=if word then ranks[word] else nil
        r.target=if rank and name then name else text
        r.value=if r.mode=="remove" then 0 else rank or -1
    else
        local raw,unit=text:match("^(%d+)%s*(%a*)$")
        local value=tonumber(raw or "")
        if not value or value>2147483647 then
            invalid()
            return
        end
        if command=="training" and (unit=="rank" or unit=="ranks") and value<=10 then
            r.command="ranks"
        elseif command=="experience" and (unit=="level" or unit=="levels") and value<=74 then
            r.command="levels"
        elseif unit~="" or (command=="training" and value>161700) then
            invalid()
            return
        end
        r.value=value
    end
end

return table.freeze({dialog=dialog})
