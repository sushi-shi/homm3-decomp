--!strict
-- ERA Scripts 781. Apply growth deltas to both forms.
local api = require("./api")
local m = require("./ids").creature
local growth: { [number]: number } = {
    [m.pixie] = -5, [m.sprite] = -5,
    [m.airElemental] = -1, [m.stormElemental] = -1,
    [m.waterElemental] = -1, [m.iceElemental] = -1,
    [m.earthElemental] = 1, [m.magmaElemental] = 1,
}

local function balance(e: api.Creature, r: api.CreatureResult)
    if growth[e.id] then
        r.growth = math.max(1, r.growth + growth[e.id])
    end
    if e.id == m.firebird or e.id == m.phoenix or e.id == m.sacredPhoenix then
        r.alive = false
        r.morale = false
    end
end

return { onCreature = balance }
