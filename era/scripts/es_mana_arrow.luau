--!strict
--@option 790
-- ERA Scripts 790. Use the best learned school even when terrain grants Expert.
local api = require("./api")
local ids = require("./ids")
local say = require("./text_es790").say

local function arrow(e: api.BattleCast, r: api.BattleCastResult)
    local cast = e.cast
    if e.step ~= "prepare" or cast.spell ~= ids.spell.magicArrow then return end
    local school = cast.schools
    local learned = math.max(school[0], school[1], school[2], school[3])
    local ordinary = cast.power * cast.factor + cast.effect[learned]
    local hit = cast.power * cast.mana // 2 + math.max(learned, 1) * cast.mana
    if cast.spellSpecialty == cast.spell then
        ordinary = ordinary * 3 // 2
        hit += hit * cast.level // 20
    end
    if hit > ordinary then
        r.charge = hit
        r.prompt = say("es.790.dlg", {dmg=hit})
        r.effect, r.flashes = 64, 2 -- Magic Arrow bursts
    end
end

return { onBattleCast = arrow }
