--!strict
--@script 23
--@option 55
-- 23 wog - enhanced war machines 2, option 55. Machines cost 1000 gold, First Aid Tents raise the dead,
-- and heroes with Ballistics bring catapults to battles in the open.
local api = require("./api")
local treatment = require("./battle_aid")
local maxPrimary = require("./wog").maxPrimary
local c = require("./ids").creature
local say = require("./text_wog_23").say
local numbers = api.profile.wog_war_machines_3 ~= nil

local function rules(_: api.MachineRules, r: api.MachineRulesResult)
    r.field,r.cartMovement,r.extraLimit = true,10,1
    -- The prices of option 73 come later.
    if not numbers then for i=0,2 do r.prices[i] = 1000 end end
end

local function creature(e: api.Creature, r: api.CreatureResult)
    if e.id == c.ballista then r.minDamage,r.maxDamage = 4,6
    elseif e.id == c.notUsed2 then
        r.fight,r.cost[6],r.attack,r.defense = 650,1000,10,10
        r.hitPoints,r.shots = 250,24
    elseif e.id == c.ammoCart or e.id == c.firstAidTent then r.hitPoints = 150 end
end

local descriptions = {[c.catapult]="155002",[c.firstAidTent]="155003",[c.ammoCart]="155004"}

local function description(e: api.Description, r: api.DescriptionResult)
    local key = descriptions[e.id]
    if e.kind == "creature" and key then r.text = say(key) end
end

-- The hero's attack and defense count twice: in the catapult's own values as for every creature, and in
-- its highest damage. Not limited by range and half of the armor ignored only with stack experience and
-- enhanced monsters.
local function stats(e: api.MachineStack, r: api.MachineStackResult)
    if e.machine ~= "catapult" then return end
    -- Lines 58–64 teach the type itself, even without Ballistics.
    if e.trained then r.penetration,r.noRange = 50,true end
    -- The field placement starts empty. A Catapult in a troop slot stays there.
    if e.amount > 0 or e.skill == 0 then return end
    -- Option 54 supplies the shot count. Both rules describe one stack.
    r.count = e.skill
    r.full,r.health = e.skill,250
    r.low,r.high = 5,math.max(0,10+e.attack+e.defense)
end

-- Half a percent for each level and catapult, at most 75.
local function hit(e: api.MachineHit, r: api.MachineHitResult)
    if e.machine ~= "catapult" or e.targets < 2 then return end
    if api.draw(0,99) <= math.clamp(e.level*e.count//2,0,74) then r.slain,r.note = true,say("155007") end
end

local function heal(e: api.BattleAction, r: api.BattleActionResult)
    if e.stage ~= "turn" or e.actor.unit ~= c.firstAidTent or e.actor.count == 0
        or not e.aid.wounded then return end
    local defense = math.clamp(e.aid.defense, 0, maxPrimary)
    local power = 0
    for _ = 1, e.actor.count do power += api.draw(1, 25)*(e.aid.skill+1)+defense end
    treatment.add(e, r, math.max(0, power))
end

-- Lines 80 to 83: the classes with a machine of their own bring one, not one for each level.
local function commander(e: api.CommanderStats, r: api.CommanderStatsResult)
    if e.npc.faction == 1 then r.classText = say("155008")
    elseif e.npc.faction == 6 then r.classText = say("155009") end
end

return {onCommanderStats=api.at(380,commander),onCreature=creature,onMachineRules=rules,onMachineStack=stats,onMachineHit=hit,onBattleAction=api.at(230,heal),
        onDescription=description}
