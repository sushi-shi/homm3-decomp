--!strict
--@script 32
--@option 46
-- WoG 46. Strike without retaliation, then fly back like a Harpy Hag.
local api = require("./api")
local unit = require("./ids").creature
local berserk = require("./ids").spell.berserk
local say = require("./text_wog_32").say

-- Lines 18 to 55
local function setup(e: api.Creature, r: api.CreatureResult)
    if e.id == unit.dragonFly then r.freeAttack, r.returnAfterAttack = true, true end
end
local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= unit.dragonFly then return end
    if e.kind == "singular" then r.text = say("wog.46.singular")
    elseif e.kind == "plural" then r.text = say("wog.46.plural")
    elseif e.kind == "creature" then r.text ..= say("wog.46.description") end
end

-- Lines 56 to 86
local function hit(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "contact" or e.impact.source.stack.unit ~= unit.dragonFly then return end
    if e.impact.target.hp > 0 and api.draw(0, 99) < 20 then
        r.cast.spell, r.cast.rank, r.cast.power = berserk, 0, 255
    end
end
return {onCreature=setup, onDescription=describe, onBattleStrike=api.at(500, hit)}
