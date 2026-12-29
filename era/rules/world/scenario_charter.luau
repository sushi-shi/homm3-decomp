--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Draw = require("./world_draws")
local U = C.creature
local L = T.map_laws
local State = require("../api/state")
local lastRaid = State.record().counter()

-- This order is part of the saved map. Both the picker and journal use it.
local titles = {
    L.groundFlyers, L.reverseSpeed, L.sundayDiscount, L.makePlains, L.strikeTwice, L.dailyGrowth,
    L.boarDwelling, L.heroExperience, L.doubleArtifacts, L.darkness, L.doubleMovement, L.changeMines,
    L.monthlyVisits, L.manyCapitols, L.eliteUpgrade, L.levelGift, L.rogueAmbush, L.breath,
    L.noShooters, L.everyGrail, L.townBanners,
}
local groundFlyers, reverseSpeed, sundayDiscount, makePlains, strikeTwice, dailyGrowth, boarDwelling = 0, 1, 2, 3, 4, 5, 6
local heroExperience, doubleArtifacts, darkness, doubleMovement, changeMines, monthlyVisits, manyCapitols = 7, 8, 9, 10, 11, 12, 13
local eliteUpgrade, levelGift, rogueAmbush, breath, noShooters, everyGrail, townBanners = 14, 15, 16, 17, 18, 19, 20

local function law(mask: number, index: number): boolean
    return bit32.btest(mask, bit32.lshift(1, index))
end

