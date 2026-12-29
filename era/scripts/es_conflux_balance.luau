--!strict
--@option 781
-- ERA Scripts 781. Apply growth deltas to both forms.
local api = require("./api")
local m = require("./ids").creature
local growth: { [number]: number } = {
    [m.pixie] = -5, [m.sprite] = -5,
    [m.airElemental] = -1, [m.stormElemental] = -1,
    [m.waterElemental] = -1, [m.iceElemental] = -1,
    [m.earthElemental] = 1, [m.magmaElemental] = 1,
}

-- Option 771 draws from the growth of the tables; this script changes the result.
local randomized = (api.profile :: {[string]: number?}).es_randomizer ~= nil

local function vary(e: api.VaryGrowth, r: api.VaryGrowthResult)
    if growth[e.creature] then
        r.growth = math.max(1, r.growth + growth[e.creature])
    end
end

local function balance(e: api.Creature, r: api.CreatureResult)
    if not randomized and growth[e.id] then
        r.growth = math.max(1, r.growth + growth[e.id])
    end
    if e.id == m.firebird or e.id == m.phoenix or e.id == m.sacredPhoenix then
        r.alive = false
        r.morale = false
    end
end

-- Without option 771 nothing varies, so the game must not ask for it.
return { onCreature = balance, onVaryGrowth = (if randomized then vary else nil) :: typeof(vary) }
