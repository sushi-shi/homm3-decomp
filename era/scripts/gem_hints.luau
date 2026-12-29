--!strict
-- Known adventure objects. The host withholds undiscovered offers.
local api=require("./api")
local core=require("./gem_core")
local funcs=require("./gem_functions")
local obj=require("./ids").object

local function market(e:api.ObjectPreview,r:api.ObjectPreviewResult)
    local list={}
    for i=0,6 do
        local item=e.items[i]
        if item.label=="" then continue end
        table.insert(list,string.format("%.35s   %d / %d / %d",item.label,
            funcs.price(item.cost,0),funcs.price(item.cost,5),funcs.price(item.cost,6)))
    end
    if not e.popup then
        r.text=" (Available artifacts: "..tostring(#list)..")"
    else
        r.text="{Black Market}\nWood or ore / rare resource / gold\n\n"..(
            if #list==0 then "Sold out" else table.concat(list,"\n"))
    end
end
local function info(e:api.ObjectPreview,r:api.ObjectPreviewResult)
    if not e.seen or not core.enabled(e.options,core.flag.adventure) then return end
    if e.object==obj.blackMarket then
        market(e,r)
    elseif not e.popup then return
    elseif e.object==obj.refugeeCamp and e.quantity>=0 then
        r.creature=e.subtype
        r.text="{Refugee Camp}\n"..tostring(e.quantity).." "..e.title
    elseif e.object==obj.university and e.hero then
        local list={}
        for i=0,3 do
            if e.items[i].label~="" then table.insert(list,e.items[i].label) end
        end
        r.text="{University}\n\n"..table.concat(list,"\n")
    elseif e.available and funcs.bank(e.object,e.subtype)>=0 then
        r.guards=true
    end
end
local primary={"Attack","Defense","Spell Power","Knowledge"}
local function details(e:api.ArtifactDetails,r:api.ArtifactDetailsResult)
    if core.enabled(e.options,core.flag.skills) then
        local stats={}
        for i=0,3 do
            local value=e.bonuses[i]
            if value~=0 then table.insert(stats,string.format("%s %+d",primary[i+1],value)) end
        end
        r.skills=table.concat(stats,", ")
    end
    r.list=(e.component or e.assembled) and core.enabled(e.options,core.flag.parts)
end
return {onObjectPreview=info,onArtifactDetails=details}
