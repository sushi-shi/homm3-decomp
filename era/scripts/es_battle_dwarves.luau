--!strict
--@option 761
-- ERA Scripts 761
local api = require("./api")
local unit = require("./ids").creature.battleDwarf
local say = require("./text_es761").say

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= say("es.761.desc") end
end

local function reinforce(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "after" or not e.impact.source.active or e.targetMarked then return end
    local target = e.impact.target
    if target.stack.unit ~= unit or target.hp == 0 then return end
    r.target.defense, r.target.mark = 2, true
    local cue = r.target.cue
    cue.message = say("es.761.battleLog", {mon = target.name})
    cue.sound, cue.effect, cue.delay = "SHIELD.wav", 27, 100
end

return { onCreature = stats, onDescription = describe, onBattleStrike = api.at(390, reinforce) }
