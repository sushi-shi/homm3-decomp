--!strict
--@option always
-- Alt + W to wait. Alt + D or Alt + Space to defend. Two small buttons on Wait and
-- on Defend do the same.
local api=require("./api")
local core=require("./gem_core")
local say=require("./text_gem_protection_by_all_units_in_battle").say
local words=require("./text_buttons").say
local arrowTower=require("./ids").creature.arrowTowers

local function screen(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen ~= "battle" or not e.localSide then return end
    if e.device == "left" and not e.down then
        if e.button == "gem_allwait" then r.action, r.order = "order", "wait"
        elseif e.button == "gem_alldefend" then r.action, r.order = "order", "defend" end
    elseif e.device == "keyboard" and e.down and e.alt then
        if e.key == "W" then r.action, r.order = "order", "wait"
        elseif e.key == "D" or e.key == "space" then r.action, r.order = "order", "defend" end
    end
end
local function buttons(e:api.ScreenControls,r:api.ScreenControlsResult)
    if e.screen~="battle" then return end
    local function add(name:string,x:number,help:string)
        local one=r.items[r.count]
        one.name,one.sprite,one.hint,one.help=name,"b_allwait.def",help,help
        one.x,one.y,one.width,one.height=x,6,12,12
        r.count+=1
    end
    add("gem_allwait",735,words("gem.battle.AllwaitDescr"))
    add("gem_alldefend",782,words("gem.battle.AlldefDescr"))
end
local function order(e:api.GroupOrder,r:api.GroupOrderResult)
    local waiting=e.command=="wait"
    if waiting and e.phase then
        r.order="cancel"
        return
    end
    if e.opposing then
        r.order=if core.enabled(e.options,core.flag.controlled) then "cancel" else "skip"
    elseif not e.human or not e.controlled or e.unit==arrowTower or waiting and e.waited
       or not e.begin and e.siege and core.enabled(e.options,core.flag.skipSiege) then
        r.order=if e.begin then "cancel" else "skip"
    else
        r.order="issue"
        if e.begin and e.versus then
            r.question=say(if waiting then "gem.battle.Confirm1" else "gem.battle.Confirm2")
        end
    end
end
return {onScreenControls=buttons,onScreenCommand=screen,onGroupOrder=order}
