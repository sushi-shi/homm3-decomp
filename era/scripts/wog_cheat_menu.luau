--!strict
--@setting 1
-- WoG 77. Single-player only. The game passes native widget IDs (the
-- adventure grid is 0, not the ERM receiver's synthetic 37).
local api = require("./api")
local menu = require("./editing")

local function input(e: api.ScreenInput, r: api.ScreenInputResult, setting: number)
    if not e.down or e.device=="keyboard" or (e.scanner and e.widget==0) then return end
    local active=if e.cheatMode==0 then setting~=0 else e.cheatMode>0
    local w=e.widget
    r.clicks=0
    if e.screen=="adventure" and w==1 then
        if e.alt and not e.ctrl and e.device=="left" then
            r.consume=true
            if e.clicks<2 then
                r.clicks=e.clicks+1
                return
            end
            r.entry,r.selection="toggle",if active then 1 else 0
        elseif active and (e.shift or (e.ctrl and e.alt)) then
            r.entry=if e.shift then "reveal" else "hide"
        else return end
    elseif not active or not e.alt or e.device~="left" then return
    elseif e.screen=="adventure" then
        if w==0 then r.entry,r.selection="hero",-1
        elseif w>=39 and w<=43 then r.entry,r.selection="hero",w-39
        elseif w>=15 and w<=19 then r.entry,r.selection="hero",w-15
        elseif w>=32 and w<=36 then r.entry,r.selection="town",w-32
        else return end
    elseif e.screen=="hero" and e.hero>=0 then
        r.selection=-1
        if w==19 then r.entry="spells"
        elseif w>=2 and w<=44 then r.entry="gear"
        elseif w>=68 and w<=74 then r.entry,r.selection="slot",w-68
        elseif w==117 then r.entry="luck"
        elseif w==116 then r.entry="morale"
        elseif w==109 or w==113 or w==120 then r.entry="mana"
        elseif w==108 or w==112 or w==119 then r.entry="experience"
        elseif w>=46 and w<=53 then r.entry,r.selection="primary",(w-46)%4
        elseif w>=103 and w<=106 then r.entry,r.selection="primary",w-103
        elseif e.x>=77 and e.x<=362 and e.y>=283 and e.y<=470 then r.entry="skills"
        else return end
    else return end
    r.action="edit"
end

local function dialog(e: api.EditDialog, r: api.EditDialogResult)
    if not e.trainer then menu.dialog(e,r) end
end

return {onScreenInput=input,onEditDialog=dialog}
