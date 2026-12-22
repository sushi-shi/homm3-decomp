--!strict
-- ERA Scripts 795
local api = require("./api")
local night = require("./night")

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

local function selectTroops(e: api.NightEncounter, filter: number, by: number, least: boolean): number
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

local undead = {{58,59,141}, {60,61,159}, {62,63,63}, {64,65,65}, {66,67,172}, {68,69,69}, {154,154,196}}
local function convert(e: api.NightEncounter, r: api.NightEncounterResult)
    local s = e.site
    local criteria = {0, 2, 3, 4}
    local slot = selectTroops(e, 4, criteria[s.subtype+1], s.subtype ~= 1)
    if slot < 0 then return end
    local t = e.troops[slot]
    local row = math.clamp(t.level + s.quantity, 1, 7)
    local result = undead[row][s.variant+1]
    if result == 196 and t.hp * t.count < e.hp[196] then result = 154 end
    if e.fight[result] <= 0 then result = undead[row][1] end
    if e.fight[result] <= 0 then return end
    r.consume, r.accept = true, row >= 3
    r.exchange, r.slot = result, slot
    r.amount = math.min(32767, t.count, t.count * t.fight // e.fight[result] + 1)
    r.question = "Agree to the transformation?"
end

local function sale(e: api.NightEncounter, r: api.NightEncounterResult)
    if e.offer < 0 then return end
    local res, wealth = 0, e.funds[0] // 2
    for i = 1, 6 do
        local balance = e.funds[i] // (if i == 6 then 1000 elseif i == 2 then 2 else 1)
        if balance < wealth then res, wealth = i, balance end
    end
    local cash = e.price * e.site.quantity // 100
    cash = cash * (if e.rarity == 4 then 5 elseif e.rarity == 8 then 6 elseif e.rarity == 16 then 7 else 4) // 4
    local reward = if res == 6 then cash // 500 * 500 elseif res == 0 or res == 2 then cash // 400 else cash // 800
    r.consume, r.accept, r.sell = true, e.site.quantity >= 100, true
    r.give[res] = math.min(1000000, reward)
    r.question = "Exchange an artifact from the backpack for some resources?"
end

local function conflict(e: api.NightEncounter, r: api.NightEncounterResult)
    local s = e.site
    if s.unit < 0 or s.other < 0 or e.fight[s.other] <= 0 or e.fight[s.unit] <= 0 then return end
    local level = math.max(1, e.tier+1)
    local aid = math.min(32767, e.day * 3 // (level * level) + 1)
    local enemies = math.min(32767, aid * e.fight[s.unit] * s.quantity // 3 // e.fight[s.other] + 1)
    local value = math.max(0, e.value // 2)
    r.ally, r.aided = s.unit, aid
    r.consume = true
    r.gold = math.min(2147483647, value * aid)
    if e.human then
        r.guards, r.count = s.other, enemies
        r.question = "Join the battle and protect the outnumbered troops?"
        return
    end
    local power, vacant = 0, -1
    for i = 0, 6 do
        local t = e.troops[i]
        power += t.fight*t.count
        if t.count <= 0 and vacant < 0 then vacant = i end
    end
    if power // 2 < enemies * e.fight[s.other] then return end
    r.accept = true
    if power // 5 < enemies * e.fight[s.other] then
        r.give[6] = math.min(1000000, aid // 2 * value)
        return
    end
    local weakest = selectTroops(e, 0, 3, true)
    if vacant >= 0 then
        r.slot = vacant
    elseif weakest >= 0 and score(e.troops[weakest], 3)*3 < aid*e.fight[s.unit] then
        r.slot = weakest
    else
        r.give[6] = math.min(1000000, r.gold)
        return
    end
    r.exchange, r.amount = s.unit, aid
end

local function encounter(e: api.NightEncounter, r: api.NightEncounterResult)
    local s = e.site
    local res, q = s.resource, s.quantity
    r.buy, r.guards, r.primary, r.exchange, r.slot, r.ally = -1,-1,-1,-1,-1,-1
    if s.kind == "stash" then
        r.consume, r.accept = true, true
        r.give[res] = q
        if e.human then r.guards, r.count = s.unit, s.subtype end
        r.question = "Attack the guards for the cache?"
    elseif s.kind == "merchant" and e.funds[res] >= q then
        r.consume, r.accept = true, not e.equipped
        r.take[res], r.buy = q, s.subtype
        r.question = "Purchase the artifact for this price?"
    elseif s.kind == "instructor" then
        local slot = selectTroops(e, s.subtype, s.variant, q == 1)
        if slot < 0 then return end
        local t = e.troops[slot]
        if t.experience >= t.maximum then return end
        local missing = 100 - t.experience * 100 // t.maximum
        local price = math.max(100, t.fight * t.count * missing // 500)
        if price > e.funds[6] or price > 1000000 then return end
        r.consume = true
        r.accept = price <= e.funds[6] // 2 and t.count >= (7-t.level)^2 * 4
        r.slot, r.train, r.take[6], r.spendMovement = slot, true, price, math.max(0, e.movement)
        r.question = "Spend a day and gold on training the troops?"
    elseif s.kind == "mentor" and e.funds[res] >= q then
        r.consume, r.accept = true, q <= e.funds[res] // 2
        r.primary, r.points = s.subtype, s.variant
        r.take[res], r.spendMovement = q, s.variant*300
        r.question = "Will you pay for a lesson with a mentor?"
    elseif s.kind == "ghost" and e.mana >= q * 20 then
        r.consume, r.accept = true, true
        r.spendMana = q*20
        for i = 0, (if e.mithril then 7 else 6) do
            r.give[i] = (1 + e.roll[i] % (q+1)) * (if i == 6 then 100 else 1)
        end
        r.question = "Give some spell points to the disappearing ghost?"
    elseif s.kind == "necromancer" then
        convert(e, r)
    elseif s.kind == "hoarder" then
        sale(e, r)
    elseif s.kind == "conflict" then
        conflict(e, r)
    elseif s.kind == "assassins" and e.funds[6] >= q then
        r.consume, r.accept = true, true
        r.hire, r.take[6] = s.subtype, if e.human then q else q // 2
        r.question = "Redeem the lives of some {Assassins}?"
    end
end

local function assassins(e: api.Assassins, r: api.AssassinsResult)
    r.strike = e.count > 0 and e.roll < 25
    r.attack, r.defense, r.hp, r.low, r.high = 10,10,20,5,7
    r.ransom = 200 * e.count
end

return {onNightPatrol=night.patrol, onNightSeed=night.seed, onNightEncounter=encounter,
        onAssassins=assassins, onDescription=night.description}
