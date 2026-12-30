--!strict
-- What a hero does on the map for the achievements, and what they give there.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local Goods = require("./mission_goods")
local Merits = require("./merits")
local words = require("../api/text").achievements

local sites, gold = C.object, C.resource.gold
local shrines = {sites.shrine1, sites.shrine2, sites.shrine3}
-- Places that teach a primary skill once.
local schools = {
    sites.arena, sites.defenseTower, sites.gardenOfRevelation, sites.library,
    sites.magicSchool, sites.mercCamp, sites.powerSchool, sites.warSchool,
}

-- Whether the hero could still earn something when the visit began.
local before = State.hero("achievements.before") :: State.Saved<W.Hero, C.Flag>
-- What the hero picked up, and what was in it.
export type Haul = number
local haul = table.freeze({none = 0, chest = 1, pile = 2})
local find = State.hero("achievements.find") :: State.Saved<W.Hero, Haul>
local resource = State.hero("achievements.resource") :: State.Saved<W.Hero, C.Resource>
local amount = State.hero("achievements.amount")

local function open(e: E.Clicked, r: E.ClickedResult)
    if not e.hero then return end
    r.handled = true
    Merits.board(e.hero)
end

local function chance(hero: W.Hero, place: W.Object): C.Flag
    local kind = place.site
    local open = false
    if table.find(schools, kind) then open = not place:visitedBy(hero)
    elseif kind == sites.dragonCity or (kind == sites.creatureBank and (place.variant < 13 or place.variant > 16)) then
        open = not place.emptied
    elseif table.find(shrines, kind) then open = hero.book and place.spell >= C.spell.first and not hero:knows(place.spell)
    elseif kind == sites.witchHut then open = place.lesson >= C.skill.first and hero:skill(place.lesson) == C.mastery.none
    elseif kind == sites.mine then open = place.owner == nil
    elseif kind == sites.seer then open = place.quest end
    return if open then C.flag.yes else C.flag.no
end

local function arrive(e: E.Visiting, _: E.VisitingResult)
    local hero, place = e.hero, e.object
    if not hero or not place then return end
    before:set(hero, chance(hero, place))
    find:set(hero, haul.none)
end

-- A treasure hunter finds more gold in a chest, a collector more in a pile.
local function take(e: E.Taking, _: E.TakingResult)
    local hero, place = e.hero, e.object
    if not hero or not place then return end
    if place.site == sites.treasureChest and place.variant == C.chest.ordinary then
        if place.artifact < C.item.first then
            local extra = Merits.effect(hero, "treasure") // 500 * 500
            if extra > 0 then place.amount = math.min(7500, place.amount + extra) end
        end
        find:set(hero, haul.chest)
        resource:set(hero, gold)
        amount:set(hero, place.amount)
    elseif place.site == sites.resource then
        local rank = Merits.rankOf(hero, "collector")
        local extra = rank // 4 + (if rank % 4 > 0 and G.roll(0, 3) < rank % 4 then 1 else 0)
        if extra > 0 then place.amount += extra * (if place.resource == gold then 100 else 1) end
        find:set(hero, haul.pile)
        resource:set(hero, place.resource)
        amount:set(hero, place.amount)
    end
end

-- The first owner of a mine finds the supplies that were left there.
local function supply(hero: W.Hero, owner: W.Player, mine: W.Object, human: boolean)
    local id = mine.resource
    local rank = Merits.rankOf(hero, "inspector")
    if rank == 0 or id < C.resource.first or id > gold then return end
    local found: C.Amount = math.min(rank * Goods.dailyProduction(id), 2147483647 - math.max(0, owner:resource(id)))
    if found <= 0 then return end
    owner:give(id, found)
    if human then W.ui:message(words.mineSupplies({hero = hero.name}), {id, found}) end
end

local function study(hero: W.Hero, human: boolean)
    local odds = Merits.effect(hero, "scholar")
    if odds == 0 or G.roll(0, 9) * 10 >= odds then return end
    local stat = G.roll(C.primary.attack, C.primary.knowledge)
    if hero:primaryRoom(stat) < 1 then return end
    hero:improve(stat, 1)
    if human then W.ui:message(words.extraLesson({hero = hero.name}), {C.picture.primarySkillAttack + stat, 1}) end
end

local function leave(e: E.Visited, _: E.VisitedResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not owner then return end
    local was, found = before:get(hero), find:get(hero)
    before:set(hero, C.flag.no)
    find:set(hero, haul.none)
    if found > haul.none then
        Merits.credit(hero, if found == haul.chest then "treasure" else "collector", 1, e.human,
            {resource = resource:get(hero), amount = amount:get(hero)})
        return
    end
    if was == C.flag.no or not place then return end
    local site = place.site
    if site == sites.dragonCity then
        if place.emptied then Merits.credit(hero, "dragonbane", 1, e.human) end
    elseif site == sites.creatureBank then
        if place.emptied then Merits.credit(hero, "raider", 1, e.human) end
    elseif table.find(shrines, site) then
        if hero:knows(place.spell) then Merits.credit(hero, "wisdom", 1, e.human) end
    elseif site == sites.witchHut then
        if hero:skill(place.lesson) > C.mastery.none then Merits.credit(hero, "witcher", 1, e.human) end
    elseif site == sites.seer then
        if not place.quest then Merits.credit(hero, "courier", 1, e.human) end
    elseif site == sites.mine then
        local lord = place.owner
        if lord and lord.color == owner.color then
            supply(hero, owner, place, e.human)
            Merits.credit(hero, "inspector", 1, e.human)
        end
    elseif table.find(schools, site) and place:visitedBy(hero) then
        study(hero, e.human)
        Merits.credit(hero, "scholar", 1, e.human)
    end
end

return table.freeze({open = open, arrive = arrive, take = take, leave = leave})
