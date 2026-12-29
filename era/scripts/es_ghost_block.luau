--!strict
-- ERA Scripts 822. Estimates include fixed reduction and never roll a block.
local api = require("./api")
local c = require("./ids").creature
local text = require("./english").es822

local function reduction(id: number): number
    if id == c.arcticSharpshooter then return 15 end
    if id == c.lavaSharpshooter then return 20 end
    return 0
end

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == c.wight then r.hitPoints = r.hitPoints // 3 * 2 end
    if e.id == c.wraith then r.hitPoints = r.hitPoints // 6 * 5 end
end

local function block(e: api.Damage, r: api.DamageResult)
    r.damage = math.max(0, r.damage - e.original * reduction(e.defender) // 100)
    if not e.simulated and (e.defender == c.wight or e.defender == c.wraith) then
        r.blockChance = 30
        r.blockLog = text.battleLog
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind ~= "creature" then return end
    if e.id == c.wight or e.id == c.wraith then
        r.text ..= text.wraithDesc
    elseif reduction(e.id) > 0 then
        r.text ..= string.gsub(text.shooterDesc, "@percent@", tostring(reduction(e.id)))
    end
end

return { onCreature = stats, onDamage = block, onDescription = describe }
