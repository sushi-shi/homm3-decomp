--!strict
--@option ?
-- Santa's guards have no original army slot (BM:O). Ice Bolt scales with the casters.
local api = require("./api")
local ids = require("./ids")
local santa = ids.creature.santaGremlin

local function guards(e: api.Retinue, r: api.RetinueResult)
    if e.leader==santa and e.originalSlot==-1 and e.hp<75 then
        r.hp=2
        if e.shots>0 then r.shots=1 end
    end
end
local function magic(e: api.BattleDamage | api.BattleEstimate, r: {damage: number})
    if e.hit.step ~= "magic" then return end
    local hit = e.hit
    local source = hit.impact.source.stack
    if source.unit == santa and source.count > 0 and hit.selection == -1 and
        hit.spell == ids.spell.iceBolt and r.damage > 0 then
        r.damage = math.min(2147483647, 5 * source.count)
    end
end
-- MR1 replaces positive damage after OnMagicCorrectedResistance.
return {onRetinue=guards, onBattleDamage=api.at(-100, magic), onBattleEstimate=api.at(-100, magic)}
