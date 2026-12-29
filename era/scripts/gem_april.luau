--!strict
--@library
-- The first of April on the clock of the computer (gem_scripts.erm 494-757).
local api=require("./api")
local shuffle=require("./framework").shuffle
local say=require("./text_gem_gem_scripts").say
local unit=require("./ids").creature

local function offer(e:api.Festival,r:api.FestivalResult)
    if e.month==4 and e.day==1 then r.offer=say("gem.settings.foolDay") end
end

local function mix(e:api.FestivalMix,r:api.FestivalMixResult)
    if e.mode=="new" then
        for tier=0,6 do
            -- GEM shuffles destinations twice per tier and consumes each list
            -- from the end. Store the source for every destination.
            for row=0,1 do
                local towns={0,1,2,3,4,5,6,7,8}
                shuffle(towns)
                for source=0,8 do
                    local town=towns[9-source]
                    r.sources[14*town+7*row+tier]=source
                end
            end
        end
    elseif e.mode=="legacy" then
        -- Older saves recorded only Castle. Keep its exact lineup and
        -- rotate the other source towns without spending any random draws.
        for town=0,8 do
            for slot=0,13 do
                r.sources[14*town+slot]=(e.sources[slot]+town)%9
            end
        end
    else
        for i=0,125 do r.sources[i]=e.sources[i] end
    end
    r.undeadDragons,r.disarm=true,unit.grandElf
    r.slow,r.speed=unit.skeleton,2
    r.reverseDiscount=true
end

local function action(e:api.FestivalAction,r:api.FestivalActionResult)
    r.index=-1
    if e.kind=="arrow" then
        if api.draw(0,3)==0 and e.targets>0 then r.index=api.draw(0,e.targets-1) end
    elseif e.kind=="action" then
        r.prank=api.draw(0,14)==0
    elseif e.kind=="sacrifice" then
        r.prank=api.draw(1,10)==1
    end
end
return {offer=offer,mix=mix,action=action}
