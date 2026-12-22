--!strict
-- The optional Santa Gremlin rebalance changes neutral neighbors and Ice Bolt.
local api = require("./api")
local ids = require("./ids")
local santa = ids.creature.santaGremlin

local function guards(e: api.Retinue, r: api.RetinueResult)
    if e.leader==santa and e.neutral and e.hp<75 then
        r.hp=2
        if e.shots>0 then r.shots=1 end
    end
end
local function magic(e: api.StackSpell, r: api.StackSpellResult)
    if e.unit~=santa or e.count<=0 then return end
    r.spell=ids.spell.iceBolt
    if e.magic==r.spell and e.damage>0 then
        r.damage=math.min(2147483647,5*e.count)
    end
end
return {onRetinue=guards, onStackSpell=magic}
