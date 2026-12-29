--!strict
-- The buildings that WoG adds to a map. They are map objects of the kind
-- "pyramid" and differ in the subtype. A feature describes its buildings
-- here and binds the three handlers to Looking, Weighing and Visiting.
local C = require("./catalog")
local E = require("./events")
local State = require("./state")
local W = require("./world")

export type Building = {
    read subtype: number,
    -- An object of the game itself that is the same building.
    read also: number?,
    read name: () -> string,
    read hint: () -> string,
    -- Why this hero gets nothing here now. Shown in place of the hint.
    read spent: ((W.Hero, W.Object) -> string?)?,
    -- What a visit is worth to a computer's hero, from 0.
    read worth: ((W.Hero, W.Object) -> number)?,
    -- The visit itself. After false a computer's hero stays away today.
    read visit: (W.Hero, W.Object, W.Player) -> boolean,
}

local subtypes = table.freeze({
    venus = 2, dwelling = 3, merchant = 8, tower = 9, air = 14, chamber = 15, water = 18,
    altar = 20, stones = 21, shrine = 22, earth = 23, alms = 24, fire = 29, hydromel = 30,
    academy = 32, palace = 33, berserker = 48, well = 49, skull = 50, market = 51,
    workshop = 52, cave = 57, school = 62, sacrifice = 65, mirror = 66,
})

-- Weeks since the start, from 1.
local function week(): number
    return (W.game.day - 1) // 7 + 1
end

-- `feature` names the saved field for the day a computer's hero left
-- without a deal.
local function define(feature: string, buildings: {Building})
    local declined = State.hero(feature .. ".declined")

    local function find(place: W.Object?): (Building?, W.Object?)
        if not place then return nil, nil end
        local kind = place.kind
        local subtype = if kind == C.object.pyramid then place.subtype else -1
        for _, one in ipairs(buildings) do
            if one.subtype == subtype or one.also == kind then return one, place end
        end
        return nil, nil
    end

    local function look(e: E.Looking, r: E.LookingResult)
        local building, place = find(e.object)
        if not building or not place then return end
        local hero = e.hero
        local spent = if hero and building.spent then building.spent(hero, place) else nil
        r.text = building.name() .. (if e.popup then "\n\n" else " ") .. (spent or building.hint())
    end

    local function weigh(e: E.Weighing, r: E.WeighingResult)
        local building, place = find(e.object)
        local hero = e.hero
        if not building or not place or not hero then return end
        r.value = 0
        if not building.worth or declined:get(hero) == W.game.day then return end
        if building.spent and building.spent(hero, place) then return end
        r.value = building.worth(hero, place)
    end

    local function visit(e: E.Visiting, r: E.VisitingResult)
        local building, place = find(e.object)
        local hero = e.hero
        local owner = if hero then hero.owner else nil
        if not building or not place or not hero or not owner then return end
        r.handled = true
        place:markSeen(owner)
        if not building.visit(hero, place, owner) and not e.human then
            declined:set(hero, W.game.day)
        end
    end

    return table.freeze({look = look, weigh = weigh, visit = visit})
end

-- Explain to a person why the visit ends without a deal.
local function refuse(text: string): boolean
    W.ui:message(text)
    return false
end

return table.freeze({define = define, refuse = refuse, subtypes = subtypes, week = week})
