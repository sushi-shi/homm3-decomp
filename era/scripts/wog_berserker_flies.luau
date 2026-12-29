--!strict
-- WoG 46. Strike without retaliation, then fly back like a Harpy Hag.
local api = require("./api")
local unit = require("./ids").creature
local function setup(e: api.Creature, r: api.CreatureResult)
    if e.id == unit.dragonFly then r.freeAttack, r.returnAfterAttack = true, true end
end
local function hit(e: api.AfterMelee, r: api.AfterMeleeResult)
    if e.attacker == unit.dragonFly and e.defenderAlive then r.berserk = 20 end
end
return {onCreature=setup, onAfterMelee=hit}
