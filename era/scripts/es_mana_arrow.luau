--!strict
-- ERA Scripts 790. Use the best learned school even when terrain grants Expert.
local api = require("./api")
local text = require("./english").es790

local function arrow(e: api.ManaArrow, r: api.ManaArrowResult)
    local ordinary = e.standard
    local hit = e.power * e.mana // 2 + math.max(e.mastery, 1) * e.mana
    if e.specialist then
        ordinary = ordinary * 3 // 2
        hit += hit * e.level // 20
    end
    if hit > ordinary then
        r.damage = hit
        r.prompt = string.gsub(text.dlg, "@dmg@", tostring(hit))
    end
end

return { onManaArrow = arrow }
