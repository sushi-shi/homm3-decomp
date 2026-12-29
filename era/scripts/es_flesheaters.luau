--!strict
-- ERA Scripts 762
local api = require("./api")
local unit = require("./ids").creature.zombie
local text = require("./english").es762

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= text.desc end
    if e.kind == "singular" then r.text = text.singName end
    if e.kind == "plural" then r.text = text.plurName end
end

local function consume(e: api.Damage, r: api.DamageResult)
    if e.attacker == unit and not e.ranged and not e.simulated and e.living and not e.clone then
        r.devour = r.damage >= e.targetHp and e.targetHp > 0
    end
end

local function heal(e: api.AfterHit, r: api.AfterHitResult)
    if e.attacker ~= unit or not e.devoured or e.attackerHp == 0 or e.defenderHp > 0 then return end
    r.restore = math.clamp(e.initialHp - e.attackerHp, 0, e.previousHp)
    r.healLog = if e.attackerCount == 1 then text.battleLog0 else text.battleLog1
end

return { onCreature = stats, onDescription = describe, onDamage = consume, onAfterHit = heal }
