--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local State = require("../api/state")
local A = require("./class_traits")
local Career = require("./class_career")
local Records = require("./class_records")

local sites = C.object

local reviewSites = {sites.pandorasBox, sites.event, sites.scholar, sites.seerHut, sites.university, sites.witchHut}
local lessonOdds = {25, 28, 33, 35, 40}
local lessons: {[C.Object]: {C.Primary}} = {
    [sites.arena] = {C.primary.attack, C.primary.defense},
    [sites.schoolOfWar] = {C.primary.attack, C.primary.defense},
    [sites.schoolOfMagic] = {C.primary.power, C.primary.knowledge},
    [sites.marlettoTower] = {C.primary.defense, C.primary.defense},
    [sites.gardenOfRevelation] = {C.primary.knowledge, C.primary.knowledge},
    [sites.mercenaryCamp] = {C.primary.attack, C.primary.attack},
    [sites.starAxis] = {C.primary.power, C.primary.power},
    [sites.library] = {C.primary.attack, C.primary.knowledge},
}

-- The sum of the primary skills when a visit began.
local lore = State.hero("careers.lore")
local function sum(hero: W.Hero): number
    local total = 0
    for stat = 0, 3 do total += hero:rawPrimary(stat) end
    return total
end

local function visited(e: E.Visited, _: E.VisitedResult)
    local hero, place = e.hero, e.object
    if not hero or not hero.owner or not place then return end
    local site, town = place.site, place.town
    -- A visit to the Market of Time, a building of WoG or one of the game.
    local market = G.enabled("market_of_time")
        and (site == sites.marketOfTime or (site == sites.pyramid and place.variant == C.landmark.market))
    if market or (e.human and (A.oneOf(site, reviewSites) or (town and town.faction == C.faction.conflux))) then
        Career.review(hero, hero.owner ~= nil and hero.owner.present)
    end
    local learning, lesson = hero:rank(C.skill.learning), lessons[site]
    if learning == 0 or not lesson or sum(hero) <= lore:get(hero) then return end
    local special = hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == C.skill.learning
    if not A.chance(lessonOdds[learning] + (if special then 15 else 0)) then return end
    local stat = G.roll(lesson[1], lesson[2])
    if hero:primaryRoom(stat) < 1 then return end
    hero:improve(stat, 1)
    if e.human then
        W.ui:message(T.advanced_classes.adventure.extraLesson({hero = hero.name}), {N.statPicture(stat), 1})
    end
end

-- What a step on the way cost, or more plunder at the end of it. Explorers and
-- Hunters of the fourth class level have one or the other. How much more in
-- units of the find, 0 after a rest.
local function plunder(hero: W.Hero, low: number, high: number): number
    local career = A.following(hero)
    if career.level < C.mastery.master or (career.path ~= A.path.explorer and career.path ~= A.path.hunter) then
        return 0
    end
    if A.chance(50) then
        local cost = hero.lastStep
        local refund = if cost < 150 then cost else cost - cost // 2
        if refund > 0 then hero.movement += refund end
        return 0
    end
    return if high > 0 then G.roll(low, high) else 0
end

local function approach(e: E.Visiting, _: E.VisitingResult)
    local hero, place = e.hero, e.object
    if not hero or not place then return end
    lore:set(hero, sum(hero))
    local site, month = place.site, W.game.month
    if site == sites.creatureBank then
        local extra = 1000 * plunder(hero, 1, month + 1)
        if extra > 0 then place:setPrize(C.resource.gold, place:prize(C.resource.gold) + extra) end
    elseif site == sites.campfire then
        local extra = plunder(hero, 0, month)
        if extra > 0 then place.amount += extra end
    elseif site == sites.artifact or site == sites.mine
        or (site == sites.monster and A.following(hero).level == C.mastery.grandmaster) then
        plunder(hero, 0, 0)
    end
end

-- A noble hero is offered more of a chest.
local function take(e: E.Taking, _: E.TakingResult)
    local hero, place = e.hero, e.object
    if not hero or not place then return end
    if place.site == sites.resource then
        local extra = plunder(hero, 0, W.game.month)
        if extra > 0 then place.amount += extra * (if place.resource == C.resource.gold then 100 else 1) end
    elseif place.site == sites.treasureChest and place.variant == C.chest.ordinary and place.artifact < 0 then
        local navigation, increase = hero:rank(C.skill.navigation), 0
        if navigation > 0 then
            increase = if navigation >= C.mastery.grandmaster then 3 elseif navigation >= C.mastery.expert then 2 else 1
            if hero:wears(C.item.diplomatsRing) then increase += 1 end
            local pieces = 0
            for _, id in ipairs(A.sets.Diplomats.items) do
                if hero:wears(id) then pieces += 1 end
            end
            if pieces == 3 then increase += 1 end
        end
        local gold = math.min(7500 - place.amount, 500 * (increase + plunder(hero, 1, 3)))
        if gold <= 0 then return end
        place.amount += gold
        if e.human then W.ui:message(T.advanced_classes.adventure.extraGold({gold = gold})) end
    end
end

-- All three parts of the Diplomat's Vestments.
local function vestments(h: Records.Adventurer): boolean
    return A.count(A.sets.Diplomats, h.worn) == 3
end

local function appeal(h: Records.Adventurer): {probability: number, extra: number, rate: number}
    local probability = A.rankValue(C.skill.diplomacy, h.career.skills[C.skill.diplomacy])
    local extra, rate = 4, 100
    local multiplier = if vestments(h) then 2 else 1
    if h.worn[C.item.statesmansMedal] then rate -= multiplier * 15 end
    if h.worn[C.item.diplomatsRing] then probability += multiplier * 10 end
    if h.worn[C.item.ambassadorsSash] then extra += multiplier * 2 end
    if h.specialty == C.skill.diplomacy then
        probability += 1 + h.level // 4
        extra += 1 + h.level // 10
        rate -= 1 + h.level // 2
    end
    return {probability = math.min(probability, 100), extra = extra, rate = math.max(1, rate)}
end

local function diplomacyPrice(): number
    return if A.enabled(A.choice.classicDiplomacy) then 250 else 200
end

local function growthRank(h: Records.Adventurer): number
    if A.count(A.sets.Traveler, h.worn) ~= 3 then return 0 end
    return math.min(5, h.victories[A.track.explorer] // 20)
end

return table.freeze({
    visited = visited, approach = approach, take = take, vestments = vestments,
    growthRank = growthRank, appeal = appeal, diplomacyPrice = diplomacyPrice,
})
