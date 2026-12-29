--!strict
--@script 37
--@option 41
-- WoG Scripts 41. The script changes the creatures on the first day, after
-- all other options have set theirs.
local api = require("./api")
local ids = require("./ids")
local c, r = ids.creature, ids.resource
local extras: {[number]: number} = {
    [c.champion] = r.ore, [c.warUnicorn] = r.gems, [c.nagaQueen] = r.mercury,
    [c.efreetSultan] = r.sulfur, [c.dreadKnight] = r.crystal, [c.scorpicore] = r.crystal,
    [c.cyclopsKing] = r.gems, [c.wyvernMonarch] = r.mercury, [c.magicElemental] = r.sulfur,
}

local function extend(e: api.HardBattle, result: api.HardBattleResult)
    local resource = extras[e.id]
    if resource then result.cost[resource] = if e.id == c.champion then 2 else 1 end
    -- Lines 29 to 34: the unused creatures, machines and commanders stay out.
    if e.id >= 122 and e.id < 130 and e.id % 2 == 0 then return end
    if e.id >= c.catapult and e.id <= c.arrowTowers then return end
    if e.id >= c.commanderFirstA and e.id < c.sylvanCentaur then return end
    result.hitPoints = e.hitPoints * (16 - e.level) // 10
    result.shots = e.shots * 3 // 4
    result.defense = e.defense * 13 // 10 + 1
    result.speed = e.speed * 7 // 10 + 1
end

return { onHardBattle = extend }
