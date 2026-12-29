--!strict
--@setting 0
--@option always
-- TrainerX, -1000 trainerx - tile hint.erm. The setting switches the hints on
-- from the start of a map; the original starts without them (F6 switches).
local api=require("./api")
local say=require("./text_tx_1000_trainerx_tile_hint").say

local function hint(e: api.AdventureLook,r: api.AdventureLookResult,setting: number)
    if e.phase~="suffix" or e.popup then return end
    if e.active<0 or (e.active==0 and setting==0) then return end
    r.suffix=say("trainer.hintCoord",{x=e.x,y=e.y,z=e.z,objType=e.object,
        objSubtype=if e.hero>=0 then e.hero else e.subtype})
    if e.city>=0 then r.suffix..=" ["..tostring(e.city).."]" end
end

local function start(_: api.WorldReady,r: api.WorldReadyResult,setting:number)
    r.coordinates=setting~=0
end
return {onAdventureLook=hint,onWorldReady=start}
