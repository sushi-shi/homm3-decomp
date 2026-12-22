--!strict
-- WoG 202. The three artifacts together add a further 20 points.
local api = require("./api")

local function counter(e: api.CounterSpell,r: api.CounterSpellResult)
    if e.rank==0 then return end
    local chance=10*e.rank
    if e.bird then chance+=5 end
    if e.watchman then chance+=10 end
    if e.emblem then chance+=15 end
    if e.bird and e.watchman and e.emblem then chance+=20 end
    r.cancel=e.roll<chance
end
local function setup(_: api.FactionSetup,r: api.FactionSetupResult)
    r.options.eagle=true
end

return {onFactionSetup=setup,onCounterSpell=counter}
