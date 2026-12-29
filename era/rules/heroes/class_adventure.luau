--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local State = require("../api/state")

local sites = {
    arena = 4, artifact = 5, pandora = 6, campfire = 12, bank = 16, tower = 23, event = 26,
    garden = 32, library = 41, magicSchool = 47, camp = 51, mine = 53, monster = 54,
    obelisk = 57, axis = 61, pile = 79, scholar = 81, seer = 83, town = 98,
    chest = 101, university = 104, warSchool = 107, witch = 113,
}

local function enter(e: E.AdventureEnter, r: E.AdventureEnterResult)
    if not e.classes then return end
    if e.visit.human and e.visit.object == sites.obelisk then r.task = "clue" end
    if e.visit.object == sites.chest and e.visit.subtype == 7 then r.task = "opal" end
end

local reviewSites = {sites.pandora, sites.event, sites.scholar, sites.seer, sites.university, sites.witch}
local lessonOdds = {25, 28, 33, 35, 40}
local lessons: {[number]: {number}} = {
    [sites.arena] = {0, 1},
    [sites.warSchool] = {0, 1},
    [sites.magicSchool] = {2, 3},
    [sites.tower] = {1, 1},
    [sites.garden] = {3, 3},
    [sites.camp] = {0, 0},
    [sites.axis] = {2, 2},
    [sites.library] = {0, 3},
}

local function visited(e: E.AdventureEnd, r: E.AdventureEndResult)
    if not e.classes or not e.arrived then return end
    local site = e.visit.object
    if e.market or (e.visit.human and (A.oneOf(site, reviewSites) or (site == sites.town and e.town == 8))) then
        r.task = "review"
    end
    if e.learning == 0 or e.progress.flags == e.progress.previousFlags then return end
    local lesson = lessons[site]
    if not lesson or not A.chance(lessonOdds[e.learning] + (if e.specialty == C.skill.learning then 15 else 0)) then return end
    local stat = G.roll(lesson[1], lesson[2])
    if e.room[stat] == 0 then return end
    r.change.primary[stat] = 1
    r.picture.kind = 31 + stat
    r.picture.id = 1
    r.text = T.advanced_classes.adventure.extraLesson({hero = e.name})
end

local function vestments(h: E.Adventurer): boolean
    return A.count(A.sets.Diplomats, h.worn) == 3
end

local plunderSites = {sites.artifact, sites.campfire, sites.bank, sites.mine, sites.pile}

local function quote(e: E.AdventureQuote, r: E.AdventureQuoteResult)
    if not e.classes then return end
    local h, goods = e.leader, e.goods
    local navigation = h.career.skills[C.skill.navigation]
    local increase = r.increase
    if goods.kind == "chest" and navigation > 0 then
        increase = if navigation >= 5 then 3 elseif navigation >= 3 then 2 else 1
        if h.worn[C.item.diplomatsRing] then increase += 1 end
        if vestments(h) then increase += 1 end
    end
    local site = e.visit.object
    if h.career.level >= 4 and (h.career.path == A.Explorer or h.career.path == A.Hunter)
        and ((site == sites.monster and h.career.level == 5) or (site == sites.chest and e.visit.subtype == 0)
            or A.oneOf(site, plunderSites))
    then
        if A.chance(50) then
            local cost = math.max(0, goods.saved - goods.movement)
            local refund = if cost < 150 then cost else cost - cost // 2
            r.refund = math.clamp(refund - goods.refund, 0, 1000000)
        elseif goods.kind == "bank" then
            increase = 1000 * G.roll(1, e.month + 1)
        elseif goods.kind == "chest" then
            increase += G.roll(1, 3)
        elseif goods.kind == "pile" or goods.kind == "fire" then
            increase = G.roll(0, e.month)
        end
    end
    r.increase = math.max(0, math.min(increase, goods.limit - goods.quantity))
    if goods.kind == "chest" and r.increase ~= 0 then
        r.prompt = T.advanced_classes.adventure.extraGold({gold = r.increase * goods.unit})
    end
end

local growth = {
    {6, 4, 3, 2, 1, 0, 0},
    {9, 5, 4, 3, 2, 1, 0},
    {14, 6, 5, 4, 3, 2, 1},
    {20, 10, 6, 5, 4, 3, 1},
    {25, 15, 10, 8, 6, 4, 2},
    {40, 30, 25, 20, 15, 10, 2},
    {80, 40, 35, 30, 25, 15, 4},
}

local hero = State.record()
local nextLevy = hero.counter()
local declinedUntil = hero.counter()
local town = State.record()
local nextPlunder = town.counter()

local function nobility(e: E.TownRecruits, r: E.TownRecruitsResult)
    local text = T.advanced_classes.adventure
    local h = e.leader
    local row = h.career.skills[C.skill.navigation]
    local monday = math.min(2147483647, e.day + 8 - e.weekday)
    if e.occasion == "conquest" then
        if e.allied or h.career.path ~= A.Explorer or h.career.level < 4
            or e.day < nextPlunder.get(e.memory) then return end
        row = if h.career.level == 5 then 7 else 6
        r.action = "grant"
        r.gold = if row == 7 then 15000 else 8000
        r.text = text.drawRecruits({hero = e.name, gold = r.gold})
        nextPlunder.set(r.memory, math.min(2147483647, e.day + 14))
    elseif e.occasion == "departure" and h.human then
        if declinedUntil.get(e.memory) > 0 then
            r.action = "remember"
            declinedUntil.set(r.memory, 0)
        end
        return
    elseif row == 0 or e.day < nextLevy.get(e.memory) then
        return
    elseif e.occasion == "guest" then
        if not e.fort and e.day < declinedUntil.get(e.memory) then return end
        r.action = "offer"
        r.text = text.inviteRecruits({hero = e.name})
        declinedUntil.set(r.declined, monday)
    elseif e.humanTown then
        return
    else
        r.action = "grant"
    end
    local added = false
    for i = 0, 6 do
        if e.units[i] < 0 then continue end
        local n = growth[row][i + 1]
        if e.occasion ~= "conquest" then
            if h.specialty == C.skill.navigation then n = A.percent(n, 100 + 3 * h.level) end
            if h.worn[C.item.ambassadorsSash] then
                n += 6 - i
                if vestments(h) then n += math.max(1, 6 - i) end
            end
        end
        r.bonus[i] = math.min(n, 1000, 32767 - e.population[i])
        if r.bonus[i] > 0 then added = true end
    end
    if e.occasion ~= "conquest" then
        if not added then
            r.action = "pass"
            return
        end
        nextLevy.set(r.memory, monday)
        declinedUntil.set(r.memory, 0)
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
    enter = enter, visited = visited, quote = quote, nobility = nobility, timeMarket = timeMarket,
    spoils = spoils, supplies = supplies,
    growthRank = growthRank, appeal = appeal, diplomacyPrice = diplomacyPrice,
})
