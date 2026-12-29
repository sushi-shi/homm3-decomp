--!strict
-- ERA Scripts 761
local api = require("./api")
local unit = require("./ids").creature.battleDwarf
local text = require("./english").es761

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= text.desc end
end

local function reinforce(e: api.AfterHit, r: api.AfterHitResult)
    if e.active and e.defender == unit and e.defenderHp > 0 and not e.reinforced then
        r.defense += 2
        r.defenseLog = text.battleLog
    end
end

return { onCreature = stats, onDescription = describe, onAfterHit = reinforce }
