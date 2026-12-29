--!strict
--@script 14
--@option 188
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
        if e.id == unit.faerieDragon then r.cost[5] = 0 end
        if not e.policy.enhanced then
            r.cost[4], r.cost[6] = 5, 12000
        elseif e.id == unit.faerieDragon then
            r.cost[4] = 8
        end
    end
end

local function fort(e: api.HillFort, r: api.HillFortResult)
    if e.mapSetup or not e.policy.rampart then return end
    -- Green Dragons lose their ordinary upgrade when replaced in the town.
    if e.creature == unit.greenDragon then r.upgrade = unit.goldDragon
    elseif e.creature == unit.diamondDragon and not e.policy.enhanced then r.upgrade = unit.faerieDragon end
end

local function upgrade(e: api.TownUpgrade, r: api.TownUpgradeResult)
    if not api.profile.wog_enhanced_monsters and r.target == -1 and e.creature == unit.diamondDragon
        and e.town == ids.town.rampart and e.upgradedDwelling then
        r.target = unit.faerieDragon
    end
end

local function setup(e: api.FactionSetup, r: api.FactionSetupResult)
    r.options.rampart = e.expanded
end
return {onFactionSetup=setup, onTownRoster=roster, onCreature=creature, onHillFort=fort, onTownUpgrade=upgrade}
