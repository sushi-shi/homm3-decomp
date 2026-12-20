--!strict
-- WoG 188. Rampart receives Faerie and Diamond Dragons.
local api = require("./api")
local ids = require("./ids")
local unit = ids.creature

local function roster(e: api.TownRoster, r: api.TownRosterResult)
    if e.town == ids.town.rampart and e.tier == 6 and e.expanded then
        r.basic, r.upgrade = unit.faerieDragon, unit.diamondDragon
        r.castleReduction = 1
    end
end

local function creature(e: api.Creature, r: api.CreatureResult)
    if e.expanded and (e.id == unit.faerieDragon or e.id == unit.diamondDragon) then
        r.town = ids.town.rampart
        r.cost[5], r.cost[4], r.cost[6] = 0, 5, 12000
    end
end

local function upgrade(e: api.TownUpgrade, r: api.TownUpgradeResult)
    if e.creature == unit.diamondDragon and e.town == ids.town.rampart and e.upgradedDwelling then r.target = unit.faerieDragon end
end

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.rampart = true
end
return {onFactionSetup=setup, onTownRoster=roster, onCreature=creature, onTownUpgrade=upgrade}
