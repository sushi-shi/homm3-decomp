--!strict
--@library
-- ERA Scripts 795. The selected patrol offers at most one encounter.
-- A passing offer leaves the terms in place for another visitor.
local api = require("./api")
local c = require("./ids").creature
local say = require("./text_es795").say

-- The pictures of the window.
local artifact, experience, monster, attack, mana = 8, 17, 21, 31, 35
local mixed = 7 -- several resources; with a number, mithril

local function match(t: api.Company, filter: number): boolean
    if filter == 1 then return not t.shooter and not t.flyer end
    if filter == 2 then return t.shooter end
    if filter == 3 then return t.flyer end
    if filter == 4 then return t.living end
    return true
end

local function score(t: api.Company, by: number): number
    if by == 0 then return t.level end
    if by == 1 then return t.fight end
    if by == 2 then return t.count end
    if by == 3 then return t.count * t.fight end
    return t.experience
end

-- FU8098, lines 176 to 211.
local function selectTroops(e: api.SearchParty, filter: number, by: number, least: boolean): number
    local best, slot = 0, -1
    for i = 0, 6 do
        local group = e.troops[i]
        if group.unit >= 0 and group.count > 0 and match(group, filter) then
            local value = score(group, by)
            if slot < 0 or (if least then value < best else value > best) then best, slot = value, i end
        end
    end
    return slot
end

-- "face" is a frame of opt795he.def, the picture of the visitor.
local function ask(r: api.VisitCards, event: number, part: string, face: number, values: any?)
    local key = "es.795.events." .. tostring(event) .. "."
    r.text, r.question = say(key .. part, values), say(key .. "question")
    r.visitor.kind, r.visitor.id = -1, face
    r.look = true
    r.hints[0], r.hints[1], r.hints[2] =
        say("es.795.dlg.accept"), say("es.795.dlg.decline"), say("es.795.dlg.view")
end

local function show(r: api.VisitCards, place: number, kind: number, id: number, caption: string)
    r.pictures[place].kind, r.pictures[place].id = kind, id
    r.captions[place] = caption
end

