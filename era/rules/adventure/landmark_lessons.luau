--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Menu = require("./landmark_menu")
local Site = require("./landmark_sites")

local skill, item = C.skill, C.item
local tuition = 3000
local martial = {
    skill.archery, skill.leadership, skill.luck, skill.ballistics,
    skill.tactics, skill.artillery, skill.offence, skill.armorer,
}
-- Wisdom and each school of magic have two chances in the daily draw.
local arcane = {
    skill.wisdom, skill.mysticism, skill.eagleEye, skill.fireMagic, skill.airMagic,
    skill.waterMagic, skill.earthMagic, skill.scholar, skill.intelligence, skill.sorcery,
    skill.wisdom, skill.fireMagic, skill.airMagic, skill.waterMagic, skill.earthMagic,
}
local weapons = {
    item.centaurAxe, item.blackshardOfTheDeadKnight, item.greaterGnollsFlail, item.ogresClubOfHavoc,
    item.swordOfHellfire, item.sentinelsShield, item.helmOfTheAlabasterUnicorn, item.skullHelmet,
    item.helmOfChaos, item.crownOfTheSupremeMagi, item.armorOfWonder, item.redDragonFlameTongue,
    item.dragonScaleShield, item.dragonScaleArmor, item.bowOfElvenCherrywood, item.goldenBow,
    item.axeOfSmashing, item.mithrilMail, item.swordOfSharpness, item.bowOfSeeking, item.hardenedShield,
}
local spellPrices = {
    700, 300, 500, 400, 100, 400, 2000, 1000, 2000, 2000,
    300, 300, 300, 200, 600, 600, 800, 1000, 2000, 1700,
    700, 600, 1000, 1500, 500, 400, 1700, 500, 300, 800,
    100, 100, 100, 100, 1000, 600, 500, 600, 2000, 1200,
    1500, 600, 500, 500, 700, 600, 400, 600, 1700, 200,
    500, 200, 200, 800, 800, 800, 500, 1800, 1300, 1700,
    300, 800, 1000, 800, 100, 1500, 1200, 1200, 1200, 1200,
}

