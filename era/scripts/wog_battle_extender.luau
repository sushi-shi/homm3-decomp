--!strict
-- WoG Scripts 41. Apply at scenario entry and rebuild from the base on load.
local api = require("./api")
local ids = require("./ids")
local c, r = ids.creature, ids.resource
local extras: {[number]: number} = {
    [c.champion] = r.ore, [c.warUnicorn] = r.gems, [c.nagaQueen] = r.mercury,
    [c.efreetSultan] = r.sulfur, [c.dreadKnight] = r.crystal, [c.scorpicore] = r.crystal,
    [c.cyclopsKing] = r.gems, [c.wyvernMonarch] = r.mercury, [c.magicElemental] = r.sulfur,
}

local function extend(e: api.Creature, result: api.CreatureResult)
    local resource = extras[e.id]
    if resource then result.cost[resource] = if e.id == c.champion then 2 else 1 end
    if e.id >= 122 and e.id < 130 and e.id % 2 == 0 then return end
    if e.id >= c.catapult and e.id <= c.arrowTowers then return end
    if e.id >= c.commanderFirstA and e.id < c.sylvanCentaur then return end
    result.hitPoints = result.hitPoints * (16 - e.level) // 10
    result.shots = result.shots * 3 // 4
    result.defense = result.defense * 13 // 10 + 1
    result.speed = result.speed * 7 // 10 + 1
end

return { onCreature = extend }
