--!strict
--@setting 1
--@script 192
--@option 192
-- WoG 192. Set 0 to omit dwellings from the Shift-click menu.
local api = require("./api")
local engine = require("./wog_engine")
local obj = require("./ids").object
local say = require("./text_wog_192").say
local shared = require("./text_wog_9000_wog_stdlib").say

local SupremeArchangel = 150

local function transfer(e: api.Transfer, r: api.TransferResult, dwellings: number)
    local k = e.object
    if k == obj.creatureGenerator1 or k == obj.creatureGenerator4 then
        if dwellings == 0 then return end
        -- Line 82: the refusal comes before the question who owns the dwelling.
        if k == obj.creatureGenerator1 and e.subtype >= 80 and e.subtype <= 88 and
            not engine.on(engine.option.normalDwellings) then
            r.refusal, r.creature = say("wog.192.level_8"), SupremeArchangel + e.subtype - 80
            return
        end
    elseif k == obj.windmill or k == obj.mysticalGarden or k == obj.waterWheel then
        if not e.capture then return end
    elseif k ~= obj.town and k ~= obj.mine and k ~= obj.lighthouse and k ~= obj.garrison and k ~= obj.garrison2 then
        return
    end
    if e.owner ~= e.player then return end
    r.allow, r.neutral = true,true
    r.neutralName = shared("wog.192.neutralName")
    r.prompt = say("wog.192.mainMsg")
    if k == obj.town then
        local heroes: {string} = {}
        if e.resident ~= "" then table.insert(heroes, "Garrison: " .. e.resident) end
        if e.visitor ~= "" then table.insert(heroes, "Visitor: " .. e.visitor) end
        if #heroes > 0 then
            r.dismiss = "Giving this town to neutral will dismiss the following heroes and their troops.\n\n"
                .. table.concat(heroes, "\n") .. "\n\nGive up the town?"
        end
        r.full = "This player has no room for the town or its visiting hero."
    end
    for i = 0,7 do
        r.recipient[i] = i ~= e.player and e.active[i]
    end
end

return {onTransfer = transfer}
