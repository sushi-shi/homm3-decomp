--!strict
--@option 996
-- ERA Scripts 996
local api = require("./api")
local unit = require("./ids").creature.gnollMarauder
local say = require("./text_es996").say

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= say("es.996.desc") end
end

local function counter(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "response" or e.impact.ranged then return end
    local source, target = e.impact.source, e.impact.target
    if source.stack.unit == unit or target.stack.unit ~= unit or source.freeAttack or source.siege then return end
    if source.stack.life == "alive" and target.stack.life == "alive"
        and not target.disabled and target.retaliations > 0 then
        r.response = "grant"
    end
end

return { onCreature = stats, onDescription = describe, onBattleStrike = api.at(400, counter) }
