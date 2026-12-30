--!strict
-- The places that In the Wake of Gods never had: warehouses of goods, the
-- Colosseum of the Magi, the Gazebo and the Spell Market. They are map objects
-- of two kinds of their own.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").foundation.abyss

local warehouse, abyss = 142, 144
-- What stands at the second kind of object, by its subtype.
export type Attraction = number
local attraction = table.freeze({colosseum = 2, gazebo = 6, market = 12})
local gold, mithril, picture = C.resource.gold, C.resource.mithril, C.picture
local tuition, lesson, spellPrice, soldLevel = 1000, 2000, 2000, 4
-- The rows of advevent.txt that the rules read, by their names in the engine.
export type EventText = number
local eventText = table.freeze({
    mysticalGarden = 92, shrine1Prefix = 127, shrine2Prefix = 128, shrine3Prefix = 129, shrineNoWisdomSuffix = 130,
    shrineNoSpellbookSuffix = 131, windmillResource = 170, shrineSpellKnownSuffix = 174,
})
-- Its only column.
export type Column = number
local column = table.freeze({message = 0})
local advent = "advevent.txt"

local depots = {
    words.wood, words.mercury, words.ore, words.sulfur,
    words.crystal, words.gems, words.gold, words.mithril,
}
local stocks = {10, 6, 10, 6, 6, 6, 2000, 2}

-- The two shelves of a Spell Market, each a spell counted from 1.
local shelves: {State.Saved<W.Object, C.Saved>} = {State.object("abyss.shelf1"), State.object("abyss.shelf2")}
-- The week, counted from 1, in which a hero has been to a place. A market
-- receives everybody again when it has new spells.
local function visits(hero: W.Hero): State.Saved<W.Object, C.Saved>
    return State.object("abyss.visitor" .. tostring(hero.id))
end
local function used(hero: W.Hero, place: W.Object): boolean
    local week = visits(hero):get(place)
    return week > 0 and (place.variant ~= attraction.market or week == Site.week())
end

local function restock()
    local list: {C.Spell} = {}
    for id = 0, 69 do
        local spell = W.game:spell(id)
        if spell and spell.level == soldLevel and not spell.banned then table.insert(list, id) end
    end
    for _, place in ipairs(W.game:objects(abyss)) do
        if place.variant ~= attraction.market then continue end
        local left = table.clone(list)
        for _, shelf in ipairs(shelves) do
            local spell = if #left > 0 then table.remove(left, G.roll(1, #left)) else nil
            shelf:set(place, if spell then spell + 1 else 0)
        end
    end
    for _, place in ipairs(W.game:objects(warehouse)) do
        local kind = place.variant
        if kind < 0 or kind >= #stocks then continue end
        if kind == mithril and not G.enabled("mithril") then kind = gold end
        place:fill(kind, stocks[kind + 1])
    end
end

local function begin(_: E.MapPrepared, _: E.MapPreparedResult) restock() end
local function week(_: E.WeekStarted, _: E.WeekStartedResult) restock() end

local function wording(name: string): string
    return W.game:wording("RMG.objectGeneration." .. tostring(abyss) .. "." .. tostring(attraction.market) .. "." .. name) or ""
end

local function title(place: W.Object): string
    if place.site == warehouse then
        local name = depots[place.variant + 1]
        return if name then name() else place.name
    elseif place.variant == attraction.colosseum then return words.colosseum()
    elseif place.variant == attraction.gazebo then return words.gazebo()
    elseif place.variant == attraction.market then return wording("name") end
    return place.name
end

