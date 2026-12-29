--!strict
--@option 758
-- ERA Scripts 758
local api = require("./api")
local unit = require("./ids").creature.rogue
local say = require("./text_es758").say

local function stats(e: api.Creature, r: api.CreatureResult)
    if e.id == unit then
        r.fight = r.fight * 105 // 100
        r.morale = false
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit then return end
    if e.kind == "creature" then r.text ..= say("es.758.desc") end
    if e.kind == "singular" then r.text = say("es.758.singName") end
    if e.kind == "plural" then r.text = say("es.758.plurName") end
end

-- Option 795 marks its Assassin strike explicitly. A regular Rogue can
-- earn the extra action in any army slot.
local function finish(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "complete" or e.ambush then return end
    local source, target = e.impact.source, e.impact.target
    if source.stack.unit ~= unit or source.morale or not source.active then return end
    if source.hp == 0 or target.hp > 0 then return end
    r.extraTurn = true
    local cue = r.source.cue
    cue.message = say("es.758.battleLog", {cutthroat = source.name})
    cue.sound, cue.effect, cue.delay = "MIRTH.wav", 20, 100
end

return { onCreature = stats, onDescription = describe, onBattleStrike = api.at(370, finish) }
