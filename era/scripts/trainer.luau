--!strict
--@option always
-- TrainerX, trainer.erm. The game shows the windows 550 and 551 and turns each
-- click into one of the commands below. An index of -1 is the button that asks
-- for a name or a number, any other the picture that was clicked.
local api=require("./api")
local helpers=require("./trainer_helpers")
local constants=require("./trainer_constants")
local engine=require("./wog_engine")
local say=require("./text_tx_trainer").say

local maxInt=2147483647
local primaryCap=require("./wog").maxPrimary
local bookId,scrollId=0,1
-- Kinds of dialog pictures.
local art,spellPicture,flag,experience,skillPicture,monster,manaPicture=8,9,10,17,20,21,35
local spyglass,bootsOfSpeed=53,98
local titansBolt=57
-- The first creature of each town, for a hero without a henchman (3202).
local recruits={0,14,28,42,56,70,84,98,118}
-- War machine creatures and their artifacts.
local machines: {[number]:number}={[146]=4,[147]=6,[148]=5}
local tools={"objMain","objMoveHero","objOwner","objDel","objAnyObj","objEventOff","objEventOn",
    "objBuildAll","objRemoveAll"}
-- Sounds for a new owner, by map object (4211).
local flagSounds: {[number]:string}={[98]="buildtwn.82m",[17]="Military.wav",[20]="Military.wav",
    [53]="flagmine.wav",[220]="flagmine.wav",[42]="flagmine.wav",[33]="Military.wav",[219]="Military.wav",[87]="Store.wav"}
local mills: {[number]:boolean}={[55]=true,[109]=true,[112]=true}

