--!strict
--@option 750
-- ERA Scripts 750 by Algor. Rage stacks once per walk-and-attack order.
local api = require("./api")
local demon = require("./ids").creature.hornedDemon
local say = require("./text_es750").say
local combat = require("./messages").combat

local function strength(e: api.Creature, r: api.CreatureResult)
    if e.id == demon then r.fight = r.fight * 110 // 100 end
end

local function rage(e: api.BattleAction, r: api.BattleActionResult)
    local actor = e.actor
    if e.stage == "before" and e.order == "melee" and actor.life == "alive"
        and actor.unit == demon and actor.defense > 0 then
        r.defense = -1
        r.attack = 3
        r.frenzy = true
        r.notice = say(if actor.count == 1 then "es.750.battleLog0" else "es.750.battleLog1", combat)
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and e.id == demon then r.text ..= say("es.750.desc") end
end

return { onCreature = strength, onBattleAction = api.at(740, rage), onDescription = describe }
