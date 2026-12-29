--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local U = C.creature

local function defaults(e: E.CreatureDefaults, r: E.CreatureDefaultsResult)
    if G.enabled("world_generation") then
        r.tiers[U.iceElemental] = 2
        r.tiers[U.magmaElemental] = 4
        r.tiers[U.energyElemental] = 3
    end
    if e.generating then return end
    -- Rank training grants a Centaur the use of its bow later.
    r.shots[U.centaur] = if e.ranks then 0 else 12
    if e.ranks then r.shooters[U.centaur] = true end
    r.shots[U.centaurCaptain] = 12
end

return table.freeze({
    defaults = defaults,
})
