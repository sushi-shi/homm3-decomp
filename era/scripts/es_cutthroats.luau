--!strict
-- ERA Scripts 758
local api = require("./api")
local unit = require("./ids").creature.rogue
local text = require("./english").es758

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
        r.morale = false
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= text.desc end
    if e.kind == "singular" then r.text = text.singName end
    if e.kind == "plural" then r.text = text.plurName end
end

local function finish(e: api.AfterMelee, r: api.AfterMeleeResult)
    if e.attacker == unit and not e.morale and e.attackerAlive and not e.defenderAlive then
        r.anotherTurn = true
        r.notice = text.battleLog
    end
end

return { onCreature = stats, onDescription = describe, onAfterMelee = finish }
