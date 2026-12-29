--!strict
--@script 14
--@option 189
-- WoG 189. Three Firebirds or Phoenixes per week with a Castle. The original switches
-- the option off when Conflux is a neutral town.
local api = require("./api")
local town = require("./ids").town
local neutral = (api.profile :: {[string]: number?}).wog_neutral_town ~= nil
local function roster(e: api.TownRoster, r: api.TownRosterResult)
    if not neutral and e.town == town.conflux and e.tier == 6 then r.castleReduction = 1 end
end
local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.conflux = not neutral
end
return {onFactionSetup=setup, onTownRoster=roster}
