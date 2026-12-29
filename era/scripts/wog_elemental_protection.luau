--!strict
-- WoG 61. Matching elemental protection shortens hostile enchantments.
local api = require("./api")
local spell = require("./ids").spell
local percent = {80,67,50,50}
local function duration(e: api.ElementalWard, r: api.ElementalWardResult)
    if not e.harmful or not e.enchantment or e.spell <= spell.earthquake
        or e.spell >= spell.fireElemental then return end
    local level = -1
    for i = 0, 3 do
        if bit32.extract(e.school, i) == 1 and e.protection[i] >= 0 then level = e.protection[i] end
    end
    if level >= 0 then r.rounds = math.max(1, (r.rounds+1) * percent[level+1] // 100) end
end
return {onElementalWard=duration}
