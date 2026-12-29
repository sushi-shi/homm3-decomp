--!strict
--@option 350
-- ERA Scripts 350
local api = require("./api")
local unit = require("./ids").creature.lizardWarrior
local say = require("./text_es350").say

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= say("es.350.desc") end
end

local function counter(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "response" or not e.impact.ranged then return end
    local source, target = e.impact.source, e.impact.target
    if target.stack.unit ~= unit or target.disabled or target.retaliations <= 0 then return end
    -- The defending hero cancels the shooter's no-retaliation privilege.
    if source.stack.life == "alive" and target.stack.life == "alive"
        and (not source.freeAttack or target.hero >= 0) then
        r.response = "grant"
    end
end

return { onCreature = stats, onDescription = describe, onBattleStrike = api.at(400, counter) }
