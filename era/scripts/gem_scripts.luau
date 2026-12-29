--!strict
-- GEM's map, town and combat shortcuts.
local api=require("./api")
local core=require("./gem_core")
local gem=require("./gem_functions")
local add=gem.button
local keys=require("./keys")
local april=require("./gem_april")
local unit=require("./ids").creature

local function screen(e:api.ScreenInput,r:api.ScreenInputResult)
    if not e.down then return end
    if e.screen=="adventure" then
        if e.device=="keyboard" and e.ctrl and e.key==keys.L then r.action="load"
        elseif e.widget==0 and e.device=="right" and e.alt and e.hero>=0 then r.action="route"
        elseif e.widget==0 and e.device=="left" and e.shift and not e.ctrl then
            r.action=if e.alt then "dismissHero" else "selectHero"
        end
    elseif e.device=="right" and e.screen=="hero" then
        if e.ctrl and e.widget>=68 and e.widget<=74 then r.action="banner"
        elseif e.widget==8000 then r.notice,r.consume="Click to open the backpack.",true
        elseif e.widget==128 then r.notice,r.consume="Click to open the quest log.",true end
    elseif e.device=="right" and e.screen=="battle" then
        if e.general>0 and core.enabled(e.enhancements,if e.friendly then core.flag.ally else core.flag.enemy) then
            r.action="general"
        elseif e.widget==2001 and e.localSide then r.action="surrender" end
    elseif e.screen=="town" and e.heldA and e.device=="left" and core.enabled(e.enhancements,core.flag.upgrade) then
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
local function panel(e:api.PanelInfo,r:api.PanelInfoResult)
    if e.kind=="date" then
        r.message=gem.clock(e.hour,e.minute,e.second,e.battery)
    elseif e.kind=="route" then
        if e.cost<=0 then r.message=e.name.." cannot reach this tile."
        else
            local rest=e.available-e.cost
            local status=if rest>=0 then tostring(rest).." movement points left today."
                else tostring(-rest).." movement points beyond today's limit."
            r.message=e.name.." needs "..tostring(e.cost).." movement points.\n\n"..status
        end
    else
        r.message="Available gold  "..tostring(e.available)
        if e.cost>=0 then r.message..="\n\nSurrender cost  "..tostring(e.cost) end
    end
end

-- GEM changes the area-damage rank abilities into expert mass curses.
-- The Hell Steed casts after striking, the other stacks before.
local function effect(e:api.RankEffect,r:api.RankEffectResult)
    local id=e.creature
    if id==unit.cyclops or id==unit.cyclopsKing then
        r.melee=e.rank>=4
    elseif id==unit.lich or id==unit.powerLich or id==unit.nightmare then
        r.cast,r.chance="sorrow",5*e.rank
    elseif id==unit.magog or id==unit.hellSteed then
        r.cast,r.chance,r.after="curse",5*e.rank,id==unit.hellSteed
    end
end

local function walk(e:api.StackWalk,r:api.StackWalkResult)
    if e.wide and e.start==e.goal then r.cancel=true end
end
return {onFestival=april.offer,onFestivalMix=april.mix,onFestivalAction=april.action,
    onPanelInfo=panel,onRankEffect=effect,onStackWalk=walk,onScreenInput=screen,onTownMenu=menu,onTownCommand=command,onUpgradeSelection=selection}
