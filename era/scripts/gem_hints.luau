--!strict
--@option always
-- Known adventure objects. The host withholds undiscovered offers.
local api=require("./api")
local core=require("./gem_core")
local funcs=require("./gem_functions")
local obj=require("./ids").object
local say=require("./text_gem_gem_extra_hints").say
local w=require("./window")

-- Window 510 (132-190): the artifacts of a market. "values" holds the seven
-- artifacts and what they cost in gold. A sold one leaves its price box empty.
local function window(e:api.Window,r:api.WindowResult)
    if e.window~="market" or e.action~="open" then return end
    w.text(r,36,w.object(obj.blackMarket))
    w.text(r,37,w.general(169))
    for i=0,6 do
        local item,artifact,cost=i*5+1,e.values[i],e.values[7+i]
        if artifact>=0 then
            w.frame(r,item,artifact)
            w.text(r,item+2,funcs.price(cost,0))
            w.text(r,item+3,funcs.price(cost,5))
            w.text(r,item+4,funcs.price(cost,6))
        else
            w.visible(r,item,false)
        end
    end
end

-- gem_extra_hints.erm always previews known objects. The saved
-- gem_adventureMapObjectHints option controls Alt labels in era_map_names.cpp.
local function info(e:api.AdventureLook,r:api.AdventureLookResult)
    if (e.phase~="popup" and e.phase~="hover") or not e.seen then return end
    if e.object==obj.blackMarket then
        if e.popup then
            r.show="market"
            return
        end
        local count=0
        for i=0,6 do if e.items[i].label~="" then count+=1 end end
        r.text=(if e.map then "\n" else "")..say("gem.map.7",{number=count})
    elseif not e.popup then return
    elseif e.object==obj.refugeeCamp and e.quantity>=0 then r.show="camp"
    elseif e.object==obj.university and e.hero>=0 then r.show="school"
    elseif e.available and funcs.bank(e.object,e.subtype)>=0 then r.show="guards"
    end
end
local function details(e:api.ArtifactDetails,r:api.ArtifactDetailsResult)
    r.skills=core.enabled(e.options,core.flag.skills)
    r.list=core.enabled(e.options,core.flag.parts)
end
return {onAdventureLook=info,onWindow=window,onArtifactDetails=details}
