--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local words = require("../api/text").spellbook

local book, titansBolt = C.item.spellbook, C.spell.titansLightningBolt

-- A book from the map holds spells of its own. Luck and Wisdom decide how
-- high their levels go.
local function open(e: E.Taking, r: E.TakingResult)
    local hero, object = e.hero, e.object
    if not hero or not object or object.artifact ~= book then return end
    r.handled = true
    if hero:equipped(book) == 0 and hero:packed(book) == 0 then hero:equip(book) end
    local roll = G.roll(0, 9) + hero:skill(C.skill.luck) + 2 * hero:skill(C.skill.wisdom) - 6
    local highest = if roll >= 9 then 5 elseif roll >= 7 then 4 elseif roll >= 4 then 3 else 2
    local lines = {words.found()}
    for level = highest, 1, -1 do
        local spells: {number} = {}
        for id = C.spell.first, C.spell.summonAirElemental do
            local one = W.game:spell(id)
            if one and one.sold and one.level == level and id ~= titansBolt and not hero:knows(id) then
                table.insert(spells, id)
            end
        end
        local count = #spells
        for _ = 1, G.measure("limit", 3, {level = level, high = count}) do
            -- Fill the gap with the last spell before drawing again.
            local pick = 1 + G.roll(0, count - 1)
            local id = spells[pick]
            spells[pick] = spells[count]
            count -= 1
            hero:teach(id)
            table.insert(lines, G.name("spell", id))
        end
    end
    if e.human then W.ui:message(table.concat(lines, "\n"), {C.picture.artifact, book}) end
end

return table.freeze({open = open})
