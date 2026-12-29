--!strict
-- ERA Scripts 350
local api = require("./api")
local unit = require("./ids").creature.lizardWarrior
local text = require("./english").es350

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= text.desc end
end

local function counter(e: api.Counter, r: api.CounterResult)
    if e.defender ~= unit or not e.ranged or e.disabled then return end
    -- The script clears the no-retaliation flag when the defender has a hero.
    r.shoot = e.attackerAlive and e.defenderAlive and e.remaining > 0 and (not e.blocked or e.hero)
end

return { onCreature = stats, onDescription = describe, onCounter = counter }
