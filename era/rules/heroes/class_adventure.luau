--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local specialty = require("./hero_armies").specialty
local A = require("./class_traits")

local sites = C.object

local reviewSites = {sites.pandorasBox, sites.event, sites.scholar, sites.seerHut, sites.university, sites.witchHut}
local lessonOdds = {25, 28, 33, 35, 40}
local lessons: {[number]: {number}} = {
    [sites.arena] = {0, 1},
    [sites.schoolOfWar] = {0, 1},
    [sites.schoolOfMagic] = {2, 3},
    [sites.marlettoTower] = {1, 1},
    [sites.gardenOfRevelation] = {3, 3},
    [sites.mercenaryCamp] = {0, 0},
    [sites.schoolOfPower] = {2, 2},
    [sites.library] = {0, 3},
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
        and (site == sites.marketOfTime or (site == sites.pyramid and place.variant == 51))
    if market or (e.human and (A.oneOf(site, reviewSites) or (town and town.faction == C.faction.conflux))) then
        hero:reviewClass()
    end
    local learning, lesson = hero:rank(C.skill.learning), lessons[site]
    if learning == 0 or not lesson or sum(hero) <= lore:get(hero) then return end
    local special = hero.specialty == specialty.secondary and hero.specialtySubject == C.skill.learning
    if not A.chance(lessonOdds[learning] + (if special then 15 else 0)) then return end
    local stat = G.roll(lesson[1], lesson[2])
    if hero:primaryRoom(stat) < 1 then return end
    hero:improve(stat, 1)
    if e.human then
        W.ui:message(T.advanced_classes.adventure.extraLesson({hero = hero.name}), {C.picture.attack + stat, 1})
    end
end

-- What a step on the way cost, or more plunder at the end of it. Explorers and
-- Hunters of the fourth class level have one or the other. How much more in
-- units of the find, 0 after a rest.
local function plunder(hero: W.Hero, low: number, high: number): number
    local career = A.following(hero)
    if career.level < 4 or (career.path ~= A.Explorer and career.path ~= A.Hunter) then return 0 end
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
        or (site == sites.monster and A.following(hero).level == 5) then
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
    elseif place.site == sites.treasureChest and place.variant == 0 and place.artifact < 0 then
        local navigation, increase = hero:rank(C.skill.navigation), 0
        if navigation > 0 then
            increase = if navigation >= 5 then 3 elseif navigation >= 3 then 2 else 1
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

local function appeal(h: E.Adventurer): {probability: number, extra: number, rate: number}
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
    return if A.enabled(A.ClassicDiplomacy) then 250 else 200
end

local function timeMarket(e: E.TimeMarket, r: E.TimeMarketResult)
    local text, fee = T.advanced_classes.adventure, 1000
    r.accept = "Continue"
    r.cancel = "Stop"
    if e.phase == "welcome" then
        r.text = text.marketWelcome({gold = fee})
    elseif e.phase == "choose" then
        r.text = text.marketChoose()
    elseif e.phase == "forgotten" then
        r.text = text.marketForgotten({skill = A.lessonName(e.skill)})
        r.accept = "Done"
    else
        local rank, skill = A.rankName[e.rank], A.lessonName(e.skill)
        local offer = {rank = rank, skill = skill, gold = fee}
        if e.gold < fee then
            r.text = text.marketPoor(offer)
            return
        end
        r.go = true
        if e.count >= 2 then
            r.cost = fee
            r.lower = G.roll(1, 3) == 1
        end
        if r.lower and e.rank == 1 then
            r.text = text.marketLastRank({rank = rank, skill = skill})
            r.accept = "Done"
        else
            if e.count < 2 then
                r.text = text.marketOffer(offer)
            elseif r.lower then
                r.text = text.marketLowered(offer)
            else
                r.text = text.marketUnchanged(offer)
            end
            r.accept = text.marketPay({gold = fee})
        end
    end
end

local function growthRank(h: E.Adventurer): number
    if A.count(A.sets.Traveler, h.worn) ~= 3 then return 0 end
    return math.min(5, h.victories[2] // 20)
end

local function findRegalia(e: E.BattleRecipient, r: E.FieldAward)
    local h = e.leader
    if h.level < 20 or not h.human then return end
    local fortune = A.count(A.sets.Fortune, h.worn) >= 4
    for i = 0, 2 do
        local path = bit32.lshift(1, i)
        local own = h.career.path == path and h.career.level >= 4
        if not own and not fortune then continue end
        local chance = 2
        if own and h.career.level == 5 then chance += 1 end
        if h.worn[C.item.cardsOfProphecy] then chance += 1 end
        -- Only the first missing piece of each eligible set gets a roll.
        for _, id in ipairs(A.regalia[i]) do
            local token = id - C.item.blankHelmet + 1
            if bit32.btest(e.claimed, bit32.lshift(1, token - 1)) then continue end
            if not A.chance(chance) then break end
            r.kind = "stow"
            r.token = token
            r.item = id
            r.show = "map"
            r.text = T.advanced_classes.adventure.regalia({path = A.pathName[path]})
            return
        end
    end
end

-- Both surviving bearers get a draw before the attacking hero opens the
-- tomes. Each following award sees the new level and current equipment.
local function spoils(e: E.BattleReward, out: E.BattleRewardResult)
    local hero, r = e.recipient, out.field
    local h, text = hero.leader, T.advanced_classes.adventure
    if e.human then
        if e.step == 0 then out.next = "defender"
        elseif e.step < 5 then out.next = "attacker" end
    end
    if not hero.retained then return end
    if e.step == 5 or not e.human then
        r.progress.battle = true
        r.progress.duel = e.defender >= 0
        r.progress.chamber = e.side == 0 and hero.guarding
        for i = 0, 2 do
            if h.victories[i] >= h.level then continue end
            local complete = true
            for _, item in ipairs(A.regalia[i]) do
                if not h.worn[item] then complete = false end
            end
            r.progress.sets[i] = complete
        end
    elseif e.step < 2 then
        r.progress.ring = hero.side == e.side and h.worn[C.item.ringOfTheMagi] and hero.rings < h.level
        if not h.worn[C.item.cornucopia] then return end
        local n = h.level // 10 + 1
        r.kind = "resource"
        r.item = G.roll(0, C.resource.gold)
        r.amount = if r.item < C.resource.gold then n + G.roll(0, 3) else n * 500 + 1000 + G.roll(0, 1500)
        r.show = if h.human then "map" else "none"
        r.text = text.cornucopia({hero = hero.name})
    elseif e.step == 2 then
        if A.count(A.sets.Tomes, h.worn) ~= 4 then return end
        r.kind = "experience"
        r.amount = 1000 + 5 * (math.min(hero.experience, 15000000) // 500)
        r.show = "map"
        r.text = text.elementalTomes()
    elseif e.step == 3 then
        if A.count(A.sets.Battle, h.worn) ~= 5 or not A.chance(30) then return end
        r.kind = "primary"
        r.item = G.roll(0, 3)
        r.show = "map"
        r.text = text.battleSet()
    elseif e.step == 4 and hero.atTurn then
        findRegalia(hero, r)
    end
end

local function supplies(e: E.BattleReward, r: E.FieldAward)
    local hero, text = e.recipient, T.advanced_classes.adventure
    local h = hero.leader
    if not hero.retained then return end
    if e.step == 0 then
        if e.side ~= 0 or not hero.guarding or not h.worn[C.item.statesmansMedal] then return end
        r.kind = "resource"
        r.item = C.resource.gold
        r.amount = (1000 + 200 * h.level) * (if vestments(h) then 2 else 1)
        r.show = if e.human and hero.seated then "notice" else "none"
        r.text = text.medal({gold = r.amount})
    elseif hero.selected then
        if not h.worn[C.item.bootsOfPolarity] or not A.chance(25) then return end
        r.kind = "movement"
        r.amount = 250
        r.show = if e.human then "notice" else "none"
        r.text = text.boots({movement = r.amount})
    end
end

return table.freeze({
    visited = visited, approach = approach, take = take, timeMarket = timeMarket,
    spoils = spoils, supplies = supplies,
    growthRank = growthRank, appeal = appeal, diplomacyPrice = diplomacyPrice,
})
