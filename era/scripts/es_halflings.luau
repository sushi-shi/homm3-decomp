--!strict
-- ERA Scripts 752
local api = require("./api")
local halfling = require("./ids").creature.halfling
local text = require("./english").es752

local function modify(e: api.Creature, r: api.CreatureResult)
    if e.id == halfling then r.fight = r.fight * 105 // 100 end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and e.id == halfling then r.text ..= text.desc end
end

local function physical(e: api.Damage, r: api.DamageResult)
    if e.defender == halfling and e.indirect then
        r.evade = true
        r.blockLog = text.battleLog
    end
end
local function spell(e: api.AvoidSpell, r: api.AvoidSpellResult)
    if e.creature == halfling and e.indirect then
        r.evade = true
        r.log = text.battleLog
    end
end

return { onCreature = modify, onDescription = describe, onDamage = physical, onAvoidSpell = spell }
