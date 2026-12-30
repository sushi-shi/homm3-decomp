--!strict
-- The treasure chests of WoG are map objects like the game's own and differ
-- in the subtype.
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")

-- What a chest is, by its subtype. The ordinary one is the game's own. The four
-- stones strengthen a commander.
export type Kind = number
local kind = table.freeze({
    ordinary = 0, trapped = 1, deed = 5, magicStone = 7, attackStone = 8, defenseStone = 9, speedStone = 10,
})

local function all(variant: Kind): {W.Object}
    local list: {W.Object} = {}
    for _, place in ipairs(W.game:objects(C.object.treasureChest)) do
        if place.variant == variant then table.insert(list, place) end
    end
    return list
end

local function visitor(e: E.Visiting, variant: Kind): (W.Hero?, W.Object?, W.Player?)
    local hero, place = e.hero, e.object
    if not hero or not place or place.site ~= C.object.treasureChest or place.variant ~= variant then
        return nil, nil, nil
    end
    return hero, place, hero.owner
end

local function empty(place: W.Object, human: boolean)
    if human then W.ui:refresh() end
    place:remove(true)
end

return table.freeze({kind = kind, all = all, visitor = visitor, empty = empty})