local function look(e: E.Looking, r: E.LookingResult)
    local place, hero = e.object, e.hero
    if not place or e.label or (place.site ~= warehouse and place.site ~= abyss) then return end
    local wide, visited, unvisited = if e.popup then "\n\n" else " ", 353, 354
    r.text = title(place)
    local seen: boolean? = nil
    if place.site == warehouse then
        if e.player and place:known(e.player) then seen = true end
    else
        if place.variant == attraction.market then r.text ..= (if e.popup then "\n" else " ") .. wording("text.hint") end
        if hero then seen = used(hero, place) end
    end
    if seen ~= nil then r.text ..= wide .. (W.game:phrase(if seen then visited else unvisited, {}) or "") end
    local lord = place.owner
    if lord and lord.alive then r.text ..= (if e.popup then "\n" else " - ") .. lord.banner end
end

-- The spells that a hero could buy now, or a row of the merchant's excuses.
type Ware = {read shelf: number, read spell: W.Spell}
local function wares(hero: W.Hero, place: W.Object): ({Ware}, string?)
    local list: {Ware} = {}
    if used(hero, place) then return list, "visited" end
    local empty, known = true, true
    for i, shelf in ipairs(shelves) do
        local spell = W.game:spell(shelf:get(place) - 1)
        if not spell then continue end
        empty = false
        if hero:knows(spell.id) then continue end
        known = false
        if spell.level <= hero:skill(C.skill.wisdom) + 2 then table.insert(list, {shelf = i, spell = spell}) end
    end
    local owner = hero.owner
    if empty then return list, "noSpells"
    elseif not hero.book then return list, "noSpellBook"
    elseif known then return list, "learned"
    elseif #list == 0 then return list, "noWisdom"
    elseif not owner or owner:resource(gold) < spellPrice then return list, "noMoney" end
    return list, nil
end

local function buy(hero: W.Hero, place: W.Object, owner: W.Player, human: boolean)
    local list, excuse = wares(hero, place)
    local text = "{" .. title(place) .. "}" .. wording("text." .. (excuse or "visit"))
    if excuse then
        if human then W.ui:message(text) end
        return
    end
    local choice: number? = nil
    if human then
        local pictures: {number} = {}
        for _, ware in ipairs(list) do
            table.insert(pictures, picture.spell)
            table.insert(pictures, ware.spell.id)
        end
        choice = W.ui:choose(text, pictures, true)
    else
        for i, ware in ipairs(list) do
            if hero:spellWorth(ware.spell.id) > 0 then choice = i end
        end
    end
    local ware = if choice then list[choice] else nil
    if not ware then return end
    owner:take(gold, spellPrice)
    hero:teach(ware.spell.id)
    visits(hero):set(place, Site.week())
    -- What is left stands on the first shelf.
    if ware.shelf == 1 then shelves[1]:set(place, shelves[2]:get(place)) end
    shelves[2]:set(place, 0)
end

-- What a hero can choose at the Colosseum.
export type Prize = number
local prize = table.freeze({power = 1, knowledge = 2})

local function perform(hero: W.Hero, place: W.Object, human: boolean)
    local again = used(hero, place)
    local text = "{" .. title(place) .. "}" .. (if again then words.returnArena() else words.enterArena())
    if again then
        if human then W.ui:message(text) end
        return
    end
    local power, knowledge = C.primary.power, C.primary.knowledge
    local choice: Prize? = if hero:rawPrimary(knowledge) < hero:rawPrimary(power) then 2 else 1
    if human then choice = W.ui:choose(text, {picture.primarySkillPower, 2, picture.primarySkillKnowledge, 2}, true) end
    if not choice then return end
    visits(hero):set(place, Site.week())
    hero:improve(if choice == 1 then power else knowledge, 2)
end

local function donate(hero: W.Hero, place: W.Object, owner: W.Player, human: boolean)
    local again, poor = used(hero, place), owner:resource(gold) < tuition
    local text = "{" .. title(place) .. "}"
        .. (if again then words.asleep() elseif poor then words.tooPoor() else words.donation())
    if again or poor then
        if human then W.ui:message(text) end
        return
    end
    local experience = hero:experienceFrom(lesson)
    if human and not W.ui:ask(text, {picture.experience, experience, gold, -100000 - tuition}) then return end
    owner:take(gold, tuition)
    visits(hero):set(place, Site.week())
    hero:addExperience(experience, false)
