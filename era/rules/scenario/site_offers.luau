--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local T = require("../api/text")
local fates = require("./visit_fates")

local monster, twoWay = 54, 45
local abyss, colosseum, gazebo, spellMarket = 144, 2, 6, 12
local tuition, lesson, spellPrice = 1000, 2000, 2000
local spellPicture, experiencePicture = 9, 17
local gold = C.resource.gold
local words = T.foundation.abyss
local warehouse = 142
local depots = {
    words.wood, words.mercury, words.ore, words.sulfur,
    words.crystal, words.gems, words.gold, words.mithril,
}
local bundles = {10, 6, 10, 6, 6, 6, 4, 2}

local function landmark(e: E.Landmark, r: E.LandmarkResult)
    if e.object == 63 and e.id >= 10 and e.id <= 13 then
        r.riddles = true
    elseif e.object == warehouse and e.subtype < #depots then
        r.name = depots[e.subtype + 1]()
        r.weekly = true
        local supply = r.supply
        local kind = if e.subtype == C.resource.mithril and not e.mithril then gold else e.subtype
        supply.resource = kind
        supply.bundles = bundles[kind + 1]
        supply.size = if kind == gold then 500 else 1
        -- The computer values each bar as 500 gold.
        supply.currency = if kind == C.resource.mithril then gold else kind
        supply.worth = if kind == C.resource.mithril then 500 else 1
        supply.stocked = words.stocked()
        supply.empty = words.empty()
    elseif e.object == abyss then
        if e.subtype == colosseum then r.name = words.colosseum()
        elseif e.subtype == gazebo then r.name = words.gazebo() end
    end
end

local function enter(e: E.AdventureEnter, r: E.AdventureEnterResult)
    if e.visit.object == monster then r.task = "monsters" end
end

local function depart(e: E.AdventureEnd, r: E.AdventureEndResult)
    if not e.arrived then return end
    local object = e.visit.object
    if object == monster then
        r.task = "monsters"
        r.forget = e.remaining ~= monster
    elseif object == twoWay and not e.visit.human then
        r.task = "passage"
    end
end

local function shrine(site: E.Adventure): boolean
    return site.object >= 88 and site.object <= 90
end

-- The message indices differ by site. Evaluation and the actual visit use
-- the same decision to determine which rewards are available.
local function shrineStatus(offer: E.AdventureOffer): number
    local site = offer.visit
    local spell = offer.spells[0]
    if spell.known then return 1 end
    if not offer.book then return 2 end
    if site.object == 89 and site.subtype > 0 and site.level < 15 then return 3 end
    return if spell.level > offer.wisdom + 2 then 4 else 0
end

local function academyStatus(offer: E.AdventureOffer): number
    if offer.used then return 1 end
    if offer.visit.subtype == gazebo and offer.visit.wallet.resources[gold] < tuition then return 2 end
    return 0
end

local function shelves(offer: E.AdventureOffer): (number, {number})
    local slots: {number} = {}
    local empty, known = true, true
    for i = 0, #offer.spells - 1 do
        local spell = offer.spells[i]
        if spell.id < 0 then continue end
        empty = false
        if spell.known then continue end
        known = false
        if spell.level <= offer.wisdom + 2 then table.insert(slots, i) end
    end
    if offer.used then return 6, slots end
    if empty then return 1, slots end
    if not offer.book then return 4, slots end
    if known then return 5, slots end
    if #slots == 0 then return 3, slots end
    if offer.visit.wallet.resources[gold] < spellPrice then return 2, slots end
    return 0, slots
end

local function scaled(value: number): number
    return (math.modf(value / 10000))
end

local function value(offer: E.AdventureOffer): number
    if shrine(offer.visit) then
        local spell = offer.spells[0]
        return if spell.id >= 0 and shrineStatus(offer) == 0 then spell.value else 0
    elseif offer.visit.subtype == spellMarket then
        local status, slots = shelves(offer)
        if status ~= 0 then return 0 end
        local worth = 0
        for _, slot in ipairs(slots) do worth += offer.spells[slot].value end
        return if worth > 0 then worth - scaled(offer.goldValue * spellPrice) else worth
    elseif academyStatus(offer) ~= 0 then
        return 0
    elseif offer.visit.subtype == colosseum then
        return scaled(offer.experienceValue * 2 * offer.experienceIncrement)
    end
    return scaled(offer.experienceValue * lesson - offer.goldValue * tuition)
end

