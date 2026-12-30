--!strict
-- The encounters that bare land hides. Returning with enough money or loading
-- a game never draws the price, the guards or the lesson again.
local State = require("../api/state")
local W = require("../api/world")

export type Site = {
    -- 1 stash, 2 merchant, 3 instructor, 4 mentor, 5 ghost, 6 necromancer,
    -- 7 hoarder, 8 conflict, 9 assassins.
    read kind: number,
    -- What the rest means depends on the kind, see patrol_routes.
    read resource: number, read quantity: number, read unit: number, read other: number,
    read subtype: number, read variant: number,
}

local field = State.square
local kind, resource, quantity = field("night_patrols.kind"), field("night_patrols.resource"), field("night_patrols.quantity")
local unit, other = field("night_patrols.unit"), field("night_patrols.other")
local subtype, variant = field("night_patrols.subtype"), field("night_patrols.variant")

local function at(square: W.Square): Site?
    if kind:get(square) == 0 then return nil end
    return {
        kind = kind:get(square), resource = resource:get(square), quantity = quantity:get(square),
        unit = unit:get(square) - 1, other = other:get(square) - 1,
        subtype = subtype:get(square), variant = variant:get(square),
    }
end

local function hide(square: W.Square, site: Site)
    kind:set(square, site.kind)
    resource:set(square, site.resource)
    quantity:set(square, site.quantity)
    unit:set(square, site.unit + 1)
    other:set(square, site.other + 1)
    subtype:set(square, site.subtype)
    variant:set(square, site.variant)
end

local function forget(square: W.Square)
    for _, one in ipairs({kind, resource, quantity, unit, other, subtype, variant}) do one:set(square, 0) end
end

return table.freeze({at = at, hide = hide, forget = forget})
