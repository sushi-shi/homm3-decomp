--!strict
--@library
-- The smith and enchanter use the same template, WM_Upg_d.txt (30448–31379).
local api = require("./api")
local ui = require("./window")
local button = require("./gem_functions").button
local shop = require("./ac_workshop")
local upgrades = require("./ac_workshop_data")
local skills = require("./ac_skills")
local say = require("./text_ac_advanced_classes_skills").say
local tags = require("./text").tags

type Command = api.TownCommand
type Result = api.TownCommandResult
type View = api.WindowResult
local Master, Page, Chosen, Bought, Switch, Seen = 0, 1, 2, 3, 4, 5

local function dialog(key: string, values: {[string]: string|number}?): string
    return tags(say("AC_Warmachine.dlg."..key,values))
end

local function voice(e: Command, master: number, line: number): string
    local town = say("AC_Warmachine.dlg.townSounds."..e.city.faction)
    return town..(if master==1 then "_MS_0" else "_WS_0")..line..".wav"
end

local function title(id: number): string
    return tags(say("AC_Warmachine.upgrades."..id..".name",{level=""}))
end

-- Grid and purchase use the same offer. The right panel can keep its
-- selection across tab changes, so the upgrade itself determines the machine.
local green, yellow, red, gray = 0, 1, 2, 3
local open, complete, forbidden, dear = -1, 0, 1, 2

