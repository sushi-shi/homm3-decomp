--!strict
--@option 753
-- ERA Scripts 753
local api = require("./api")
local unit = require("./ids").creature.boar
local say = require("./text_es753").say

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 110 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= say("es.753.desc") end
end

local function stun(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "after" or e.impact.ranged then return end
    local source, target = e.impact.source, e.impact.target
    if source.stack.unit ~= unit or not source.active or not target.living then return end
    if target.hp == 0 or (target.acted and target.retaliations <= 0) then return end
    local chance = math.min(100, source.hp * 100 // target.hp)
    if chance == 0 or api.draw(0, 99) >= chance then return end
    r.target.endTurn, r.target.clearAnswers = true, true
    local cue = r.target.cue
    cue.message = say("es.753.battleLog", {mon = source.name})
    cue.sound, cue.effect, cue.delay = "Disruptr.wav", 49, 100
end

return { onCreature = stats, onDescription = describe, onBattleStrike = api.at(400, stun) }
