--!strict
-- Scripted map locations. Declare an image, footprint and name in
-- definitions.landmarks, then bind these handlers to Looking, Weighing
-- and Visiting. Stock WoG buildings use the same path.
local C = require("./catalog")
local E = require("./events")
local State = require("./state")
local W = require("./world")

export type Building = {
    read subtype: C.Landmark,
    -- An object of the game itself that is the same building.
    read also: C.Object?,
    -- The game's own visit to that object takes place too. The rule comes
    -- `first` or after it. What it is worth to the computer adds to `worth`.
    -- With `hint` it is described as the building, without as the game does.
    read shared: {read first: boolean, read hint: boolean}?,
    read name: (() -> string)?, -- defaults to the name in the declaration
    read hint: () -> string,
    -- What the building tells this hero in place of the hint.
    read status: ((W.Hero, W.Object) -> string)?,
    -- Why this hero gets nothing here now. Shown in place of the hint.
    read spent: ((W.Hero, W.Object) -> string?)?,
    -- What a visit is worth to a computer's hero, from 0.
    read worth: ((W.Hero, W.Object) -> number)?,
    -- The visit itself. After false a computer's hero stays away today.
    read visit: (W.Hero, W.Object, W.Player) -> boolean,
}

-- A landmark's key is independent of its sprite and current map number.
local function place(corner: W.Square, key: C.Landmark): boolean
    return corner:place(C.object.pyramid, key)
end

local function matches(obj: W.Object, key: C.Landmark): boolean
    return obj.site == C.object.pyramid and obj.variant == key
end

local function replace(obj: W.Object, key: C.Landmark): boolean
    return obj:replace(C.object.pyramid, key)
end

-- Weeks since the start, from 1.
local function week(): number
    return (W.game.day - 1) // 7 + 1
end

-- How the visit to an object of the game itself is shared, nothing for a
-- building that WoG adds.
local function shares(building: Building, place: W.Object): {read first: boolean, read hint: boolean}?
    return if place.site ~= C.object.pyramid then building.shared else nil
end

-- `feature` names the saved field for the day a computer's hero left
-- without a deal.
local function define(feature: string, buildings: {Building})
    local declined = State.hero(feature .. ".declined")

    local function find(place: W.Object?): (Building?, W.Object?)
        if not place then return nil, nil end
        -- The visitor may stand on the entrance.
        local kind = place.site
        local subtype: C.Landmark = if kind == C.object.pyramid then place.variant else C.landmark.none
        for _, one in ipairs(buildings) do
            if one.subtype == subtype or one.also == kind then return one, place end
        end
        return nil, nil
    end

    local function look(e: E.Looking, r: E.LookingResult)
        local building, place = find(e.object)
        if not building or not place then return end
        local shared = shares(building, place)
        if shared and not shared.hint then return end
        local hero = e.hero
        local text = building.hint()
        if hero then
            local spent = if building.spent then building.spent(hero, place) else nil
            if spent then
                text = spent
            elseif building.status then
                text = building.status(hero, place)
            end
        end
        local name = if building.name then building.name() else place.name
        r.text = name .. (if e.popup then "\n\n" else " ") .. text
    end

    local function weigh(e: E.Weighing, r: E.WeighingResult)
        local building, place = find(e.object)
        local hero = e.hero
        if not building or not place or not hero then return end
        local base = if shares(building, place) then e.value else 0
        r.value = base
        if not building.worth or declined:get(hero) == W.game.day then return end
        if building.spent and building.spent(hero, place) then return end
        r.value = base + building.worth(hero, place)
    end

    local function enter(building: Building, hero: W.Hero, place: W.Object, owner: W.Player)
        if not building.visit(hero, place, owner) and not owner.human then declined:set(hero, W.game.day) end
    end

    local function visit(e: E.Visiting, r: E.VisitingResult)
        local building, place = find(e.object)
        local hero = e.hero
        local owner = if hero then hero.owner else nil
        if not building or not place or not hero or not owner then return end
        local shared = shares(building, place)
        if shared and not shared.first then return end
        if not shared then
            r.handled = true
            place:markKnown(owner)
        end
        enter(building, hero, place, owner)
    end

    -- For Visited, if the game's own visit to a building comes first.
    local function follow(e: E.Visited, _: E.VisitedResult)
        local building, place = find(e.object)
        local hero = e.hero
        local owner = if hero then hero.owner else nil
        if not building or not place or not hero or not owner then return end
        local shared = shares(building, place)
        if shared and not shared.first then enter(building, hero, place, owner) end
    end

    return table.freeze({look = look, weigh = weigh, visit = visit, follow = follow})
end

-- Explain to a person why the visit ends without a deal.
local function refuse(text: string): boolean
    W.ui:message(text)
    return false
end

return table.freeze({define = define, refuse = refuse, week = week,
    place = place, matches = matches, replace = replace})
