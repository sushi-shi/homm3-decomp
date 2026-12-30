--!strict
-- The encounters that bare land hides. Returning with enough money or loading
-- a game never draws the price, the guards or the lesson again.
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")

-- What a hero can meet at night.
export type Encounter = number
local encounter = table.freeze({
    none = 0, stash = 1, merchant = 2, instructor = 3, mentor = 4, spirit = 5, necromancer = 6, collector = 7,
    conflict = 8, captives = 9,
})
export type Site = {
    read kind: Encounter,
    -- What the rest means depends on the kind, see patrol_routes.
    read resource: C.Resource, read quantity: C.Amount, read unit: C.Creature, read other: C.Creature,
    read subtype: C.Amount, read variant: C.Amount,
}

local field = State.square
local kind, resource, quantity = field("night_patrols.kind") :: State.Saved<W.Square, Encounter>,
    field("night_patrols.resource"), field("night_patrols.quantity")
local unit, other = field("night_patrols.unit"), field("night_patrols.other")
local subtype, variant = field("night_patrols.subtype"), field("night_patrols.variant")

local function at(square: W.Square): Site?
    if kind:get(square) == encounter.none then return nil end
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
    for _, one: State.Saved<W.Square, C.Saved> in ipairs({kind, resource, quantity, unit, other, subtype, variant}) do
        one:set(square, C.saved.none)
    end
end

return table.freeze({encounter = encounter, at = at, hide = hide, forget = forget})
