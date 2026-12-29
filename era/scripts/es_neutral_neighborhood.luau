--!strict
-- ERA Scripts 778. Each row gives the additional recruits and guard sizes.
local api = require("./api")
local c = require("./ids").creature
type Group = { number }
local neighbors: {[number]: {Group}} = {
    [c.halfling] = {{c.peasant, 25}},
    [c.peasant] = {{c.halfling, 15}},
    [c.boar] = {{c.nomad, 7}, {c.rogue, 8}},
    [c.nomad] = {{c.boar, 8}, {c.rogue, 8}},
    [c.rogue] = {{c.boar, 8}, {c.nomad, 7}},
    [c.mummy] = {{c.werewolf, 4}},
    [c.werewolf] = {{c.mummy, 7}},
    [c.sharpshooter] = {{c.arcticSharpshooter, 3, 9}, {c.lavaSharpshooter, 3, 9}},
    [c.arcticSharpshooter] = {{c.sharpshooter, 4}, {c.lavaSharpshooter, 3, 9}},
    [c.lavaSharpshooter] = {{c.sharpshooter, 4}, {c.arcticSharpshooter, 3, 9}},
    [c.enchanter] = {{c.sorceress, 2, 6}, {c.warZealot, 2, 6}},
    [c.sorceress] = {{c.enchanter, 2, 6}, {c.warZealot, 2, 6}},
    [c.warZealot] = {{c.enchanter, 2, 6}, {c.sorceress, 2, 6}},
    [c.hellSteed] = {{c.nightmare, 2, 6}},
    [c.nightmare] = {{c.hellSteed, 2, 6}},
    [c.gorynych] = {{c.troll, 3, 9}},
}

local function setup(_e: api.Dwelling, r: api.DwellingResult)
    local groups = neighbors[r.creatures[0]]
    if not groups then return end
    for i, group in groups do
        r.creatures[i] = group[1]
        r.stock[i] = group[2]
        if group[3] then
            r.guards[i] = group[1]
            r.counts[i] = group[3]
        end
    end
end

return { onDwelling = setup }
