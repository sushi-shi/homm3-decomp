--!strict
-- ERA Scripts 996
local api = require("./api")
local unit = require("./ids").creature.gnollMarauder
local text = require("./english").es996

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
    if not e.ranged and e.attacker ~= unit and e.defender == unit then
        r.strikeFirst = not e.blocked and not e.machine and not e.disabled
            and e.attackerAlive and e.defenderAlive and e.remaining > 0
    end
end

return { onCreature = stats, onDescription = describe, onCounter = counter }
