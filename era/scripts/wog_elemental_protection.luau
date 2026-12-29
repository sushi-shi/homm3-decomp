--!strict
--@script 17
--@option 61
-- WoG 61. Protection from the elements shortens a hero's hostile enchantments.
local api = require("./api")
local spell = require("./ids").spell
local percent = {[0]=80, 67, 50, 50}

-- A missing ward is -1. Only a matching active ward can shorten a spell,
-- and a spell from several schools receives the strongest reduction once.
local function duration(e: api.ElementalWard, r: api.ElementalWardResult)
    if not e.harmful or not e.enchantment or e.spell <= spell.earthquake
        or e.spell >= spell.fireElemental then return end
    local level = -1
    for school = 0, 3 do
        if bit32.btest(e.school, bit32.lshift(1, school)) then
            level = math.max(level, e.wards[school])
        end
    end
    if level >= 0 then
        r.rounds = math.max(1, (e.rounds + 1) * percent[level] // 100)
    end
end
return {onElementalWard=duration}
