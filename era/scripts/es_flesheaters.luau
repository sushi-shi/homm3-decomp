--!strict
--@option 762
-- ERA Scripts 762
local api = require("./api")
local unit = require("./ids").creature.zombie
local say = require("./text_es762").say

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= say("es.762.desc") end
    if e.kind == "singular" then r.text = say("es.762.singName") end
    if e.kind == "plural" then r.text = say("es.762.plurName") end
end

local function consume(e: api.BattleDamage, r: api.BattleDamageResult)
    local hit = e.hit.impact
    if e.hit.step ~= "impact" or e.hit.stopped or hit.source.stack.unit ~= unit then return end
    if (hit.kind == "melee" or hit.kind == "around") and hit.target.living and not hit.target.clone then
        r.consume = r.damage >= hit.target.hp and hit.target.hp > 0
    end
end

local function heal(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "after" or e.consumed == 0 then return end
    local source = e.impact.source
    -- Even a many-headed attacker must have killed its primary victim.
    if source.hp == 0 or e.impact.target.hp > 0 then return end
    local amount = math.clamp(source.maximum - source.hp, 0, e.consumed)
    if amount == 0 then return end
    r.source.restore = amount
    local cue = r.source.cue
    cue.message = say(if source.stack.count == 1 then "es.762.battleLog0" else "es.762.battleLog1",
        {flesheater = source.name, hp = amount})
    cue.sound, cue.effect, cue.delay = "ANIMDEAD.wav", 74, 100
end

return { onCreature = stats, onDescription = describe, onBattleDamage = api.at(-300, consume), onBattleStrike = api.at(380, heal) }
