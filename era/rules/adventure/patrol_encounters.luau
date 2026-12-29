--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Goods = require("./mission_goods")
local Troops = require("./patrol_troops")
local words = T.night_patrols
local unit = C.creature
local gold = C.resource.gold
local MIXED_GOODS, ARTIFACT, EXPERIENCE, TROOP, ATTACK, MANA = 7, 8, 17, 21, 31, 35

local function card(r: E.VisitCards, slot: number, kind: number, id: number, caption: string)
    r.pictures[slot].kind = kind
    r.pictures[slot].id = id
    r.captions[slot] = caption
end

local function offer(r: E.VisitCards, face: number, story: string, question: string)
    r.visitor.kind = -1
    r.visitor.id = face
    r.look = true
    r.text = story
    r.question = question
    r.hints[0] = words.accept()
    r.hints[1] = words.decline()
    r.hints[2] = words.inspect()
end

local function stash(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local visit = e.offer.visit
    local p = e.search
    local s = p.site
    if s.unit < 0 or visit.wallet.resources[s.resource] > 2147483647 - s.quantity then return false end
    if not visit.human and Troops.power(p) // 2 < s.subtype * p.fight[s.unit] then return false end
    out.pick = 1
    local r = out.cards
    r.payment.change[s.resource] = s.quantity
    if visit.human then
        r.guards = s.unit
        r.count = s.subtype
        offer(r, 0, words.cache(), words.cachePrompt())
        r.visitor.kind = TROOP
        r.visitor.id = s.unit
        card(r, 0, s.resource, 0, tostring(s.quantity))
        card(r, 1, TROOP, s.unit, tostring(s.subtype))
        r.gains[0].kind = s.resource
        r.gains[0].id = s.quantity
        r.done = words.recovered()
    end
    return true
end

local function useful(p: E.SearchParty): boolean
    if p.wearing then return false end
    for i = 0, #p.inventory.pack - 1 do
        if p.inventory.pack[i] == p.site.subtype then return false end
    end
    for i = 0, #p.fits - 1 do
        if p.fits[i] and p.inventory.body[i] == -1 then return true end
    end
    return false
end

local function merchant(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local s = e.search.site
    if e.offer.visit.wallet.resources[s.resource] < s.quantity then return false end
    local r = out.cards
    r.buy = s.subtype
    r.payment.change[s.resource] = -s.quantity
    out.pick = if useful(e.search) then 1 else 0
    offer(r, 3 + s.resource, words.merchant(), words.merchantPrompt())
    card(r, 0, ARTIFACT, s.subtype, "+1")
    card(r, 1, s.resource, 0, "-" .. tostring(s.quantity))
    return true
end

local function instructor(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local p = e.search
    local s = p.site
    local slot = Troops.selectSlot(p, s.subtype, s.variant, s.quantity ~= 0)
    if slot < 0 then return false end
    local t = p.troops[slot]
    if t.tenth <= 0 or t.experience >= t.tenth then return false end
    local missing = 100 - t.experience * 100 // t.tenth
    local purse = e.offer.visit.wallet.resources[gold]
    local strength = Troops.strength(t)
    -- Cap the quote by the actual purse before multiplying by strength.
    if purse < 100 or strength > ((purse + 1) * 500 - 1) // missing then return false end
    local price = math.max(100, strength * missing // 500)

    local r = out.cards
    r.train = true
    r.revise = true
    r.slot = slot
    r.spendMovement = math.max(0, p.movement)
    r.payment.change[gold] = -price
    out.pick = if price <= purse // 2 and t.count >= 4 * (7 - t.level) ^ 2 then 1 else 0
    offer(r, 10 + s.subtype, words.instructor(), words.instructorPrompt())
    card(r, 0, TROOP, t.unit, tostring(t.count))
    card(r, 1, EXPERIENCE, 0, "+" .. tostring(t.tenth - t.experience))
    card(r, 2, gold, 0, "-" .. tostring(price))
    return true
end

local function mentor(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local p = e.search
    local s = p.site
    local available = e.offer.visit.wallet.resources[s.resource]
    if available < s.quantity or s.subtype < 0 or s.subtype >= 4 then return false end
    local r = out.cards
    r.primary = s.subtype
    r.points = s.variant
    r.spendMovement = G.measure("duration", 0, {level = s.variant})
    if r.spendMovement > p.movement then return false end
    r.payment.change[s.resource] = -s.quantity
    out.pick = if s.quantity <= available // 2 then 1 else 0
    offer(r, 14 + s.subtype, words.mentor({movement = r.spendMovement}), words.mentorPrompt())
    card(r, 0, ATTACK + s.subtype, 0, "+" .. tostring(r.points))
    card(r, 1, s.resource, 0, "-" .. tostring(s.quantity))
    return true
end

local function spirit(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local visit = e.offer.visit
    local p = e.search
    local r = out.cards
    r.spendMana = p.site.quantity * 20
    if p.mana < r.spendMana or (not visit.human and p.mana // 2 < r.spendMana) then return false end
    out.pick = 1
    r.large = true
    offer(r, 18, words.spirit(), words.spiritPrompt())
    card(r, 0, MANA, 0, "-" .. tostring(r.spendMana))
    card(r, 1, MIXED_GOODS, 0, "?")
    local last = if p.mithril then C.resource.mithril else gold
    for i = 0, last do
        local amount = G.roll(1, p.site.quantity + 1) * (if i == gold then 100 else 1)
        r.payment.change[i] = math.min(amount, Goods.room(visit.wallet, i))
        r.gains[i].kind = i
        r.gains[i].id = r.payment.change[i]
    end
    r.done = words.revealed()
    return true
end

local undead = {
    {unit.walkingDead, unit.zombie, unit.mummy},
    {unit.wight, unit.wraith, unit.ghost},
    {unit.vampire, unit.vampireLord, unit.vampireLord},
    {unit.lich, unit.powerLich, unit.powerLich},
    {unit.blackKnight, unit.dreadKnight, unit.nightmare},
    {unit.boneDragon, unit.ghostDragon, unit.ghostDragon},
    {unit.bloodDragon, unit.bloodDragon, unit.dracolich},
}
local orders = {0, 2, 3, 4}

local function convert(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local p = e.search
    local s = p.site
    if s.subtype < 0 or s.subtype >= #orders or s.variant < 0 or s.variant >= 3 then return false end
    local slot = Troops.selectSlot(p, 4, orders[s.subtype + 1], s.subtype ~= 1)
    if slot < 0 then return false end
    local t = p.troops[slot]
    local tier = math.clamp(t.level + s.quantity, 1, 7)
    local id = undead[tier][s.variant + 1]
    if id == unit.dracolich and t.hp * t.count < p.hp[id] then id = unit.bloodDragon end
    if p.fight[id] <= 0 then id = undead[tier][1] end
    if p.fight[id] <= 0 then id = unit.ghostDragon end
    if p.fight[id] <= 0 then return false end

    local r = out.cards
    r.exchange = id
    r.revise = true
    r.slot = slot
    r.amount = math.min(32767, t.count, Troops.strength(t) // p.fight[id] + 1)
    out.pick = if tier >= 3 then 1 else 0
    offer(r, 2, words.necromancer(), words.necromancerPrompt())
    card(r, 0, TROOP, t.unit, "-" .. tostring(t.count))
    card(r, 1, TROOP, id, "+" .. tostring(r.amount))
    r.done = words.transformed()
    return true
end

local function scarceResource(wallet: E.Wallet): number
    local resource = C.resource.wood
    local lowest = math.modf(wallet.resources[resource] / Goods.dailyProduction(resource))
    for i = 1, gold do
        local wealth = math.modf(wallet.resources[i] / Goods.dailyProduction(i))
        if wealth < lowest then
            resource = i
            lowest = wealth
        end
    end
    return resource
end

local function sell(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local wallet = e.offer.visit.wallet
    local p = e.search
    -- Give each distinct, eligible artifact one chance, even with duplicates.
    local candidates: {number} = {}
    local seen: {[number]: boolean} = {}
    for i = 0, #p.inventory.pack - 1 do
        local id = p.inventory.pack[i]
        if id >= 7 and id <= 108 and not seen[id] and p.prices[i] > 0 then
            seen[id] = true
            table.insert(candidates, i)
        end
    end
    if #candidates == 0 then return false end

    local slot = candidates[G.roll(0, #candidates - 1) + 1]
    local resource = scarceResource(wallet)
    local quality = p.quality[slot]
    local rate = if quality == 4 then 5 elseif quality == 8 then 6 elseif quality == 16 then 7 else 4
    local cash = p.prices[slot] * p.site.quantity // 100
    cash = cash * rate // 4
    local common = resource == C.resource.wood or resource == C.resource.ore
    local reward = if resource == gold then cash // 500 * 500 else cash // (if common then 400 else 800)
    local amount = math.min(Goods.room(wallet, resource), reward)
    if amount <= 0 then return false end

    local r = out.cards
    r.sell = slot
    r.payment.change[resource] = amount
    out.pick = if p.site.quantity >= 100 then 1 else 0
    offer(r, 1, words.collector(), words.collectorPrompt())
    r.look = false
    card(r, 0, ARTIFACT, p.inventory.pack[slot], "-1")
    card(r, 1, resource, 0, "+" .. tostring(amount))
    r.done = words.paid()
    return true
end

local function conflict(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local visit = e.offer.visit
    local p = e.search
    local s = p.site
    if s.unit < 0 or s.other < 0 or p.fight[s.unit] <= 0 or p.fight[s.other] <= 0 then return false end
    local level = math.max(1, p.tier + 1)
    local aided = math.clamp(3 * visit.day // (level * level) + 1, 1, 32767)
    local force = aided * p.fight[s.unit]
    local enemies = math.min(32767, force * s.quantity // 3 // p.fight[s.other] + 1)
    local r = out.cards
    r.ally = s.unit
    r.aided = aided
    r.gold = math.max(0, p.value // 2)
    if visit.human then
        r.guards = s.other
        r.count = enemies
        local story = words.rescue({allies = p.names[1], enemies = p.names[2]})
        offer(r, 0, story, words.rescuePrompt())
        r.visitor.kind = ATTACK
        card(r, 0, TROOP, s.unit, tostring(aided))
        card(r, 1, ATTACK, 0, "")
        card(r, 2, TROOP, s.other, tostring(enemies))
        r.partly = words.partialRescue()
        r.done = words.fullRescue()
        return true
    end

    -- The computer intervenes at twice the enemy strength and saves the
    -- entire party at five times. Survivors pay gold if they cannot join.
    local own = Troops.power(p)
    local danger = enemies * p.fight[s.other]
    if own // 2 < danger then return false end
    out.pick = 1
    local saveAll = own // 5 >= danger
    if saveAll then
        local slot = Troops.rescueSlot(p, force)
        if slot >= 0 then
            r.slot = slot
            r.exchange = s.unit
            r.amount = aided
            return true
        end
    end
    local survivors = if saveAll then aided else aided // 2
    r.payment.change[gold] = math.min(Goods.room(visit.wallet, gold), survivors * r.gold)
    return true
end

local function captives(e: E.AdventureUse, out: E.AdventureUseResult): boolean
    local visit = e.offer.visit
    local s = e.search.site
    local price = if visit.human then s.quantity else s.quantity // 2
    if visit.wallet.resources[s.resource] < price then return false end

    local r = out.cards
    r.hire = s.subtype
    r.payment.change[gold] = -price
    out.pick = 1
    offer(r, 0, words.captives(), words.captivesPrompt())
    card(r, 0, TROOP, unit.rogue, tostring(s.subtype))
    card(r, 1, gold, 0, "-" .. tostring(s.quantity))
    r.done = words.freed()
    return true
end

local encounters: {[string]: (E.AdventureUse, E.AdventureUseResult) -> boolean} = {
    stash = stash, merchant = merchant, instructor = instructor, mentor = mentor,
    ghost = spirit, necromancer = convert, hoarder = sell, conflict = conflict, assassins = captives,
}

local function encounter(e: E.AdventureUse, out: E.AdventureUseResult)
    if e.offer.visit.origin ~= "search" then return end
    local kind = e.search.site.kind
    local r = out.cards
    r.buy = -1
    r.sell = -1
    r.guards = -1
    r.primary = -1
    r.exchange = -1
    r.slot = -1
    r.ally = -1
    for i = 0, #r.pictures - 1 do r.pictures[i].kind = -1 end
    for i = 0, #r.gains - 1 do r.gains[i].kind = -1 end
    r.refresh = kind ~= "necromancer" and kind ~= "conflict"
    if encounters[kind](e, out) then out.mode = "cards" end
end

local function rescue(e: E.BattleDeploy, r: E.BattleDeployResult)
    if e.stage ~= "rescue" or e.enemies <= 0 then return end
    r.groups = if e.enemies % 3 == 0 then 3 elseif e.enemies % 2 == 0 then 2 else 1
    r.rescueHex = 94
end

return table.freeze({encounter = encounter, rescue = rescue})