local function quote(e: Command, id: number): (number, number, string?, boolean)
    local wanted = e.plan.levels[id]+1
    if wanted>3 then return yellow,complete,"errors.alreadyBought",false end
    local page, worn = (id%12)//3, e.leader.worn
    local present = if page==3 then worn[4] and worn[5] and worn[6] else worn[4+page]
    if not present then return red,forbidden,"errors.missedMachines."..page,false end
    if wanted==3 then
        local first = 12*(id//12)
        for i=first,first+11 do
            if e.plan.levels[i]==3 then return gray,forbidden,"errors.cantExpertise",true end
        end
    end
    local offer, ss = upgrades[id][wanted], e.leader.career.skills
    if not shop.trained(ss,offer.skills) then return red,forbidden,"errors.cantLearn",true end
    if wanted==3 then
        local known = 0
        for i=0,27 do if ss[i]>0 then known+=1 end end
        if known>10 then return red,forbidden,"errors.cantAdvance",false end
    end
    for i,amount in offer.price do
        if amount>e.wallet.resources[i-1] then return red,dear,"errors.cantAfford",true end
    end
    return green,open,nil,false
end

local function grid(e: Command, v: View)
    local master, page = v.values[Master], v.values[Page]
    for i=0,2 do
        local id = 12*master+3*page+i
        local shade, sign = quote(e,id)
        ui.frame(v,1+i,3*page+i)
        ui.text(v,4+i,title(id))
        ui.frame(v,7+i,shade)
        ui.text(v,10+i,dialog("level",{level=e.plan.levels[id]}))
        ui.visible(v,13+i,sign>=0)
        if sign>=0 then ui.frame(v,13+i,sign) end
        local missing = if page==3 or page==i then tags("{~r}0}") else "0"
        ui.text(v,60+i,if e.leader.worn[4+i] then "1" else missing)
    end
end

local function icon(v: View, item: number, name: string, frame: number)
    ui.sprite(v,item,name)
    ui.frame(v,item,frame)
end

-- 31164. The enchanter puts names beside the pictures in a zigzag.
local function enchanter(v: View)
    icon(v,103,"enchant.def",0)
    icon(v,104,"upgrsmth.def",0)
    icon(v,30722,"enchmage.def",0)
    icon(v,30723,"enchmage.def",0)
    ui.move(v,30723,450,410)
    icon(v,41,"wm_ench.def",0)
    ui.place(v,41,570,120,82,76)
    local ys = {192,282,390}
    for i,x in {320,446,260} do
        local x0, y0 = x+(if i==2 then -90 else 90)-6, ys[i]+13
        icon(v,i,"wm_ench.def",0)
        ui.place(v,i,x,ys[i],82,76)
        ui.move(v,6+i,x0,y0)
        ui.move(v,3+i,x0+2,y0+4)
        ui.move(v,9+i,x0+2,y0+46)
        ui.move(v,12+i,x0+74,y0+46)
    end
end

local function layout(e: Command, v: View)
    local master = v.values[Master]
    if master==1 then enchanter(v) end
    v.sound="Enter.wav"
    ui.picture(v,0,"dl_wm_"..master..".pcx")
    ui.frame(v,50,master)
    for i=51,52 do ui.text(v,i,dialog("types."..master..".header")) end
    for i=0,3 do ui.text(v,23+i,dialog("machines."..i)) end
    ui.text(v,27,dialog("types."..master..".other"))
    ui.text(v,28,dialog("exit"))
    for i=37,49 do ui.visible(v,i,false) end
    grid(e,v)
end

-- 30623 and 30896. Required skills share the 200 pixels below the price.
local function selection(e: Command, v: View, afterPurchase: boolean)
    local id = v.values[Chosen]
    local level = e.plan.levels[id]
    local shade, _, reason = quote(e,id)
    local wanted = math.min(3,level+1)
    local offer = upgrades[id][wanted]
    v.values[Seen]=level
    ui.text(v,49,if level==3 then dialog("maximum") elseif reason then dialog(reason)
        else dialog("ask",{from=level,to=wanted}))
    ui.frame(v,43,shade)
    -- The last purchase leaves the price and requirements on screen.
    if afterPurchase and level==3 then return end
    for i=37,49 do ui.visible(v,i,true) end
    ui.frame(v,41,id%12)
    ui.text(v,42,title(id))
    ui.text(v,48,dialog("level",{level=wanted}))

    local values: {[string]: string|number}={}
    local n = #offer.skills
    local space = (200-44*n)//(n+1)
    for i=0,2 do ui.visible(v,45+i,i<n) end
    for i,need in offer.skills do
        local name,rank = skills.name(need[1]), say("AC_Warmachine.dlg.skillLevels."..need[2])
        if e.leader.career.skills[need[1]]<need[2] then
            name,rank="{~r}"..(string.match(name,"^{([^{}]*)") or name).."}","{~r}"..rank.."}"
        end
        values["skillName"..(i-1)],values["skillLevel"..(i-1)]=name,rank
        icon(v,44+i,e.skillSheet,3*need[1]+2+need[2])
        ui.move(v,44+i,565+space+(i-1)*(space+44),306)
    end
    ui.text(v,40,dialog("requirements."..n,values))

    local price: {string}={}
    for i,amount in offer.price do
        if amount>0 then
            local short = amount>e.wallet.resources[i-1]
            table.insert(price,(if short then tags("{~r}"..amount.."}") else tostring(amount))
                ..api.picture("smalres.def",0,i-1))
        end
    end
    ui.text(v,44,if #price>0 then table.concat(price,", ")..". " else "")
end

local function buy(e: Command, r: Result)
    local v = r.view
    local id = v.values[Chosen]
    if id<0 then return ui.message(v,dialog("errors.noUpgrade")) end
    local level = e.plan.levels[id]
    if level~=v.values[Seen] then
        -- A changed rank means a different offer. Wait for another click.
        selection(e,v,false)
        return grid(e,v)
    end
    local _,_,reason,refused = quote(e,id)
    if reason then
        if refused then v.sound=voice(e,v.values[Master],2) end
        return ui.message(v,dialog(reason))
    end
    r.upgrade.index,r.upgrade.expected,r.upgrade.rank=id,level,level+1
    for i,amount in upgrades[id][level+1].price do r.payment.change[i-1]=-amount end
end

local function help(e: Command, v: View)
    local input = e.input
    local item, id = input.item, v.values[Chosen]
    if item>=1 and item<=15 then
        local target = 12*v.values[Master]+3*v.values[Page]+(item-1)%3
        ui.popup(v,shop.describe(target,math.max(1,e.plan.levels[target])))
        if input.action=="press" and target~=id then v.mark=target+1 end
    elseif id>=0 then
        local wanted = math.min(3,e.plan.levels[id]+1)
        if item==41 or item==42 or item==48 then
            ui.popup(v,shop.describe(id,wanted))
        elseif item>=45 and item<=47 then
            local need = upgrades[id][wanted].skills[item-44]
            if need then
                ui.popup(v,tags(skills.about(need[1],need[2])))
                v.box.pictures[0].kind,v.box.pictures[0].number=20,3*need[1]+2+need[2]
            end
        end
    end
end

local function enter(r: Result, master: number)
    local state = r.view.values
    r.action,r.view.next="panel","workshop"
    state[Master],state[Page],state[Chosen]=master,0,-1
    state[Bought],state[Switch],state[Seen]=0,0,-1
end

local guildTop, market, smith, grail = 4, 14, 16, 26

local function hasHall(e: Command): boolean
    return e.built[10] or e.built[11] or e.built[12] or e.built[13]
end

-- WoG checks the demolition request after the masters finish. The Grail
-- and the seven base dwellings require the guild to remain standing.
local function resume(e: Command): boolean
    if e.origin~="building" or not e.demolition then return false end
    if e.building==smith then return true end
    if e.building<0 or e.building>guildTop or e.built[grail] then return false end
    for i=30,36 do
        if e.built[i] then return false end
    end
    return true
end

local function command(e: Command, r: Result)
    if (e.origin~="building" and e.origin~="menu") or e.city.visiting<0 or e.city.visiting~=e.leader.hero then return end
    local v, input = r.view, e.input
    local state = v.values
    if e.step=="start" then
        if e.origin=="building" then
            if e.building==market then
                r.action="timeMarket"
                return
            end
            if e.demolition and not hasHall(e) then return end
            if e.building==smith then enter(r,0)
            elseif e.building>=0 and e.building<=guildTop then enter(r,1)
            else return end
        elseif e.key=="ac.smith" then enter(r,0)
        elseif e.key=="ac.enchanter" then enter(r,1)
        elseif e.key=="ac.time" then
            r.action="timeMarket"
            return
        else return end
        v.sound=voice(e,state[Master],1)
    elseif e.step=="closed" then
        v.sound=voice(e,state[Master],if state[Bought]==1 then 4 else 3)
        if state[Switch]==1 then enter(r,1-state[Master])
        else r.resumeDemolition=resume(e) end
    elseif e.step=="purchased" then
        v.sound=if state[Master]==1 then "Enchant Item.wav" else "fixit.wav"
        state[Bought]=1
        selection(e,v,true)
        grid(e,v)
    elseif input.action=="open" then
        layout(e,v)
    elseif input.action=="press" or input.action=="right" then
        help(e,v)
    elseif input.action=="answer" and input.mark>0 and input.mark<=24 then
        -- The left button selects after the description closes.
        state[Chosen]=input.mark-1
        v.sound="button.wav"
        selection(e,v,false)
    elseif input.action=="release" then
        local item = input.item
        if item>=100 and item<=103 and state[Page]~=item-100 then
            state[Page]=item-100
            grid(e,v)
        elseif item==30722 or item==30723 then
            buy(e,r)
        elseif item==30720 or item==30721 or item==104 then
            state[Switch]=if item==104 then 1 else 0
            v.close="accept"
        end
    end
end

-- 30502. The Game Enhancement Mod's town menu.
local function menu(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen~="townMenu" or e.city.visiting<0 or e.room<3 then return end
    for i=0,1 do
        local name="AC_Warmachine.dlg.types."..i..".button."
        local hint=say(name.."hint")
        local key=if i==0 then "ac.smith" else "ac.enchanter"
        button(r,key,say(name.."name"),46,40,say(name.."text"),hint,hint)
    end
    local details=say("AC_Misc.Time_Market_GEM_button_desc")
    button(r,"ac.time","avxmktt0.def",64,64,say("AC_Misc.Time_Market_GEM_button"),details,details)
end

return {menu=menu,command=command}
