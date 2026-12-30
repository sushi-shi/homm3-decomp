--!strict
-- The buildings that WoG adds to a map. They are map objects of the kind
-- "pyramid" and differ in the subtype. A feature describes its buildings
-- here and binds the three handlers to Looking, Weighing and Visiting.
local C = require("./catalog")
local E = require("./events")
local State = require("./state")
local W = require("./world")

-- The buildings, by the subtype of their pyramid. The pyramid itself is the
-- game's own. The four Sphinxes ask a riddle.
export type Landmark = number
local landmark = table.freeze({
    none = -1, pyramid = 0, venus = 2, mysteriousDwelling = 3, junkMerchant = 8, arcaneTower = 9,
    sandSphinx = 10, otherSphinx = 11, grassSphinx = 12, snowSphinx = 13, airMushroom = 14, deathChamber = 15,
    waterMushroom = 18, transformationAltar = 20, summoningStones = 21, forgottenShrine = 22, earthMushroom = 23,
    almsHouse = 24, fireMushroom = 29, hydromel = 30, battleAcademy = 32, palaceOfDreams = 33, berserker = 48,
    fishingWell = 49, livingSkull = 50, marketOfTime = 51, workshop = 52, adventureCave = 57, schoolOfWizardry = 62,
    emeraldTower = 65, mirror = 66,
})

export type Building = {
    read subtype: Landmark,
    -- An object of the game itself that is the same building.
    read also: C.Object?,
    -- The game's own visit to that object takes place too. The rule comes
    -- `first` or after it. What it is worth to the computer adds to `worth`.
    -- With `hint` it is described as the building, without as the game does.
    read shared: {read first: boolean, read hint: boolean}?,
    read name: () -> string,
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
        local subtype: Landmark = if kind == C.object.pyramid then place.variant else -1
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
        r.text = building.name() .. (if e.popup then "\n\n" else " ") .. text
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

return table.freeze({define = define, refuse = refuse, landmark = landmark, week = week})
