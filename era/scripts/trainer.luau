--!strict
-- TrainerX uses the same item, skill, army and town operations as WoG.
-- F2 opens the roster, F3 controls the object scanner and battle tools,
-- F6 changes adventure settings. The input state belongs to this scenario.
local api=require("./api")
local menu=require("./editing")
local helpers=require("./trainer_helpers")
local constants=require("./trainer_constants")
local keys=require("./keys")

local function input(e: api.ScreenInput,r: api.ScreenInputResult)
    if not e.down then return end
    if e.screen=="battle" then
        if e.key==keys.F3 and e.localSide then
            r.action,r.entry,r.selection="trainer","battle",-1
        end
        return
    end
    if e.screen~="adventure" then return end
    if e.key==keys.F2 then
        r.entry=if e.alt then "roster" else "selectHero"
        r.selection=-1
    elseif e.key==keys.F6 then
        r.entry,r.selection="tools",-1
    elseif e.key==keys.F3 then
        r.entry,r.selection="scanner",-1
    elseif e.scanner and e.alt and e.device=="keyboard" and
            ((e.key>=keys.digit0 and e.key<=keys.digit9) or e.key==192) then
        r.entry="chooseTool"
        r.selection=if e.key==192 or e.key==keys.digit0 then constants.noTool else e.key-keys.digit1
    elseif e.scanner and e.widget==0 and e.device=="right" and not e.ctrl then
        r.entry,r.selection="map",-1
    elseif e.scanner and e.widget==0 and e.device=="left" and e.alt then
        r.entry,r.selection="map",e.tool
    else return end
    r.action="trainer"
end

