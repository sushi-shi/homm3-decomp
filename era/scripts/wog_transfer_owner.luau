--!strict
--@setting 1
-- WoG 192. Set 0 to omit dwellings from the Shift-click menu.
local api = require("./api")
local obj = require("./ids").object

local function transfer(e: api.Transfer, r: api.TransferResult, dwellings: number)
    if e.owner ~= e.player then return end
    local k = e.object
    if k == obj.creatureGenerator1 or k == obj.creatureGenerator4 then
        if dwellings == 0 or k == obj.creatureGenerator1 and e.subtype >= 80 and e.subtype <= 88 then return end
    elseif k == obj.windmill or k == obj.mysticalGarden or k == obj.waterWheel then
        if not e.capture then return end
    elseif k ~= obj.town and k ~= obj.mine and k ~= obj.lighthouse and k ~= obj.garrison and k ~= obj.garrison2 then
        return
    end
    r.allow, r.neutral = true,true
    r.prompt = if k == obj.town then "Transfer this town, its troops and heroes to whom? Neutral dismisses heroes."
        else "Who should take ownership of this site?"
    for i = 0,7 do
        r.recipient[i] = i ~= e.player and e.active[i] and not (e.visitor and e.full[i])
    end
end

return {onTransfer = transfer}
