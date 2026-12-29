--!strict
--@option 822
-- ERA Scripts 822. Estimates include fixed reduction and never roll a block.
local api = require("./api")
local c = require("./ids").creature
local say = require("./text_es822").say

local function reduction(id: number): number
    if id == c.arcticSharpshooter then return 15 end
    if id == c.lavaSharpshooter then return 20 end
    return 0
end

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == c.wight then r.hitPoints = r.hitPoints // 3 * 2 end
    if e.id == c.wraith then r.hitPoints = r.hitPoints // 6 * 5 end
end

local function adjust(e: api.BattleDamage | api.BattleEstimate, r: {damage: number})
    if e.hit.step ~= "adjust" then return end
    local percent = reduction(e.hit.impact.target.stack.unit)
    r.damage = math.max(0, r.damage - e.hit.base * percent // 100)
end

local function block(e: api.BattleDamage, r: api.BattleDamageResult)
    if e.hit.step ~= "adjust" then return end
    adjust(e, r)
    local target = e.hit.impact.target
    if target.stack.unit ~= c.wight and target.stack.unit ~= c.wraith then return end
    if api.draw(0, 99) >= 30 then return end
    r.damage, r.pose = 0, true
    r.cue.message = say("es.822.battleLog", {mon = target.name})
    r.cue.effect, r.cue.delay = 84, 100
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind ~= "creature" then return end
    if e.id == c.wight or e.id == c.wraith then
        r.text ..= say("es.822.wraithDesc")
    elseif reduction(e.id) > 0 then
        r.text ..= say("es.822.shooterDesc", {percent=reduction(e.id)})
    end
end

return { onCreature = stats, onBattleDamage = api.at(-300, block), onBattleEstimate = api.at(-300, adjust), onDescription = describe }
