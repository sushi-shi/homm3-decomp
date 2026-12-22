--!strict
--@setting 1
-- TrainerX, live coordinates and object identity.
local api=require("./api")

local function hint(e: api.TileHint,r: api.TileHintResult,setting: number)
    if e.active<0 or (e.active==0 and setting==0) then return end
    local id=if e.hero>=0 then e.hero else e.subtype
    r.suffix=string.format("  (%d, %d, %d)  %d/%d",e.x,e.y,e.z,e.object,id)
    if e.city>=0 then r.suffix..=" ["..tostring(e.city).."]" end
end

local function start(_: api.WorldReady,r: api.WorldReadyResult,setting:number)
    r.coordinates=setting~=0
end
return {onTileHint=hint,onWorldReady=start}
