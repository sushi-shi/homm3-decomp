--!strict
--@setting 0
--@option 748
-- ERA Scripts 748. Setting 1 treats the level-eight dwellings as regular ones, as
-- WoG's option 0 does.
local api = require("./api")
local engine = require("./wog_engine")
local say = require("./text_es748").say

local function giveUp(e: api.Divest, r: api.DivestResult, regular: number)
    if not e.multiple and e.subtype >= 80 and e.subtype <= 88 and regular ~= 1 and
        not engine.on(engine.option.normalDwellings) then return end
    r.prompt = say("es.748.dlg")
    for i = 0, 3 do
        if e.creatures[i] >= 0 and (r.guards[i] < 0 or r.guards[i] == e.creatures[i]) then
            r.counts[i] += r.stock[i]
            r.guards[i] = if r.counts[i] > 0 then e.creatures[i] else -1
            r.stock[i] = 0
        end
    end
end

return { onDivest = giveUp }
