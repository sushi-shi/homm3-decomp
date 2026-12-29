--!strict
-- ERA Scripts 750 by Algor. Rage stacks once per walk-and-attack order.
local api = require("./api")
local demon = require("./ids").creature.hornedDemon
local text = require("./english").es750

local function strength(e: api.Creature, r: api.CreatureResult)
    if e.id == demon then r.fight = r.fight * 110 // 100 end
end

local function rage(e: api.MeleeAction, r: api.MeleeActionResult)
    if e.creature == demon and r.defense > 0 then
        r.defense -= 1
        r.attack += 3
        r.frenzy = true
        r.notice = if e.count == 1 then text.battleLog0 else text.battleLog1
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and e.id == demon then r.text ..= text.desc end
end

return { onCreature = strength, onMeleeAction = rage, onDescription = describe }
