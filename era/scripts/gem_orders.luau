--!strict
-- Alt + W to wait. Alt + D or Alt + Space to defend.
local api=require("./api")
local keys=require("./keys")
local core=require("./gem_core")
local arrowTower=require("./ids").creature.arrowTowers

local function screen(e:api.ScreenInput,r:api.ScreenInputResult)
    if not e.localSide or not e.down or not e.alt then return end
    local key=if e.device=="keyboard" then e.key else 0
    if key==keys.W or e.device=="left" and e.widget==2009 then
        r.action="waitAll"
    elseif key==keys.D or key==keys.SPACE or e.device=="left" and e.widget==2010 then
        r.action="defendAll"
    end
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
    end
end
return {onScreenInput=screen,onGroupOrder=order}
