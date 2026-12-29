--!strict
--@option 752
-- ERA Scripts 752
local api = require("./api")
local halfling = require("./ids").creature.halfling
local say = require("./text_es752").say
local combat = require("./messages").combat

local function modify(e: api.Creature, r: api.CreatureResult)
    if e.id == halfling then r.fight = r.fight * 105 // 100 end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and e.id == halfling then r.text ..= say("es.752.desc") end
end

local function physical(e: api.BattleDamage, r: api.BattleDamageResult)
    local hit = e.hit.impact
    if e.hit.step == "impact" and hit.target.stack.unit == halfling and not hit.direct then
        r.damage = 0
        r.cue.message = say("es.752.battleLog", {halfling = hit.target.name})
        r.cue.effect, r.cue.delay = 86, 100
    end
end

local function spell(e: api.AvoidSpell, r: api.AvoidSpellResult)
    if e.creature == halfling and e.indirect then
        r.evade = true
        r.log = say("es.752.battleLog", combat)
    end
end

return { onCreature = modify, onDescription = describe, onBattleDamage = api.at(-320, physical), onAvoidSpell = spell }
