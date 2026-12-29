--!strict
-- WoG 189. Three Firebirds or Phoenixes per week with a Castle.
local api = require("./api")
local town = require("./ids").town
local function roster(e: api.TownRoster, r: api.TownRosterResult)
    if e.town == town.conflux and e.tier == 6 then r.castleReduction = 1 end
end
local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.conflux = true
end
return {onFactionSetup=setup, onTownRoster=roster}
