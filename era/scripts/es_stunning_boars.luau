--!strict
-- ERA Scripts 753
local api = require("./api")
local unit = require("./ids").creature.boar
local text = require("./english").es753

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 110 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= text.desc end
end

local function stun(e: api.AfterHit, r: api.AfterHitResult)
    if e.attacker ~= unit or e.ranged or not e.active or not e.living then return end
    if e.defenderHp == 0 or (e.acted and e.retaliations == 0) then return end
    -- The original succeeds for a roll less than or equal to the ratio.
    r.stunChance = math.min(100, 1 + e.attackerHp * 100 // e.defenderHp)
    r.stunLog = text.battleLog
end

return { onCreature = stats, onDescription = describe, onAfterHit = stun }
