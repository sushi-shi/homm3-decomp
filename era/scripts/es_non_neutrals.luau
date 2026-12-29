--!strict
--@option 821
-- ERA Scripts 821. Assign factions before resolving upgrades.
local api = require("./api")
local ids = require("./ids")
local creature, town = ids.creature, ids.town

local factions: { [number]: number } = {
    [creature.warZealot] = town.castle,
    [creature.sharpshooter] = town.rampart,
    [creature.arcticSharpshooter] = town.rampart,
    [creature.lavaSharpshooter] = town.rampart,
    [creature.sylvanCentaur] = town.rampart,
    [creature.goldGolem] = town.tower,
    [creature.diamondGolem] = town.tower,
    [creature.enchanter] = town.tower,
    [creature.santaGremlin] = town.tower,
    [creature.sorceress] = town.tower,
    [creature.mummy] = town.necropolis,
    [creature.ghost] = town.necropolis,
    [creature.dracolich] = town.necropolis,
    [creature.boar] = town.stronghold,
    [creature.gorynych] = town.fortress,
    [creature.werewolf] = town.fortress,
}

local function assign(e: api.Creature, r: api.CreatureResult)
    if e.id >= creature.supremeArchangel and e.id <= creature.sacredPhoenix then
        r.town = e.id - creature.supremeArchangel
    elseif e.id >= creature.fireMessenger and e.id <= creature.waterMessenger then
        r.town = town.conflux
    elseif factions[e.id] then
        r.town = factions[e.id]
    end
end

return { onCreature = assign }