end

local function unload(place: W.Object, owner: W.Player, human: boolean)
    local kind, amount = place.resource, place.amount
    local text = "{" .. title(place) .. "}" .. (if amount > 0 then words.stocked() else words.empty())
    if amount > 0 then place:collect(owner) end
    place:markKnown(owner)
    if human then W.ui:message(text, if amount > 0 then {kind, amount} else {}) end
end

local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner then return end
    if place.site == warehouse then unload(place, owner, e.human)
    elseif place.site ~= abyss then return
    elseif place.variant == attraction.market then buy(hero, place, owner, e.human)
    elseif place.variant == attraction.colosseum then perform(hero, place, e.human)
    elseif place.variant == attraction.gazebo then donate(hero, place, owner, e.human)
    else return end
    r.handled = true
    if e.human then W.ui:refresh() end
end

local function scaled(value: number): number
    return (math.modf(value / 10000))
end

local function weigh(e: E.Weighing, r: E.WeighingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner then return end
    if place.site == warehouse then
        -- The computer counts a bar as 500 gold.
        local kind, amount = place.resource, place.amount
        if kind >= 0 and kind <= gold then r.value = scaled(amount * owner:worth(kind))
        elseif kind == mithril then r.value = scaled(500 * amount * owner:worth(gold)) end
    elseif place.site == abyss then
        r.value = 0
        if place.variant == attraction.market then
            local list, excuse = wares(hero, place)
            local worth = 0
            for _, ware in ipairs(if excuse then {} else list) do worth += hero:spellWorth(ware.spell.id) end
            if worth > 0 then r.value = worth - scaled(owner:worth(gold) * spellPrice) end
        elseif used(hero, place) then return
        elseif place.variant == attraction.colosseum then r.value = scaled(hero.experienceWorth * 2 * hero.levelStep)
        elseif place.variant == attraction.gazebo and owner:resource(gold) >= tuition then
            r.value = scaled(hero.experienceWorth * lesson - owner:worth(gold) * tuition)
        end
    end
end

-- Shrines that a mod has added have texts of their own. The second kind asks
-- for a hero of the fifteenth level.
local shrines: {[C.Object]: EventText} = {[C.object.shrine1] = 127, [C.object.shrine2] = 128, [C.object.shrine3] = 129}
local function worship(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner or not shrines[place.site] or place.variant <= 0
        or place.site == C.object.shrine3 then return end
    local spell = W.game:spell(place.spell)
    if not spell then return end
    r.handled = true
    place:markKnown(owner)
    local game = W.game
    local base = "RMG.objectGeneration." .. tostring(place.site) .. "." .. tostring(place.variant) .. ".text."
    local text = (game:wording(base .. "visit") or game:cell(advent, shrines[place.site], 0 :: Column) or "")
        .. "{" .. spell.name .. "}."
    local refusal: string? = nil
    if hero:knows(spell.id) then refusal = game:cell(advent, 174 :: EventText, 0 :: Column)
    elseif not hero.book then refusal = game:cell(advent, 131 :: EventText, 0 :: Column)
    elseif place.site == C.object.shrine2 and hero.level < 15 then refusal = game:wording(base .. "level")
    elseif spell.level > hero:skill(C.skill.wisdom) + 2 then refusal = game:cell(advent, 130 :: EventText, 0 :: Column) end
    if refusal then
        if e.human then W.ui:message(text .. refusal) end
        return
    end
    if e.human then W.ui:message(text, {picture.spell, spell.id}) end
    hero:teach(spell.id)
end

return table.freeze({
    attraction = attraction, prize = prize, eventText = eventText, column = column,
    title = title, begin = begin, week = week, look = look, visit = visit, weigh = weigh, worship = worship})