local function query(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local site = e.offer.visit
    if e.purpose == "access" then
        r.handled = true
        r.blocked = fates.blocked(site, e.access)
    elseif e.purpose == "value" and (shrine(site) or (site.object == abyss
        and (site.subtype == spellMarket or site.subtype == colosseum or site.subtype == gazebo))) then
        r.handled = true
        r.value = math.clamp(value(e.offer), -2147483647, 2147483647)
    end
end

local function picture(slot: E.Picture, kind: number, id: number)
    slot.kind = kind
    slot.id = id
end

local function learn(e: E.AdventureUse, r: E.AdventureUseResult)
    local spell = e.offer.spells[0]
    if spell.id < 0 then
        r.mode = "refuse"
        return
    end
    local status = shrineStatus(e.offer)
    r.text = e.messages[0] .. "{" .. spell.name .. "}."
    if status ~= 0 then
        r.mode = "refuse"
        r.see = true
        r.text ..= e.messages[status]
    else
        r.mode = "give"
        local option = r.options[0]
        option.id = 1
        option.change.teach = "first"
        option.change.mark = "seen"
        picture(r.pictures[0], spellPicture, spell.id)
    end
end

local function sellSpell(e: E.AdventureUse, r: E.AdventureUseResult)
    local status, slots = shelves(e.offer)
    r.text = "{" .. e.title .. "}" .. e.messages[status]
    r.mode = if status == 0 then "choose" else "refuse"
    if status ~= 0 then return end
    for i, slot in ipairs(slots) do
        -- The second shelf keeps its identity even when it is the only offer.
        local spell = e.offer.spells[slot]
        local option = r.options[i - 1]
        option.id = slot + 1
        option.change.teach = if slot == 0 then "first" else "second"
        option.change.mark = "used"
        option.change.take = true
        option.change.payment.change[gold] = -spellPrice
        picture(r.pictures[i - 1], spellPicture, spell.id)
        if spell.value > 0 then r.pick = option.id end
    end
end

local function academy(e: E.AdventureUse, r: E.AdventureUseResult)
    local status = academyStatus(e.offer)
    local notice: string
    if e.offer.visit.subtype == colosseum then
        notice = if status == 0 then words.enterArena() else words.returnArena()
    else
        notice = if status == 0 then words.donation() elseif status == 1 then words.asleep() else words.tooPoor()
    end
    r.text = "{" .. e.title .. "}" .. notice
    if status ~= 0 then
        r.mode = "refuse"
    elseif e.offer.visit.subtype == colosseum then
        r.mode = "choose"
        r.pick = if e.offer.primary[3] < e.offer.primary[2] then 2 else 1
        for i = 0, 1 do
            local option = r.options[i]
            option.id = i + 1
            option.change.mark = "used"
            option.change.primary[i + 2] = 2
            picture(r.pictures[i], 33 + i, 2)
        end
    else
        local xp = math.clamp(scaled(e.offer.experienceFactor * lesson), 0, 2147483647)
        r.mode = "confirm"
        r.pick = 1
        local option = r.options[0]
        option.id = 1
        option.change.mark = "used"
        option.change.experience = xp
        option.change.payment.change[gold] = -tuition
        picture(r.pictures[0], experiencePicture, xp)
        picture(r.pictures[1], gold, -100000 - tuition)
    end
end

local function pickup(e: E.AdventureUse, r: E.AdventureUseResult)
    local goods = e.goods
    if goods.resource < 0 or goods.resource > C.resource.mithril then return end
    local amount = math.clamp(goods.quantity * goods.unit, -2147483647, 2147483647)
    local first = r.options[0]
    first.id = 1
    first.change.mark = "pickup"
    first.change.payment.change[goods.resource] = amount
    if goods.kind == "pile" then
        r.mode = "give"
        if goods.notice ~= "" then
            r.text = goods.notice
            picture(r.pictures[0], goods.resource, goods.noticeAmount)
        end
        return
    end
    local xp = math.clamp(scaled((amount - 500) * e.offer.experienceFactor), 0, 2147483647)
    local cash = scaled(amount * e.offer.goldValue)
    local training = scaled(xp * e.offer.experienceValue)
    r.mode = "select"
    r.pick = if cash > training then 1 else 2
    r.text = if goods.prompt ~= "" then goods.prompt else e.messages[0]
    local second = r.options[1]
    second.id = 2
    second.change.mark = "pickup"
    second.change.experience = xp
    picture(r.pictures[0], gold, amount)
    picture(r.pictures[1], experiencePicture, xp)
end

local function use(e: E.AdventureUse, r: E.AdventureUseResult)
    local site = e.offer.visit
    if e.harvest.cached then
        r.mode = "give"
        r.pick = 1
        r.options[0].id = 1
        r.options[0].change.harvest.collect = true
    elseif e.goods.kind == "pile" or (e.goods.kind == "chest" and site.subtype == 0) then
        pickup(e, r)
    elseif shrine(site) then
        learn(e, r)
    elseif site.object == abyss then
        if site.subtype == spellMarket then
            sellSpell(e, r)
        elseif site.subtype == colosseum or site.subtype == gazebo then
            academy(e, r)
        end
    end
end

return table.freeze({landmark = landmark, enter = enter, depart = depart, query = query, use = use})