local function spellTier(day: number): number
    return (day * 11 // 7) % 4 + 1
end

local function daily(e: E.Lessons, r: E.LessonsResult)
    if not Site.owns(e.site) then return end
    local academy = e.site == Site.id.academy
    local stock: {number} = {}
    if academy then
        for _, id in ipairs(weapons) do
            if e.prices[id] >= 0 then table.insert(stock, id) end
        end
    else
        local tier = spellTier(e.day)
        for id = 0, #e.level - 1 do
            if e.level[id] == tier then table.insert(stock, id) end
        end
    end
    -- The low five bits hold the skill. The upper bits hold one plus the
    -- artifact or spell number, leaving zero for an empty shelf.
    local skills = if academy then martial else arcane
    r.today = skills[1 + G.roll(0, #skills - 1)]
    if #stock > 0 then
        r.today += 32 * (1 + stock[1 + G.roll(0, #stock - 1)])
    end
end

local function primaryCost(stat: number, base: number): number
    return G.measure("cost", 0, {rank = math.max(0, base - Site.minimum(stat))})
end

local function primaryGain(): number
    return G.measure("power", 0, {low = 1, high = 99})
end

-- The computer estimates the cheapest training it can still take.
local function value(a: E.AdventureOffer, view: E.LandmarkView, first: number): number
    local fee = Site.maxInt
    local gain = primaryGain()
    for i = first, first + 1 do
        if view.base[i] <= 99 - gain then fee = math.min(fee, primaryCost(i, view.base[i])) end
    end
    local catalog = view.state[1]
    local id = bit32.band(catalog, 31)
    if catalog ~= 0 and id < #view.mastery then
        local rank = view.mastery[id]
        if rank < 3 and (rank > 0 or view.freeSlots > 0) then fee = math.min(fee, tuition) end
    end
    if fee == Site.maxInt or fee > a.visit.wallet.resources[C.resource.gold] then return 0 end
    local worth = a.experienceIncrement * a.experienceValue - fee * a.goldValue
    return math.clamp(worth // 10000, 0, Site.maxInt // 100)
end

type Course = "primary" | "secondary" | "equipment" | "dailySpell" | "spellbook" | "copy"
type Lesson = {course: Course, subject: number, price: number}
local courseId: {read [Course]: number} = {
    primary = 0, secondary = 1, equipment = 2, dailySpell = 3, spellbook = 4, copy = 5,
}

local function study(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    local magic = e.site == Site.id.school
    local school = T.school_of_wizardry
    local text = if magic then school else T.battle_academy
    local copied = magic and e.personal[1] == e.day
    local studied = e.personal[0] == e.day
    local gold = e.wallet.resources[C.resource.gold]
    local wisdom = e.mastery[skill.wisdom]
    local catalog = if e.state[0] == e.day then e.state[1] else 0
    local rows: {Menu.Row} = {}
    local offers: {Lesson} = {}

    local function offer(course: Course, subject: number, price: number, name: string, score: number, stamp: number)
        local key = 1 + courseId[course] * 200 + subject
        local quote = if gold < price then text.shortOfGold({gold = price, lesson = name})
            elseif price ~= 0 then text.priced({gold = price, lesson = name})
            else text.freeLesson({lesson = name})
        table.insert(rows, Menu.row(key, stamp, quote, if gold < price then 0 else score))
        table.insert(offers, {course = course, subject = subject, price = price})
    end

    if magic and not e.spellbook and e.worn[17] < 0 then
        offer("spellbook", 0, 250, school.buySpellbook(), 100, 0)
    end
    if not studied and not copied then
        local first = if magic then 2 else 0
        local gain = primaryGain()
        for stat = first, first + 1 do
            if math.max(e.base[stat], e.power[stat]) > 99 - gain then continue end
            local cost = primaryCost(stat, e.base[stat])
            local name = text.train({points = gain, skill = Site.primary[stat + 1]})
            offer("primary", stat, cost, name, math.max(5, 90 - cost // 100), e.base[stat])
        end
        local id = bit32.band(catalog, 31)
        if catalog ~= 0 and id < #e.mastery then
            local rank = e.mastery[id]
            if rank < 3 and (rank > 0 or e.freeSlots > 0) then
                local title = if Site.machine(id) and G.enabled("warfare") then text.warfare() else G.name("skill", id)
                local name = if rank == 0 then text.basic({skill = title})
                    elseif rank == 1 then text.advanced({skill = title}) else text.expert({skill = title})
                offer("secondary", id, tuition, name, 75 + rank, rank)
            end
        end
        local stock = catalog // 32 - 1
        if not magic and Site.allowedItem(e, stock) and Site.roomInPack(e) then
            local price = if stock >= item.axeOfSmashing then 15000 else G.measure("cost", e.prices[stock])
            if price < Site.maxInt then
                offer("equipment", stock, price, G.name("artifact", stock), 40, price)
            end
        elseif magic and stock >= 0 and stock < #spellPrices and e.spellbook and not e.learned[stock]
            and e.allowed[stock] and wisdom + 2 >= spellTier(e.day) then
            local price = G.measure("cost", spellPrices[stock + 1])
            offer("dailySpell", stock, price, school.learn({spell = G.name("spell", stock)}), 70, wisdom)
        end
    end
    if magic and not studied and e.spellbook and wisdom >= 3 then
        -- A positive stamp identifies a packed scroll, a negative one a worn
        -- scroll. Give the first packed copy priority over every worn copy.
        local listed: {[number]: boolean} = {}
        local function copy(spell: number, stamp: number)
            if spell < 0 or spell >= #spellPrices or listed[spell] or e.learned[spell] or not e.allowed[spell] then
                return
            end
            listed[spell] = true
            local name = school.copy({spell = G.name("spell", spell)})
            offer("copy", spell, spellPrices[spell + 1], name, 95, stamp)
        end
        for i = 0, #e.items - 1 do
            local packed = e.items[i]
            if packed.id == item.spellScroll then copy(packed.scroll, i + 1) end
        end
        for i = 0, #e.wornSpells - 1 do copy(e.wornSpells[i], -1 - i) end
    end

    if #rows == 0 then
        if e.phase == 2 then return end
        if studied then return Menu.refuse(r, text.dailyLimit()) end
        if copied then return Menu.refuse(r, school.noScrolls()) end
        return Menu.refuse(r, text.noLessons())
    end
    local index = Menu.pick(e, r, 1, text.chooseLesson(), rows)
    if not index then return end
    local order = offers[index]
    if gold < order.price then return Menu.refuse(r, text.cannotAfford()) end
    Menu.charge(r, order.price)
    if order.course == "spellbook" then
        r.artifact = item.spellBook
        return Menu.again(r, 2)
    elseif order.course == "copy" then
        local stamp = rows[index].detail
        r.personal[1] = e.day
        r.spell = order.subject
        r.tear.slot = math.abs(stamp) - 1
        r.tear.worn = stamp < 0
        return Menu.again(r, 2)
    elseif order.course == "primary" then
        r.power[order.subject] = primaryGain()
    elseif order.course == "secondary" then
        r.skill = order.subject
        r.rank = e.mastery[order.subject] + 1
    elseif order.course == "equipment" then
        r.artifact = order.subject
    else
        r.spell = order.subject
    end
    r.personal[0] = e.day
    r.prompt = rows[index].text
end

return table.freeze({daily = daily, study = study, value = value})
