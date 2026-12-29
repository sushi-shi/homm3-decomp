--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Draw = require("./world_draws")
local U = C.creature
local L = T.choose_laws

-- This order is part of the saved map. Both the picker and journal use it.
local titles = {
    L.groundFlyers, L.reverseSpeed, L.sundayDiscount, L.makePlains, L.strikeTwice, L.dailyGrowth,
    L.boarDwelling, L.heroExperience, L.doubleArtifacts, L.darkness, L.doubleMovement, L.changeMines,
    L.monthlyVisits, L.manyCapitols, L.eliteUpgrade, L.levelGift, L.rogueAmbush, L.breath,
    L.noShooters, L.everyGrail, L.townBanners,
}
local groundFlyers, reverseSpeed, strikeTwice, dailyGrowth, boarDwelling = 0, 1, 4, 5, 6
local eliteUpgrade, levelGift, rogueAmbush, breath, noShooters, everyGrail, townBanners = 14, 15, 16, 17, 18, 19, 20

-- The picker owns a combined game. Random laws narrow the chosen pool.
local function active(): boolean
    return G.feature() == "choose_laws" or not G.enabled("choose_laws")
end

local function law(mask: number, index: number): boolean
    return bit32.btest(mask, bit32.lshift(1, index))
end

local function charter(e: E.MapCharter, r: E.MapCharterResult)
    if not active() then return end
    if e.selected >= 0 then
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
        r.heading[page] = if random then T.random_laws.selectPool({page = page + 1})
            else L.selectLaws({page = page + 1})
    end
    for i, title in ipairs(titles) do
        local index = i - 1
        local available = (index ~= everyGrail or not e.conflux) and (index ~= townBanners or e.banner)
        r.eligible[index] = available
        r.title[index] = if available then title() else L.unavailable({law = title()})
        if not r.prompt and available then r.mask = bit32.bor(r.mask, bit32.lshift(1, index)) end
    end
end

local function creature(e: E.RuleCreature, r: E.RuleCreatureResult)
    if not active() then return end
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
    if not active() then return end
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

local raidSites = {
    12, 17, 29, 32, 39, 47, 51, 53, 55, 57, 58, 60, 61, 79, 82, 88, 94, 100, 101,
    102, 104, 105, 107, 109, 112, 113,
}
local function ambush(e: E.AdventureEnter, r: E.AdventureEnterResult)
    local site = e.visit
    if not active() or not law(e.mapRules, rogueAmbush) or site.origin == "adjacent" or e.lastRaid == site.day then return end
    if not table.find(raidSites, site.object) or not Draw.succeeds(G.feature(), if site.human then 1 else 0) then return end

    r.enemy = if e.water then U.waterElemental else U.rogue
    r.rememberRaid = true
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
    if not active() or e.setup or not law(e.mapRules, levelGift) then return end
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
    if active() then r.text = L.pair({item = e.item}) end
end

local function banner(e: E.RuleBanner, r: E.RuleBannerResult)
    if not active() then return end
    local difficulty = e.difficulty
    r.unit = if difficulty > 2 then U.supremeArchangel + e.town
        else e.defenders[5 + difficulty // 2 + (1 - difficulty % 2) * 7]
    r.grow = e.week % 2 == 1 and not (e.week == 3 and difficulty % 2 == 1)
end

return table.freeze({
    charter = charter, creature = creature, company = company, ambush = ambush,
    gifts = gifts, pair = pair, banner = banner,
})