-- FU8001, lines 378 to 408.
local function stash(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    local s = e.site
    result.mode, result.pick = "cards", 1
    r.payment.change[s.resource] = s.quantity
    if not visit.human then return end
    r.guards, r.count = s.unit, s.subtype
    local number = s.quantity - 3 + api.draw(0, 7)
    if s.resource == 6 then number = (s.quantity - 600 + api.draw(0, 1200)) // 100 * 100 end
    local guards = s.subtype - 5 + api.draw(0, 11)
    ask(r, 1, "0", 0)
    r.visitor.kind, r.visitor.id = monster, s.unit
    show(r, 0, s.resource, 0, "~ " .. number)
    show(r, 1, monster, s.unit, "~ " .. guards)
    r.done = say("es.795.events.1.end")
    r.gains[0].kind, r.gains[0].id = s.resource, s.quantity
end

-- Equipment effects include components of an assembled artifact.
-- A computer buyer also needs a vacant legal slot and no spare copy.
local function useful(e: api.SearchParty): boolean
    if e.wearing then return false end
    for i = 0, 63 do
        if e.inventory.pack[i] == e.site.subtype then return false end
    end
    for i = 0, 18 do
        if e.fits[i] and e.inventory.body[i] == -1 then return true end
    end
    return false
end

-- FU8002, lines 410 to 452.
local function merchant(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    local s = e.site
    if visit.wallet.resources[s.resource] < s.quantity then return end
    result.mode, result.pick = "cards", if useful(e) then 1 else 0
    r.payment.change[s.resource], r.buy = -s.quantity, s.subtype
    ask(r, 2, tostring(s.resource), 3 + s.resource)
    show(r, 0, artifact, s.subtype, "+1")
    show(r, 1, s.resource, 0, "- " .. s.quantity)
end

-- FU8003, lines 454 to 505.
local function instructor(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    local s = e.site
    local slot = selectTroops(e, s.subtype, s.variant, s.quantity == 1)
    if slot < 0 then return end
    local t = e.troops[slot]
    if t.experience >= t.tenth then return end
    local missing = 100 - t.experience * 100 // t.tenth
    -- Before multiplying by the stack size, bound the product to what
    -- the treasury can pay after rounding down. Every admitted integer
    -- product is then exact, even for the largest possible balance.
    local value = t.fight * missing
    if value > 0 and t.count > ((visit.wallet.resources[6]+1)*500-1)//value then return end
    local price = math.max(100, t.count * value // 500)
    if price > visit.wallet.resources[6] then return end
    result.mode = "cards"
    result.pick = if price <= visit.wallet.resources[6] // 2 and t.count >= (7-t.level)^2 * 4 then 1 else 0
    r.slot, r.train, r.payment.change[6], r.spendMovement = slot, true, -price, math.max(0, e.movement)
    ask(r, 3, tostring(s.subtype), 10 + s.subtype)
    show(r, 0, monster, t.unit, tostring(t.count))
    show(r, 1, experience, 0, "+ " .. (t.tenth - t.experience))
    show(r, 2, 6, 0, "- " .. price)
end

-- FU8004, lines 507 to 547.
local function mentor(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    local s = e.site
    if visit.wallet.resources[s.resource] < s.quantity then return end
    result.mode, result.pick = "cards", if s.quantity <= visit.wallet.resources[s.resource] // 2 then 1 else 0
    r.primary, r.points = s.subtype, s.variant
    r.payment.change[s.resource], r.spendMovement = -s.quantity, s.variant * 300
    ask(r, 4, tostring(s.subtype), 14 + s.subtype)
    show(r, 0, attack + s.subtype, 0, "+ " .. s.variant)
    show(r, 1, s.resource, 0, "- " .. s.quantity)
end

-- FU8005, lines 549 to 594.
local function ghost(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    local q = e.site.quantity
    local cost = q * 20
    if e.mana < cost then return end
    result.mode = "cards"
    if not visit.human and cost > e.mana // 2 then return end
    result.pick, r.spendMana = 1, cost
    for i = 0, (if e.mithril then 7 else 6) do
        r.payment.change[i] = api.draw(1, 1 + q) * (if i == 6 then 100 else 1)
    end
    ask(r, 5, "0", 18)
    show(r, 0, mana, 0, "- " .. cost)
    show(r, 1, mixed, 0, "???")
    r.done = say("es.795.events.5.end")
    for i, res in if e.mithril then {1,3,4,5,0,2,6,7} else {1,3,4,5,0,6,2} do
        r.gains[i-1].kind, r.gains[i-1].id = res, r.payment.change[res]
    end
end

local undead = {{58,59,141}, {60,61,159}, {62,63,63}, {64,65,65}, {66,67,172}, {68,69,69}, {154,154,196}}

-- FU8006, lines 596 to 659.
local function convert(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    local s = e.site
    local criteria = {0, 2, 3, 4}
    local slot = selectTroops(e, 4, criteria[s.subtype+1], s.subtype ~= 1)
    if slot < 0 then return end
    local t = e.troops[slot]
    local row = math.clamp(t.level + s.quantity, 1, 7)
    local unit = undead[row][s.variant+1]
    if unit == 196 and t.hp * t.count < e.hp[196] then unit = 154 end
    if e.fight[unit] <= 0 then unit = undead[row][1] end
    if e.fight[unit] <= 0 then return end
    result.mode, result.pick = "cards", if row >= 3 then 1 else 0
    r.exchange, r.slot = unit, slot
    r.amount = math.min(32767, t.count, t.count * t.fight // e.fight[unit] + 1)
    ask(r, 6, "0", 2)
    show(r, 0, monster, t.unit, "- " .. t.count)
    show(r, 1, monster, unit, "+ " .. r.amount)
    r.done = say("es.795.events.6.end")
end

-- FU8007, lines 661 to 731.
local function sale(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    -- Each kind appears once in ID order. Keep the first matching slot
    -- as part of the offer so a later copy cannot be sold in its place.
    local first: {[number]: number} = {}
    local kinds = 0
    for i = 0, 63 do
        local id = e.inventory.pack[i]
        if id >= 7 and id <= 108 and first[id] == nil then
            first[id] = i
            kinds += 1
        end
    end
    if kinds == 0 then return end
    local pick, slot = api.draw(0, kinds - 1), -1
    for id = 7, 108 do
        if first[id] ~= nil then
            if pick == 0 then
                slot = first[id]
                break
            end
            pick -= 1
        end
    end
    if slot < 0 then return end
    local res, wealth = 0, visit.wallet.resources[0] // 2
    for i = 1, 6 do
        local balance = visit.wallet.resources[i] // (if i == 6 then 1000 elseif i == 2 then 2 else 1)
        if balance < wealth then res, wealth = i, balance end
    end
    local quality = e.quality[slot]
    local cash = e.prices[slot] * e.site.quantity // 100
    cash = cash * (if quality == 4 then 5 elseif quality == 8 then 6 elseif quality == 16 then 7 else 4) // 4
    local reward = if res == 6 then cash // 500 * 500 elseif res == 0 or res == 2 then cash // 400 else cash // 800
    result.mode, result.pick = "cards", if e.site.quantity >= 100 then 1 else 0
    r.sell = slot
    r.payment.change[res] = reward
    ask(r, 7, "0", 1)
    r.look = false -- the hero could give the artifact away
    show(r, 0, artifact, e.inventory.pack[slot], "-1")
    show(r, 1, res, 0, tostring(reward))
    r.refuse, r.done = say("es.795.events.7.fail"), say("es.795.events.7.end")
end

-- FU8008, lines 733 to 848.
local function conflict(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    local s = e.site
    if s.unit < 0 or s.other < 0 or e.fight[s.other] <= 0 then return end
    local level = e.tier + 1
    local aid = math.min(32767, visit.day * 3 // (level * level) + 1)
    local enemies = math.min(32767, aid * e.fight[s.unit] * s.quantity // 3 // e.fight[s.other] + 1)
    r.ally, r.aided = s.unit, aid
    result.mode = "cards"
    -- Gold per permanent survivor. In a played battle that count is
    -- known only when the last fight ends.
    r.gold = e.value // 2
    if visit.human then
        r.guards, r.count = s.other, enemies
        local about = math.max(1, aid - 1 + api.draw(0, 2))
        local against = math.max(1, enemies - 1 + api.draw(0, 2))
        ask(r, 8, "0", 0, {defenders = e.names[1], attackers = e.names[2]})
        r.visitor.kind = attack
        show(r, 0, monster, s.unit, "~ " .. about)
        show(r, 1, attack, 0, "")
        show(r, 2, monster, s.other, "~ " .. against)
        r.partly = say("es.795.events.8.fail", {defenders = e.names[0]})
        r.done = say("es.795.events.8.end", {defenders = e.names[0]})
        return
    end
    local power, vacant = 0, -1
    for i = 0, 6 do
        local t = e.troops[i]
        if t.count > 0 then power += t.fight * t.count
        elseif vacant < 0 then vacant = i end
    end
    local danger = enemies * e.fight[s.other]
    if power // 2 < danger then return end
    result.pick = 1
    if power // 5 < danger then
        r.payment.change[6] = aid // 2 * r.gold
        return
    end
    local weakest = selectTroops(e, 0, 3, true)
    if vacant >= 0 then
        r.slot = vacant
    elseif weakest >= 0 and score(e.troops[weakest], 3) * 3 < aid * e.fight[s.unit] then
        r.slot = weakest
    else
        r.payment.change[6] = aid * r.gold
        return
    end
    r.exchange, r.amount = s.unit, aid
end

-- FU8009, lines 928 to 965.
local function employer(visit: api.Adventure, e: api.SearchParty, result: api.AdventureUseResult)
    local r = result.cards
    local s = e.site
    if visit.wallet.resources[6] < s.quantity then return end
    result.mode, result.pick = "cards", 1
    r.hire = s.subtype
    r.payment.change[6] = -(if visit.human then s.quantity else s.quantity // 2)
    ask(r, 9, "0", 0)
    show(r, 0, monster, c.rogue, tostring(s.subtype))
    show(r, 1, 6, 0, "- " .. s.quantity)
    r.refuse = say("es.795.events.9.fail")
    r.done = say("es.795.events.9.end")
end

local events: {[string]: (api.Adventure, api.SearchParty, api.AdventureUseResult) -> ()} = {
    stash = stash, merchant = merchant, instructor = instructor, mentor = mentor, ghost = ghost,
    necromancer = convert, hoarder = sale, conflict = conflict, assassins = employer,
}

local function visit(e: api.AdventureUse, result: api.AdventureUseResult)
    local visitor = e.offer.visit
    if visitor.origin ~= "search" then return end
    local r = result.cards
    local kind = e.search.site.kind
    r.buy, r.sell, r.guards, r.primary, r.exchange, r.slot, r.ally = -1,-1,-1,-1,-1,-1,-1
    for i = 0, 2 do r.pictures[i].kind = -1 end
    for i = 0, 7 do r.gains[i].kind = -1 end
    events[kind](visitor, e.search, result)
    if result.mode ~= "cards" then return end
    r.revise = kind == "instructor" or kind == "necromancer"
    r.refresh = kind ~= "necromancer" and kind ~= "conflict"
    r.large = kind == "ghost"
end

return table.freeze({visit=visit})