local function dialog(e: api.EditDialog,r: api.EditDialogResult)
    if not e.trainer or e.command=="terrain" then return end
    local op=e.command
    local n=0
    local function add(label:string,command: typeof(e.command),index:number?)
        r.labels[n],r.options[n],r.ids[n]=label,command,index or -1
        n+=1
        r.action="menu"
    end
    local function feature(name:string,index:number):string
        return name..(if e.flags[index] then "   On" else "   Off")
    end
    local function ask(prompt:string)
        r.action,r.prompt="text",prompt
    end
    local function invalid()
        r.action,r.title="cancel","Invalid entry"
    end
    local function value(maximum:number):number?
        local v=tonumber(e.answer)
        if not v or v%1~=0 or v<0 or v>maximum then return nil end
        return v
    end
    r.title=if e.subject=="" then "TrainerX" else e.subject.."   Level "..tostring(e.level)
    r.index,r.command=e.index,op
    if op=="selectHero" or op=="selectPlayer" or op=="selectTown" then
        if e.answer=="" then
            ask(if op=="selectPlayer" then "Color or player number, 0 to 7."
                elseif op=="selectTown" then "Town name or number."
                else "Enter a hero name or number, or . for the current hero.")
        else
            r.action,r.target="apply",e.answer
        end
    elseif op=="roster" then
        if e.hero>=0 then
            add("Hero skills, spells and experience","hero")
            add("Army and equipment","items")
            add("Commander","commander")
            add("Henchman","henchman")
        else
            add("Player resources","resources")
        end
        add("Select hero","selectHero")
        add("Select player","selectPlayer")
        add("Select town","selectTown")
        add("More options","next")
    elseif op=="items" then
        add("Change stack","skillTable")
        add("New troops","troops")
        add("Experience of all stacks","training")
        add("Artifact or spell scroll","gear")
        add("All war machines","maxMachines")
        add("All spells","spellsAll")
        add("Clear learned spells","spellTable")
        add("Back","roster")
    elseif op=="skillTable" then
        for i=0,6 do
            local title=if e.units[i]>=0 then tostring(e.counts[i]).." creatures, type "..tostring(e.units[i]) else "Empty"
            add(tostring(i+1)..".  "..title,"slot",i)
        end
    elseif op=="next" then
        add("Adventure settings","tools")
        add("Player resources","resources")
        add("Reveal map","reveal")
        add("Hide map","hide")
        if e.hero>=0 then
            add("Full supplies and spells","limit")
            add("Reset supplies and spells","reset")
            add("Forget all skills","clearSkills")
        end
        add("Back","roster")
    elseif op=="tools" then
        add(feature("Coordinates",0),"coordinates")
        add(feature("Map events",1),"event")
        add(feature("Passability",2),"passability")
        add(feature("Builder mode",3),"fastBuild")
        add("Date   "..e.month.."/"..e.week.."/"..e.day,"day")
        add(feature("Object scanner",4),"scanner")
        add("Back","roster")
    elseif op=="day" then
        if e.answer=="" then
            ask("Enter month, week and weekday. Missing values default to 1.")
        else
            local data=helpers.integers(e.answer)
            if #data==0 then
                invalid()
                return
            end
            r.month=math.clamp(data[1],1,65535)
            r.week=math.clamp(data[2] or 1,1,4)
            r.day=math.clamp(data[3] or 1,1,7)
            r.action="apply"
        end
    elseif op=="battle" then
        add(feature("Unlimited spell casts",5),"multicast")
        add("Defeat the opposing creatures","damage")
        add("Close","close")
    elseif op=="map" then
        r.title=string.format("(%d, %d, %d)   Object %d/%d",e.x,e.y,e.z,e.object,e.subtype)
        local labels={"Inspect object","Teleport selected hero","Change owner","Remove object",
            "Place object","Enable event","Disable event","Build in town","Demolish in town","No tool"}
        if e.index<0 then
            local start=if e.index==-2 then 7 else 0
            for i=start,math.min(start+6,9) do add(labels[i+1],"map",i) end
            add(if start==0 then "More" else "Previous","map",if start==0 then -2 else -1)
            return
        end
        if e.index==constants.noTool then
            r.action,r.command="apply","chooseTool"
            return
        end
        local text=e.answer
        if e.index==2 and text=="" then ask("Enter a player color, number or none.")
        elseif e.index==4 and text=="" then ask("Object type and subtype, separated by a space. Use . to repeat.")
        elseif e.index==7 or e.index==8 then
            if text=="" then
                ask("Town building ID, name or all.")
            else
                r.action,r.target,r.mode="apply",text,if e.index==7 then "add" else "remove"
            end
        else
            r.action="apply"
            r.target=text
            if e.index==4 and text~="." then
                local data=helpers.integers(text)
                if #data<1 or not helpers.placeable(data[1],data[2] or 0) then
                    invalid()
                    return
                end
                r.object,r.subtype=data[1],data[2] or 0
            end
        end
    elseif op=="commander" then
        add("Class and revival","commandClass")
        add("Level","commandLevel")
        add("Primary training","commandPower")
        add("Special ability","commandAbility")
        add("Equipment","commandGear")
        add("Back","roster")
    elseif op=="henchman" then
        add("Creature","henchUnit")
        add("Experience level","henchLevel")
        add("Stack experience","henchRank")
        add("Banner","henchBanner")
        add("Back","roster")
    elseif op=="commandGear" or op=="commandPower" or op=="commandLevel" or op=="commandClass"
        or op=="commandAbility" or op=="henchUnit" or op=="henchLevel" or op=="henchRank" or op=="henchBanner" then
        local prompts: {[string]:string}={
            commandGear="Slot (1-6) and item number (146-155). Item 0 clears the slot.",
            commandPower="Training track (1-6) and rank (0-5).",
            commandLevel="Commander level, 1-74.",
            commandClass="Class, 0-8. Use 9 to dismiss.",
            commandAbility="Toggle special ability 1-15.",
            henchUnit="Creature number, or 197 to dismiss.",
            henchLevel="Henchman level, 1-1000.",
            henchRank="Stack experience, 0-1000000.",
            henchBanner="Banner effect, 0-8. Use 9 to remove.",
        }
        local caps: {[string]:number}={commandLevel=74,commandClass=9,commandAbility=15,
            henchUnit=197,henchLevel=constants.maxHenchLevel,henchRank=1000000,henchBanner=9}
        if e.answer=="" then
            ask(prompts[op])
            return
        end
        if op=="commandGear" or op=="commandPower" then
            local parts=helpers.integers(e.answer)
            if #parts~=2 or parts[1]<1 or parts[1]>6 or
                (op=="commandPower" and parts[2]>5) or
                (op=="commandGear" and parts[2]~=0 and (parts[2]<146 or parts[2]>155)) then
                invalid()
                return
            end
            r.index,r.value=parts[1]-1,parts[2]
        else
            local v=value(caps[op])
            if not v or (v==0 and (op=="commandLevel" or op=="commandAbility" or op=="henchLevel")) then
                invalid()
                return
            end
            r.value=v
        end
        r.action,r.repeatMenu="apply",true
    elseif op=="experience" and string.find(string.lower(e.answer),"level") then
        local raw=string.match(string.lower(e.answer),"^%s*([%+%-=]?%d+)%s*levels?%s*$")
        if not raw then
            invalid()
            return
        end
        local absolute=raw:sub(1,1)=="="
        local delta=tonumber(if absolute then raw:sub(2) else raw) or 0
        local goal=delta+(if absolute then 0 else e.level)
        r.level,r.amount=helpers.level(goal,goal>e.level)
        r.action,r.command,r.repeatMenu="apply","levels",true
    elseif op=="coordinates" or op=="event" or op=="passability" or op=="fastBuild"
        or op=="scanner" or op=="chooseTool" or op=="multicast" or op=="damage"
        or op=="maxMachines" or op=="spellsAll" or op=="spellTable" or op=="limit"
        or op=="reset" or op=="clearSkills" then
        r.action="apply"
        r.repeatMenu=op=="maxMachines" or op=="spellsAll" or op=="spellTable" or op=="clearSkills"
    else
        menu.dialog(e,r)
        r.repeatMenu=r.action=="apply" and op~="owner"
    end
end

local function start(_: api.WorldReady,r: api.WorldReadyResult)
    r.trainer=true
end
return {onScreenInput=input,onEditDialog=dialog,onWorldReady=start}
