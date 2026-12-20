--!strict
-- GEM's map, town and combat shortcuts.
local api=require("./api")
local core=require("./gem_core")
local add=require("./gem_functions").button

local function screen(e:api.ScreenInput,r:api.ScreenInputResult)
    if e.screen=="town" and e.down and e.heldA and e.device=="left" and core.enabled(e.enhancements,core.flag.upgrade) then
        local id=e.widget
        if id==123 or id==125 or id>=115 and id<=121 or id>=140 and id<=146 then
            r.action="upgrade"
        end
    end
end
local function menu(e:api.TownMenu,r:api.TownMenuResult)
    if core.enabled(e.city.options,core.flag.upgrade) then
        add(r,"gem.upgrade","Upgrade all troops","Price upgrades for the garrison and visiting hero. Confirm the full cost before buying.")
    end
end
local function command(e:api.TownCommand,r:api.TownCommandResult)
    if e.key=="gem.upgrade" then r.action="upgrade" end
end

local function selection(e:api.UpgradeSelection,r:api.UpgradeSelectionResult)
    r.focus,r.missing=-1,-1
    if not core.enabled(e.options,core.flag.upgrade) then return end
    local low,high=0,13
    local id=e.widget
    if not e.all then
        if id==123 then high=6
        elseif id==125 then low=7
        elseif id>=115 and id<=121 then low,high=id-115,id-115
        elseif id>=140 and id<=146 then low,high=id-133,id-133
        else return end
    end
    local rows=0
    local cost=table.create(7,0)
    for i=low,high do
        local a=e.units[i]
        if a.count<=0 or a.target<0 or a.source==a.target then continue end
        for j=0,6 do cost[j+1]+=a.price[j] end
        r.selected[i]=true
        rows+=1
        r.focus=i
    end
    if rows==0 then return end
    if rows>1 then r.focus=-1 end
    for i=0,6 do
        if e.wallet[i]<cost[i+1] then
            r.missing=i
            r.title="Insufficient resources"
            return
        end
    end
    r.allowed=true
    r.title=if rows==1 then "Upgrade this stack?" else "Upgrade "..tostring(rows).." stacks?"
end
return {onScreenInput=screen,onTownMenu=menu,onTownCommand=command,onUpgradeSelection=selection}