local function input(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if not e.down then return end
    -- WoG's option 903 stops the keys that open the trainer.
    local cheats = not engine.on(engine.option.noCheats)
    if e.screen == "battle" then
        if e.key == "F3" and e.localSide and cheats then
            r.action, r.entry, r.selection = "trainer", "battle", -1
        end
        return
    end
    if e.screen ~= "adventure" then return end
    if (e.key == "F2" or e.key == "F3" or e.key == "F6") and not cheats then return end
    if e.key == "F2" then
        r.entry = if e.alt then "roster" else "selectHero"
        r.selection = -1
    elseif e.key == "F6" then
        r.entry, r.selection = "tools", -1
    elseif e.key == "F3" then
        r.entry, r.selection = "scanner", -1
    elseif e.scanner and e.alt and (e.key == "digit" or e.key == "tilde") then
        r.entry = "chooseTool"
        r.selection = if e.digit <= 0 then constants.noTool else e.digit - 1
    elseif e.scanner and e.role == "map" then
        if e.device == "right" and not e.ctrl then
            r.entry, r.selection = "map", -1
        elseif e.device == "left" and e.alt then
            r.entry, r.selection = "map", e.tool
        else return end
    else return end
    r.action = "trainer"
end

-- A text without a leading number counts as 0.
local function number(text: string): number
    local digits=string.match(text,"^%s*([%+%-]?%d+)")
    return math.clamp(tonumber(digits or "0") or 0,-2147483648,maxInt)
end

-- Sums past 32 bits turn negative as in the original, and then count as 0.
local function wrap(value: number): number
    return (value+2147483648)%4294967296-2147483648
end

-- Two keys together count as a plain click.
local function click(e: api.EditDialog): string
    if e.ctrl and not e.alt and not e.shift then return "ctrl" end
    if e.shift and not e.alt and not e.ctrl then return "shift" end
    if e.alt and not e.ctrl and not e.shift then return "alt" end
    return "plain"
end

-- Ctrl adds, Shift takes away and Alt sets a fixed amount. A plain click asks.
local function stepped(e: api.EditDialog,now: number,step: number,fixed: number): number?
    local how=click(e)
    if how=="ctrl" then return wrap(now+step) end
    if how=="shift" then return now-step end
    if how=="alt" then return fixed end
    return nil
end

local function pickup(): string
    return "pickup0"..tostring(api.draw(1,6))..".wav"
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
    local function show(kind: number,id: number,name: string?,text: string?)
        local one=r.pictures[r.count]
        one.kind,one.id=kind,id
        if name then one.own,one.name,one.text=true,name,text or "" end
        r.count+=1
    end
    local function ask(title: string,prompt: string)
        r.action,r.title,r.prompt="text",title,prompt
    end
    local function leave()
        r.action="cancel"
    end
    local function tell(text: string)
        r.action,r.title="cancel",text
    end
    local function confirm(text: string,kind: number,id: number)
        r.action,r.title="confirm",text
        show(kind,id)
    end
    local function explain(text: string,kind: number,id: number,name: string?)
        r.action,r.title="popup",text
        show(kind,id,name)
    end
    -- An empty line or Esc closes the question without a change.
    local entered=e.asked or e.answer~=""
    local function typed(title: string,prompt: string): number?
        if not entered then
            ask(title,prompt)
            return nil
        elseif e.answer=="" then
            leave()
            return nil
        end
        return number(e.answer)
    end
    -- Asks for a name or a number until the game has looked it up.
    local function look(title: string,prompt: string,failure: string?): number?
        if e.found>=0 then return e.found end
        if e.found==-1 then
            if failure then tell(failure) else leave() end
        elseif not entered then ask(title,prompt)
        elseif e.answer=="" then leave()
        else r.action,r.target="find",e.answer end
        return nil
    end
    local function toggled(index: number,on: string,off: string)
        r.action,r.log="apply",true
        if e.flags[index] then r.notice=say(off)
        else r.notice,r.sound=say(on),"Military.wav" end
    end
    local how=click(e)
    r.index,r.command,r.back=e.index,op,"close"

    if op=="selectHero" then -- trainer.erm 32, 54
        r.back="close"
        if not e.asked then ask(say("trainer.titleMain"),say("trainer.legendMain"))
        else
            r.action,r.target="apply",e.answer
            r.failures[0]=say("trainer.wrongName")
        end
    elseif op=="report" then -- 576. The other indexes are words for the window.
        if e.index==0 then
            for i,key in {"hintMonQty","hintRank","magicSchool","acm.ss5","acm.ss19"} do
                r.labels[i-1]=say("trainer."..key)
            end
        elseif e.index==1 then
            r.title=say("trainer.cmdClass",{cmd=e.names[e.commander.faction]})
        else
            r.action,r.title=if e.popup then "popup" else "cancel",say("trainer.help")
            show(flag,e.owner)
            show(flag,e.owner)
        end
    elseif op=="levels" then -- 1379, arrows 1412. The hero gets it at the end, 340.
        if e.popup then
            explain(say("trainer.heroLvDesc",{lv=e.level}),experience,e.uses)
            return
        end
        local up,goal=e.index==1,e.level
        if e.index==1 then goal+=1
        elseif e.index==2 then goal-=1
        elseif e.index<0 then
            local quick=stepped(e,e.level,10,74)
            if quick then
                goal,up,r.sound=quick,how=="ctrl","button.wav"
            else
                local v=typed(say("trainer.titleHeroLv",{hero=e.subject}),
                    say("trainer.legendHeroLv",{maxLeg=74,maxExt=6424}))
                if not v then return end
                goal=math.clamp(v,1,6424)
            end
        end
        r.level,r.amount=helpers.level(goal,up)
        if r.level~=e.level or e.index==3 then r.action="apply" end
    elseif op=="clearSkills" then -- 1340
        if e.agreed<0 then
            confirm(say("trainer.heroLvReset",{hero=e.subject}),experience,0)
            show(api.draw(31,34),0)
            show(skillPicture,api.draw(0,27)*3+3)
        elseif e.agreed==1 then r.action,r.sound="apply","trn_quest.wav" end
    elseif op=="primary" then
        if e.popup then
            explain(say("trainer.basicPs",{hero=e.subject,ps=e.names[e.index]}),31+e.index,e.uses)
            return
        end
        r.mode="set"
        if e.index==4 then -- 1510
            if how=="plain" then return end
            r.value=if how=="alt" then primaryCap else 0
            if how=="ctrl" then r.mode,r.value="add",10 end
            for i=0,3 do
                local low=if i<2 then 0 else 1
                local new=math.clamp(r.value+(if how=="ctrl" then e.primary[i] else 0),low,primaryCap)
                if new~=e.primary[i] then r.sound="button.wav" end
            end
            r.action="apply"
            return
        end
        local now,low=e.primary[e.index],if e.index<2 then 0 else 1 -- 1610
        local v=stepped(e,now,10,primaryCap)
        if v then r.sound="button.wav"
        else
            local ps=e.names[e.index]
            v=typed(say("trainer.titlePs",{ps=ps,hero=e.subject}),
                say("trainer.legendPs",{ps=ps,min=low,max=primaryCap}))
        end
        if not v then return end
        r.value=math.clamp(v,low,primaryCap)
        r.action=if r.value~=now then "apply" else "cancel"
    elseif op=="skills" then
        if e.index<0 then -- 1099
            if how=="plain" then return end
            r.action,r.index="apply",-1
            r.mode=if how=="ctrl" then "add" else "set"
            r.value=if how=="ctrl" then 1 elseif how=="alt" then e.top else 0
            for i=0,27 do
                if (how=="shift" and e.skills[i]>0) or (how~="shift" and e.skills[i]<e.top) then
                    r.sound="NwHeroLv.wav"
                end
            end
            return
        end
        local skill=e.index -- 967
        local now=e.skills[skill]
        local quick=stepped(e,now,1,e.top)
        if not quick then
            local name=if e.top==5 then say("trainer.acm.ss"..tostring(skill)) else e.name
            r.title,r.value=say("trainer.titleSs",{ss=name,hero=e.subject}),e.top
            add(say("trainer.notLearned"),"skillTable",0)
            add(say("trainer.basic"),"skillTable",1)
            add(say("trainer.advanced"),"skillTable",2)
            add(say("trainer.expert"),"skillTable",3)
            if e.top==5 then
                add(say("acm.class_level_4"),"skillTable",4)
                add(say("acm.class_level_5"),"skillTable",5)
            end
            add(say("era.buttons.cancel"),"close")
            return
        end
        r.mode,r.value="set",math.clamp(quick,0,e.top)
        if r.value~=now then r.action,r.sound="apply","NwHeroLv.wav" end
    elseif op=="skillTable" then
        r.command,r.index="skills",e.found
        r.mode,r.value="set",e.index
        if e.found>=0 and e.index~=e.skills[e.found] then r.action,r.sound="apply","NwHeroLv.wav" end
    elseif op=="spells" then
        -- 0 to 3 are the pages, or the place of a spell with "found".
        if e.index>=4 then -- 873
            local learn=(e.index==4)~=e.shift
            if e.agreed<0 and not e.ctrl and not e.alt and not e.shift then
                if learn then confirm(say("trainer.learnAllSp",{hero=e.subject}),art,bookId)
                else confirm(say("trainer.forgetAllSp",{hero=e.subject}),spellPicture,61) end
                return
            end
            if e.agreed==0 then return end
            r.action,r.command,r.index,r.value="apply","spellsAll",-1,if learn then 1 else 0
            r.sound="openbook.wav"
            return
        end
        if how~="plain" and e.found~=titansBolt then -- 782
            r.action,r.command,r.value="apply","spellsAll",if how=="shift" then 0 else 1
            r.sound="button.wav"
            return
        end
        r.index=e.found
        if e.owned then
            r.action,r.mode,r.sound="apply","remove","button.wav"
        elseif e.book==0 and e.agreed<0 then
            confirm(say("trainer.heroArt",{artName=e.names[0],art=bookId,hero=e.subject}),art,bookId)
        else
            -- Without a book the hero still learns the spell.
            r.action,r.amount="apply",if e.agreed==1 then 1 else 0
            if e.agreed==1 then r.sound=pickup()
            elseif e.agreed<0 then r.sound="button.wav" end
        end
    elseif op=="movement" then -- 2444
        if e.popup then
            explain(say("trainer.currMovement",{hero=e.subject}),art,bootsOfSpeed,
                say("trainer.movePoints",{movement=e.movement}))
            return
        end
        local v=stepped(e,e.movement,10000,1000000)
        if not v then
            local tiles=typed(say("trainer.titleMovement",{hero=e.subject,movement=e.movement}),
                say("trainer.legendMovement"))
            if not tiles then return end
            v=if tiles==0 then 0 else wrap(e.movement+wrap(tiles*100))
        end
        r.value=math.clamp(v :: number,0,maxInt)
        if r.value~=e.movement then r.action,r.sound="apply","Horse29.wav" else leave() end
    elseif op=="mana" then -- 2491
        if e.popup then
            explain(say("trainer.currMana",{hero=e.subject}),manaPicture,e.mana)
            return
        end
        local v=stepped(e,e.mana,100,10000)
        if not v then
            local points=typed(say("trainer.titleMana",{hero=e.subject,mana=e.mana}),say("trainer.legendMana"))
            if not points then return end
            v=if points==0 then 0 else e.mana+points
        end
        -- Spell points are a 16-bit number (2491).
        r.value=math.max(0,((v :: number)+32768)%65536-32768)
        if r.value~=e.mana then r.action,r.sound="apply","star2.wav" else leave() end
    elseif op=="resources" then -- 1240
        local gold=e.index==6
        local v=stepped(e,e.stocks[e.index],if gold then 100000 else 100,if gold then 1000000 else 1000)
        if not v then
            local name=e.names[e.index]
            v=typed(say("trainer.titleRes",{qty=say(if e.index==5 then "trainer.many" else "trainer.much"),
                res=name,colour=e.color}),say("trainer.legendRes",{res=name}))
        end
        if not v then return end
        r.value=math.clamp(v,0,maxInt)
        if r.value~=e.stocks[e.index] then r.action,r.sound="apply","gold01.wav" else leave() end
    elseif op=="reveal" then -- 2535
        r.sound="Lighthouse.wav"
        if how=="ctrl" then
            if e.hero>=0 then r.action,r.value="apply",20 end
        elseif how=="shift" then r.action,r.command="apply","hide"
        elseif how=="alt" or e.agreed==1 then r.action="apply"
        elseif e.agreed<0 then 
            r.action,r.title="confirm",say("trainer.reveal",{colour=e.color})
            show(art,spyglass,"")
        end
    elseif op=="inspect" then -- 428, a click on the portrait
        r.action="apply"
        if how=="alt" then r.command,r.sound="limit","VIEW"
        elseif how=="shift" then r.command,r.sound="reset","VIEW"
        elseif e.hero<0 then leave()
        elseif how=="ctrl" then r.command,r.sound="center","Lighthouse.wav" end
    elseif op=="stack" then -- 2623
        local now=e.counts[e.index]
        local v=stepped(e,now,100,1000)
        if v then r.sound="button.wav"
        else v=typed(say("trainer.titleMonQty",{monName=e.names[e.index],mon=e.units[e.index]}),
                say("trainer.legendMonQty")) end
        if not v then return end
        r.value=math.clamp(v,0,maxInt)
        r.action=if r.value~=now then "apply" else "cancel"
    elseif op=="ranks" then -- 2574
        r.mode,r.value="add",1
        if how=="shift" then r.mode="remove"
        elseif how=="alt" then r.mode,r.value="set",11
        elseif how=="plain" then
            local v=typed(say("trainer.titleRank",{monName=e.names[e.index],mon=e.units[e.index]}),
                say("trainer.legendRank"))
            if not v then return end
            r.mode,r.value="set",math.clamp(v,0,11)
        end
        r.action,r.sound="apply","recruit.wav"
    elseif op=="henchUnit" then -- 3234. The stack stays in the army.
        local unit=e.units[e.index]
        if unit<0 or e.agreed==0 then return end
        if e.agreed<0 then
            confirm(say("trainer.henchChoice",{monName=e.name,mon=unit}),monster,unit)
        else r.action,r.value="apply",unit end
    elseif op=="troops" then -- table 1907, by number or name 2048
        local button=e.index<0
        if button then how="plain" end
        local unit=look(say("trainer.titleCustMon",{hero=e.subject}),
            say("trainer.legendCustMon",{max=196}),say("trainer.noMon"))
        if not unit then return end
        r.index=unit
        local machine=machines[unit]
        if machine then
            r.command,r.index="gear",machine
            if how=="ctrl" and not e.owned then r.action,r.value,r.sound="apply",1,pickup()
            elseif how=="shift" and e.owned then r.action,r.mode,r.sound="apply","remove",pickup()
            elseif how=="alt" and not e.owned then r.action,r.command,r.sound="apply","maxMachines",pickup()
            elseif how=="plain" then
                if e.owned then
                    tell(say("trainer.WMOwned",{mon=e.name,hero=e.subject}))
                    show(monster,unit)
                elseif e.agreed<0 then
                    confirm(say("trainer.heroArt",{artName=e.name,art=machine,hero=e.subject}),monster,unit)
                elseif e.agreed==1 then r.action,r.value,r.sound="apply",1,pickup() end
            end
        elseif how=="shift" then
            for i=0,6 do
                if e.units[i]==unit then r.action,r.mode,r.sound="apply","remove","button.wav" end
            end
        else
            local count=if button then nil else stepped(e,0,100,1000)
            if count then r.sound="button.wav"
            else count=typed(say("trainer.titleAddMon",{monName=e.name,mon=unit,hero=e.subject}),
                    say("trainer.legendAddMon")) end
            if not count then return end
            r.value=math.max(if button then 0 else 1,count)
            r.action=if r.value>0 then "apply" else "cancel"
        end
    elseif op=="gear" then -- table 2195, by number or name 2341
        local button=e.index<0
        if button then how="plain" end
        local item=look(say("trainer.titleCustArt",{hero=e.subject}),
            say("trainer.legendCustArt",{max=170}),say("trainer.noArt"))
        if not item then return end
        r.index=item
        local copies=if how=="alt" then 2 else 1
        if how=="shift" then
            if e.owned then
                r.action,r.mode,r.sound="apply","remove",pickup()
            end
        elseif how=="plain" and item==scrollId then
            r.back="scroll"
        elseif how=="plain" and not button and e.agreed~=1 then -- 2303
            if e.agreed==0 then return end
            if item==bookId and e.owned then
                tell(say("trainer.spellBookOwned",{hero=e.subject,art=e.name}))
                show(art,bookId)
            else confirm(say("trainer.heroArt",{artName=e.name,art=item,hero=e.subject}),art,item) end
        elseif item==scrollId then
            r.action,r.command="apply","scroll"
            r.index,r.value=api.draw(0,69),-1
            if copies==2 then r.value=api.draw(0,69) end
            r.sound=pickup()
        else
            if item==bookId and how~="plain" then
                -- The sound plays for a second book too.
                copies=if e.owned then 0 else 1
            end
            -- The description follows an item given by number or name only (1).
            -- Ctrl and Alt are silent when the backpack is full (0).
            r.action,r.value="apply",copies
            r.amount=if button then 1 elseif how=="plain" then 2 else 0
            r.sound=pickup()
        end
    elseif op=="scroll" then -- 2392
        local spell=look(say("trainer.titleScroll",{hero=e.subject}),
            say("trainer.legendScroll",{max=69}),say("trainer.noScroll"))
        if spell then r.action,r.index,r.value,r.sound="apply",spell,-1,pickup() end
    elseif op=="commander" then -- 2738
        local npc=e.commander
        if how=="shift" then
            if npc.status=="alive" then r.action,r.value,r.sound="apply",2,"recruit" end
        elseif (e.ctrl or e.alt) and not e.shift then
            if npc.status=="dead" then r.action,r.value,r.sound="apply",1,"recruit" end
        elseif npc.status~="alive" then
            r.action,r.value="apply",1
            r.notice=if npc.status=="dead" then say("trainer.cmdRevived")
                else say("trainer.cmdNew",{hero=e.subject})
        end
    elseif op=="commandClass" then
        if e.index~=e.commander.faction then
            r.action,r.value,r.sound="apply",e.index,"trn_quest.wav"
        end
    elseif op=="commandLevel" then -- 3132, applied at 3091 for an own hero only
        if e.popup then
            explain(say("trainer.cmdLvDesc",{lv=e.commander.level}),experience,e.commander.experience)
            return
        end
        local v=stepped(e,e.commander.level,10,1)
        if v then r.sound="button.wav"
        else v=typed(say("trainer.titleCmdLv",{hero=e.subject}),say("trainer.legendCmdLv",{max=74})) end
        if not v then return end
        r.value=math.clamp(v,1,74)
        r.action=if r.value~=e.commander.level then "apply" else "cancel"
    elseif op=="commandPower" then
        local now=e.commander.skills[e.index] -- 2905
        r.mode=if e.alt then "set" elseif e.shift then "remove" else "add"
        r.value=math.clamp(stepped(e,now,1,5) or now,0,5)
        if r.value~=now then r.action,r.sound="apply","button.wav" end
    elseif op=="commandGear" then -- 2954
        local same,empty
        for i=0,5 do
            local item=e.commander.equipment[i]
            if item==e.index then same=i elseif item<146 and not empty then empty=i end
        end
        if same then
            r.index,r.object=same,e.index
            r.amount=math.min(32767,e.commander.battles[same]+100)
            if how=="shift" or e.agreed==1 then r.object,r.amount=0,0
            elseif how=="alt" then
                if e.commander.battles[same]==32000 then return end
                r.amount=32000
            elseif how=="plain" then
                if e.agreed<0 then confirm(say("trainer.cmdRmvArt"),art,e.index) end
                return
            end
        elseif empty and how~="shift" then r.index,r.object=empty,e.index
        else return end
        r.action,r.sound="apply",pickup()
    elseif op=="victories" then -- 3018
        local item=e.commander.equipment[e.index]
        if item<146 then return end
        local v=typed(say("trainer.cmdTitleArt",{victory=e.commander.battles[e.index],art=e.names[item-146]}),
            say("trainer.cmdLegendArt"))
        if not v then return end
        r.action,r.command="apply","commandGear"
        r.object,r.amount=item,math.clamp(v,0,32767)
    elseif op=="henchman" then -- 3202
        local n1=e.henchman
        if n1.status~="active" then
            r.action,r.command,r.back="apply","henchUnit","henchman"
            if n1.status=="dead" then
                r.value,r.notice=n1.unit,say("trainer.henchRevived")
            else
                r.value=recruits[e.faction+1]
                r.notice=say("trainer.henchNew",{hero=e.subject})
                show(monster,r.value)
            end
            return
        end
        local v=typed(say("trainer.titleHenchExp",{exp=n1.experience}),say("trainer.legendHenchExp"))
        if not v then return end
        r.action="apply"
        r.value=if v==0 then 0 else math.max(0,wrap(n1.experience+math.clamp(v,-2000000000,2000000000)))
    elseif op=="tools" then -- 4425
        local function row(item: number,key: string,command: typeof(e.command),on: boolean?)
            local suffix=if on==nil then "" elseif on then "On" else "Off"
            add(say("trainer."..key..suffix),command)
            show(art,item,say("trainer."..key..suffix),say("trainer."..key.."Desc"..suffix))
        end
        row(if e.flags[0] then 52 else 8,"addCoord","coordinates",e.flags[0])
        row(if e.flags[1] then spyglass else 14,"addEvents","event",e.flags[1])
        row(if e.flags[2] then 65 else 63,"addPassability","passability",e.flags[2])
        row(if e.flags[3] then 49 else 84,"addBuilder","fastBuild",e.flags[3])
        row(85,"addDate","day")
        r.action,r.title="pick",say("trainer.titleAdd")
    elseif op=="coordinates" then
        r.back="tools"
        toggled(0,"trainer.addCoordOn","trainer.addCoordOff")
    elseif op=="event" then
        r.back="tools"
        toggled(1,"trainer.addEventsOn","trainer.addEventsOff")
    elseif op=="passability" then
        r.back="tools"
        toggled(2,"trainer.addPassabilityOn","trainer.addPassabilityOff")
    elseif op=="fastBuild" then
        r.back="tools"
        toggled(3,"trainer.addBuilderOn","trainer.addBuilderOff")
    elseif op=="day" then -- 4603
        r.back="tools"
        if not typed(say("trainer.titleDate"),say("trainer.legendDate")) then return end
        local data=helpers.integers(e.answer)
        if #data==0 then return end
        r.month=math.clamp(data[1],1,65535)
        r.week=math.clamp(data[2] or 1,1,4)
        r.day=math.clamp(data[3] or 1,1,7)
        r.action="apply"
    elseif op=="scanner" then -- 3807
        r.back="close"
        toggled(4,"trainer.objOn","trainer.objOff")
    elseif op=="chooseTool" then -- 3832
        r.back,r.action,r.log="close","apply",true
        local label
        if e.index==1 then label=say("trainer.objMoveHeroAlt")
        elseif e.index==2 then
            label=say("trainer.objOwnerAlt",{owner=if e.recipient==8 then say("trainer.none") else e.names[e.recipient]})
        elseif e.index==constants.noTool then label=say("trainer.disableAltClick")
        else label=say("trainer."..tools[e.index+1]) end
        r.notice=say("trainer.objScanner")..label
    elseif op=="map" then
        r.back="close"
        if e.index<0 then -- 3884
            r.title,r.value=say("trainer.objTitle"),e.tool
            for i=0,constants.noTool do
                add(if i==constants.noTool then say("era.buttons.cancel") else say("trainer."..tools[i+1]),"map",i)
            end
            return
        end
        local object=e.object
        if e.index==0 then r.action="apply" -- 4002
        elseif e.index==1 then -- 4065
            r.failures[0]=say("trainer.wrongName")
            r.failures[1]=say("trainer.objTelptNoHero")
            r.failures[2]=say("trainer.objTelptInvalidHero")
            if e.alt and e.current>=0 and not e.asked then r.action,r.value="apply",1
            elseif not e.asked then ask(say("trainer.titleMoveHero"),say("trainer.legendMoveHero"))
            else r.action,r.target="apply",e.answer end
        elseif e.index==2 then -- 4135
            local mill=mills[object]
            if (mill and not e.mills) or not (mill or object==34 or flagSounds[object]) then return end
            if e.alt then
                r.command,r.index,r.value="map",2,e.recipient
                if e.holder~=e.recipient then
                    r.action="apply"
                    r.sound=if object==34 then (if e.recipient==8 then "killfade.wav" else "NwHeroLv.82m")
                        else flagSounds[object] or ""
                end
                return
            end
            local key=if object==34 then "trainer.titleOwnerHero" else "trainer.titleOwner"
            r.title,r.value=say(key,{object=e.name}),e.recipient
            for i=0,7 do add(e.names[i],"owner",i) end
            add(say(if object==34 then "trainer.noOwnerHero" else "trainer.none"),"owner",8)
            add(say("era.buttons.cancel"),"close")
        elseif e.index==3 then -- 3907
            if object==0 or object==3 or object==26 then return end
            r.action="apply"
            if object~=8 then r.sound="killfade.wav" end
        elseif e.index==4 then -- 4265
            if object~=0 and object~=3 then return end
            r.failures[0],r.sound=say("trainer.tooManyObj"),"telptin.wav"
            if e.alt or (e.asked and e.answer=="") then r.action,r.target="apply","."
            elseif not e.asked then ask(say("trainer.titleAnyObj"),say("trainer.legendAnyObj"))
            else
                local data=helpers.integers(e.answer)
                if #data<1 or not helpers.placeable(data[1],data[2] or 0) then
                    tell(say("trainer.notSupportedObj"))
                    return
                end
                r.action,r.object,r.subtype="apply",data[1],data[2] or 0
            end
        elseif e.index~=constants.noTool then
            r.action="apply"
            r.sound=if e.index>=7 then "BUILDTWN.wav" else "trn_quest.wav"
        end
    elseif op=="owner" then
        r.back="close"
        if e.index==e.holder then return end
        r.action,r.command,r.index,r.value="apply","map",2,e.index
        r.sound=if e.object==34 then (if e.index==8 then "killfade.wav" else "NwHeroLv.82m")
            else flagSounds[e.object] or ""
    elseif op=="battle" then -- 4661
        -- The names stand below the artifacts, whose own texts stay for a right
        -- click.
        local cast=say(if e.flags[5] then "trainer.addCastOn" else "trainer.addCastOff")
        add(cast,"multicast")
        show(art,if e.flags[5] then 93 else 126,cast)
        add(say("trainer.addWinBattle"),"damage")
        show(art,128,say("trainer.addWinBattle"))
        r.action,r.title="pick",say("trainer.titleAdd")
    elseif op=="multicast" then
        r.back="battle"
        toggled(5,"trainer.addCastOn","trainer.addCastOff")
    elseif op=="damage" then
        r.back,r.action="close","apply"
    end
end

local function start(_: api.WorldReady,r: api.WorldReadyResult)
    r.trainer=true
end
return {onScreenCommand=api.at(350, input),onEditDialog=dialog,onWorldReady=start}
