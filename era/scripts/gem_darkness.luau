--!strict
--@setting 2
--@option always
-- Darkness Dragons conceal the terrain around their hero at turn end.
local api=require("./api")
local creatures=require("./ids").creature
local function shroud(e:api.TravelShroud,r:api.TravelShroudResult,radius:number)
    for slot=0,6 do
        local id=e.units[slot]
        if id==creatures.darknessDragon or id>=0 and id==e.upgrade then
            r.radius=math.clamp(radius,0,math.min(255,e.width))
            return
        end
    end
end
return {onTravelShroud=shroud}