-- Draw without replacement. Do not spend a roll on the last candidate.
local function draw(mask: number): number
    local pool: {number} = {}
    for i = 0, #titles - 1 do
        if law(mask, i) then table.insert(pool, i) end
    end
    local chosen = 0
    for _ = 1, math.min(2, #pool) do
        local pick = if #pool > 1 then 1 + G.roll(0, #pool - 1) else 1
        chosen = bit32.bor(chosen, bit32.lshift(1, pool[pick]))
        pool[pick] = pool[#pool]
        table.remove(pool)
    end
    return chosen
end

local function apply(mask: number, effects: E.CharterEffects)
    effects.creatures = law(mask, groundFlyers) or law(mask, reverseSpeed) or law(mask, strikeTwice)
        or law(mask, breath) or law(mask, noShooters)
    effects.grails = law(mask, everyGrail)
    effects.banners = law(mask, townBanners)
    effects.companions = law(mask, boarDwelling)
    effects.pairs = law(mask, doubleArtifacts)
    effects.movementPercent = if law(mask, doubleMovement) then 200 else 100
    effects.shroud = law(mask, darkness)
    effects.capitols = law(mask, manyCapitols)
    effects.changingMines = law(mask, changeMines)
    effects.plains = law(mask, makePlains)
    effects.prices = law(mask, sundayDiscount)
end

local function charter(e: E.MapCharter, r: E.MapCharterResult)
    if e.phase == "resolve" then
        r.mask = if G.enabled("random_laws") then draw(e.selected) else e.selected
        return
    elseif e.phase == "apply" then
        apply(e.selected, r.effects)
        return
    elseif e.phase == "review" then
        r.mask = e.selected
        local journal = L.journal() .. "\n"
        for i, title in ipairs(titles) do
            if law(e.selected, i - 1) then journal ..= "\n" .. title() end
        end
        if e.log then journal ..= "\n\n" .. L.openLog() end
        r.story = journal
        return
    end

    local random = G.enabled("random_laws")
    r.prompt = G.enabled("choose_laws")
    r.announce = true
    for page = 0, #r.heading - 1 do
        r.heading[page] = if random then L.selectPool({page = page + 1})
            else L.selectLaws({page = page + 1})
    end
    for i, title in ipairs(titles) do
        local index = i - 1
        local available = (index ~= everyGrail or not (e.conflux or e.grailGoal))
            and (index ~= townBanners or e.banner) and (index ~= eliteUpgrade or e.expanded)
        r.eligible[index] = available
        r.title[index] = if available then title() elseif index == eliteUpgrade then L.noElites()
            else L.unavailable({law = title()})
        if not r.prompt and available then r.mask = bit32.bor(r.mask, bit32.lshift(1, index)) end
    end
end

local function calendar(e: E.RuleCalendar, r: E.RuleCalendarResult)
    if e.phase == "price" then
        if law(e.mask, sundayDiscount) and e.day > 1 and (not e.human or e.weekday == 7) then
            r.priceDivisor = 2
        end
    elseif e.phase == "morning" then
        if e.day == 1 and law(e.mask, heroExperience) then
            r.experience = 5000
            r.includeOffers = true
        end
        r.plains = e.day > 1 and law(e.mask, makePlains)
    elseif e.phase == "day" and e.day > 1 then
        r.companies = law(e.mask, eliteUpgrade) or law(e.mask, dailyGrowth)
        if e.weekday == 1 then
            r.resetVisits = e.week == 1 and law(e.mask, monthlyVisits)
            r.growBanners = law(e.mask, townBanners)
            r.changeMines = law(e.mask, changeMines)
        end
    elseif e.phase == "mine" and law(e.mask, changeMines) then
        if e.boosted then r.clearBoost = true else r.resource = G.roll(C.resource.wood, C.resource.gold) end
    end
end

local function creature(e: E.RuleCreature, r: E.RuleCreatureResult)
    if e.divisor > 1 then
        -- Another rule edited the discounted gold price. Restore an odd
        -- coin when doubling the edited total would leave a final four.
        local full = e.price * e.divisor
        if full <= 2147483647 then r.price = full + (if full % 10 == 4 then 1 else 0) end
        return
    end
    if law(e.mask, reverseSpeed) then r.speed = math.clamp(e.maximum - e.speed + 3, 3, 1000) end
    r.doubleStrike = law(e.mask, strikeTwice)
    r.breath = law(e.mask, breath)
    r.ground = e.flying and law(e.mask, groundFlyers)
    if e.shooting and law(e.mask, noShooters) then
        r.melee = true
        r.health = G.measure("health", e.health, {low = 1})
    end
end

local function company(e: E.RuleCompany, r: E.RuleCompanyResult)
    if law(e.mask, dailyGrowth) and e.count > 0 then
        r.quantity = G.measure("growth", e.count, {
            rank = 1, level = e.level, low = e.count, creature = e.creature, quantity = e.count,
        })
    end
    if law(e.mask, eliteUpgrade) then
        local nextUnit = Draw.elite(e.creature)
        if nextUnit then r.unit = nextUnit end
    end
    if law(e.mask, boarDwelling) and e.level > 0 and e.creature ~= U.boar and e.creature ~= U.nomad
        and e.creature ~= U.airElemental and e.creature ~= U.stormElemental then
        r.companion = if e.neutral then U.airElemental else U.boar
        r.stock = G.measure("growth", 0, {level = e.level, high = 32767, creature = r.companion, quantity = 1})
    end
end

local object = C.object
local raidSites = {
    object.campfire, object.creatureGenerator1, object.flotsam, object.gardenOfRevelation,
    object.leanTo, object.schoolOfMagic, object.mercenaryCamp, object.mine,
    object.mysticalGarden, object.obelisk, object.observatory, object.pillarOfFire,
    object.schoolOfPower, object.resource, object.seaChest, object.shrine1,
    object.stables, object.learningStone, object.treasureChest, object.treeOfKnowledge,
    object.university, object.wagon, object.schoolOfWar, object.waterWheel,
    object.windmill, object.witchHut,
}
local function ambush(e: E.AdventureEnter, r: E.AdventureEnterResult)
    local site = e.visit
    if not law(e.mapRules, rogueAmbush) or site.origin == "adjacent" or lastRaid.get(e.player) == site.day then return end
    if not table.find(raidSites, site.object) or not Draw.succeeds(G.feature(), if site.human then 1 else 0) then return end

    r.enemy = if e.water then U.waterElemental else U.rogue
    lastRaid.set(r.player, site.day)
    r.count = G.measure("power", 0, {rank = (site.day - 1) // 7 + 1, level = site.level, low = 1, high = 1000000})
    if e.water then
        r.text = L.waterRaid({hero = e.name})
    else
        r.text = L.landRaid({hero = e.name})
        r.payment.change[C.resource.gold] = G.measure("reward", 0, {creature = r.enemy, quantity = r.count})
        r.found = L.raidChest()
    end
end

local function gifts(e: E.HeroLevel, r: E.HeroLevelResult)
    if e.setup or not law(e.mapRules, levelGift) then return end
    if e.phase ~= (if e.human then "batch" else "enter") then return end
    local count = e.level - e.previous
    if count < 1 or count > #r.qualities then return end

    r.action = "gifts"
    for i = 0, count - 1 do
        r.qualities[i] = G.measure("limit", 0, {
            rank = if e.human then 1 else 0, level = e.previous + i + 1, low = 1, high = 4,
        })
    end
    if e.interactive then
        r.single = L.singleGift({hero = e.name})
        r.multiple = L.severalGifts({hero = e.name})
    end
end

local function pair(e: E.RulePair, r: E.RulePairResult)
    if e.copies >= 2 then return end
    r.grant = true
    if e.human then r.text = L.pair({item = e.item}) end
end

local function banner(e: E.RuleBanner, r: E.RuleBannerResult)
    local difficulty = e.difficulty
    r.unit = if difficulty > 2 then U.supremeArchangel + e.town
        else e.defenders[5 + difficulty // 2 + (1 - difficulty % 2) * 7]
    r.defended = e.owner < 0
    r.guards = 1
    if e.week % 2 == 1 and not (e.week == 3 and difficulty % 2 == 1) then r.growth = 1 end
end

return table.freeze({
    charter = charter, calendar = calendar, creature = creature, company = company, ambush = ambush,
    gifts = gifts, pair = pair, banner = banner,
})
