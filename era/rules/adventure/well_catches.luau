--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("../api/visit")
local State = require("../api/state")

local stock = State.slots()
local prize = stock.counter()
local troopSlot = stock.counter()
local fishingSpell = stock.counter()
local artifact = stock.counter()
local scrollSpell = stock.counter()
local quantity = stock.counter()
local resource = stock.counter()
local severity = stock.counter()

-- A visit follows one branch. Only the chosen offer crosses its prompt.
local sale = State.memo()
local buyerUnit = sale.counter()
local buyerCount = sale.counter()
local price = sale.counter()
local hazard = State.memo().counter()
local tunnelLoot = State.memo()
local guard = tunnelLoot.counter()
local mineral = tunnelLoot.counter()
local spoils = tunnelLoot.counter()
local coins = tunnelLoot.counter()

local well = V.sites.well
local words = T.fishing_well
local gold = C.resource.gold
local creature = C.creature
-- The well's monthly deck sends each draw to its own visit phase.
local arrive, castLine, empty, offer = 0, 1, 2, 3
local oddity, trade, beast, victory, chest, openChest = 10, 11, 20, 21, 30, 31
local tunnel, dive, countWells, exit, treasure, reward = 40, 41, 42, 43, 44, 45
local pending, drawn = 50, 60
local catches = {
    {key = "oddity", phase = oddity},
    {key = "beast", phase = beast},
    {key = "chest", phase = chest},
    {key = "tunnel", phase = tunnel},
}

-- A catch already paid for is available even with no movement. Only
-- inspect the beast here so it stays pending until combat settles it.
local function collect(e: E.Visit, r: E.VisitResult, start: number, fallback: number)
    local index = if e.phase == arrive then 1 else e.phase - start + 1
    local catch = catches[index]
    r.action = if catch.phase == beast then "inspect" else "stage"
    r.command = catch.key
    r.phase = catch.phase
    local last = if e.randomMap then #catches else #catches - 1
    r.otherwise = if index == last then fallback else start + index
end

local function describe(site: E.LandmarkView): string
    return if site.randomMap then words.randomMap() else words.fixedMap()
end

local function pick(list: {number}): number
    return if #list == 0 then -1 else list[1 + G.roll(0, #list - 1)]
end

local function fill(e: E.SiteStart, r: E.SiteStartResult)
    local spells: {number} = {}
    local gear: {number} = {}
    for id = 0, #e.level - 1 do
        if e.level[id] > 0 then table.insert(spells, id) end
    end
    for id = 7, 158 do
        if e.prices[id] >= 0 and V.tradable(id) then table.insert(gear, id) end
    end
    prize.set(r.state, G.roll(1, 7))
    troopSlot.set(r.state, G.roll(0, 6))
    fishingSpell.set(r.state, pick(spells))
    artifact.set(r.state, pick(gear))
    scrollSpell.set(r.state, pick(spells))
    quantity.set(r.state, G.roll(3, 8))
    resource.set(r.state, G.roll(0, 6))
    severity.set(r.state, G.roll(1, 3))
end

local original: {[number]: number} = {
    [creature.iceElemental] = creature.waterElemental,
    [creature.magmaElemental] = creature.earthElemental,
    [creature.stormElemental] = creature.airElemental,
    [creature.energyElemental] = creature.fireElemental,
    [creature.enchanter] = creature.archMage,
    [creature.sharpshooter] = creature.grandElf,
    [creature.arcticSharpshooter] = creature.sharpshooter,
    [creature.lavaSharpshooter] = creature.sharpshooter,
    [creature.gorynych] = creature.chaosHydra,
    [creature.warZealot] = creature.zealot,
    [creature.santaGremlin] = creature.masterGremlin,
    [creature.sacredPhoenix] = creature.phoenix,
}

local function beforeUpgrade(unit: number): number
    if original[unit] then return original[unit] end
    if unit >= creature.supremeArchangel and unit < creature.sacredPhoenix then
        return creature.archangel + (unit - creature.supremeArchangel) * 14
    end
    if unit > 0 and unit < 132 and unit % 2 == 1 and unit ~= creature.earthElemental and unit ~= creature.waterElemental then
        return unit - 1
    end
    return -1
end

local function otherTroops(e: E.Visit, slot: number): boolean
    for i = 0, #e.troops - 1 do
        if i ~= slot and e.troops[i].unit >= 0 and e.troops[i].count > 0 then return true end
    end
    return false
end

local function bid(e: E.Visit, slot: number): number
    local t = e.troops[slot]
    if t.unit < 0 or t.count == 0 or t.banners ~= 0 or not otherTroops(e, slot) or e.costs[t.unit] <= 0 then return 0 end
    local value = math.min(2147483647, t.count * e.costs[t.unit])
    return G.measure("reward", value, {high = V.credit(e, gold, 2147483647)})
end

local finds = {
    "a soggy sandwich", "a single boot", "a rusty sword", "a lamb chop", "a fistful of mud",
    "a mossy stone", "a tiny trout", "a bucket with no bottom", "a mermaid's comb",
    "another fishing line", "a worm", "a bottle full of echoes", "a dragon's scale",
    "a sun hat", "an anchor", "an angry duck", "a lost cork", "an electric eel",
}

local function catchLine(e: E.Visit, r: E.VisitResult, slot: number)
    local kind = G.roll(0, 30)
    local spell = fishingSpell.get(e.state)
    if kind < #finds then
        r.prompt = words.caught({catchName = finds[kind + 1]})
    elseif kind == 18 and e.worn[15] < 0 then
        r.artifact = C.item.firstAidTent
        r.prompt = words.tent()
    elseif kind == 21 then
        local loss = math.min(G.roll(2, 10), math.max(0, e.wallet.resources[gold]))
        r.payment.change[gold] = -loss
        r.prompt = words.lostGold({gold = loss})
    elseif kind == 22 or kind == 19 then
        r.morale = if kind == 19 then 1 else -1
        r.prompt = if r.morale > 0 then words.supper() else words.storm()
    elseif kind == 24 and spell >= 0 and e.allowed[spell] and not e.learned[spell] and e.spellbook then
        r.spell = spell
        V.picture(r.pictures[0], V.icon.spell, spell)
        r.prompt = words.learnSpell({spell = G.name("spell", spell)})
    elseif kind >= 25 and kind <= 27 then
        local t = e.troops[slot]
        local amount = bid(e, slot)
        if amount == 0 then
            r.prompt = words.noOffer()
            return
        end
        buyerUnit.set(r.memo, t.unit)
        buyerCount.set(r.memo, t.count)
        price.set(r.memo, amount)
        V.ask(r, trade, words.sellTroops({count = t.count, gold = amount, troops = V.troopName(t.unit, t.count)}))
    elseif kind >= 28 then
        local passengers: {number} = {}
        for unit = 0, creature.troll do
            if e.health[unit] > 0 and (unit < creature.azureDragon or unit > creature.rustDragon) then
                table.insert(passengers, unit)
            end
        end
        if #passengers == 0 then return end
        r.joiner = pick(passengers)
        r.joining = 1
        r.prompt = words.passenger()
    else
        r.prompt = words.bowl()
    end
end

local function open(e: E.Visit, r: E.VisitResult, slot: number)
    if e.choice ~= 1 then
        r.reply = "cancel"
        return
    end
    local t = e.troops[slot]
    local id, scroll, amount = artifact.get(e.state), scrollSpell.get(e.state), math.max(3, quantity.get(e.state))
    local kind = hazard.get(e.memo)
    if kind == 1 and t.count > 0 and t.count < 2147483647 then
        local more = G.measure("growth", t.count, {low = t.count}) - t.count
        if more == 0 then return end
        r.stacks[slot].kind = "adjust"
        r.stacks[slot].unit = t.unit
        r.stacks[slot].count = more
        r.prompt = words.reinforcements({count = more, troops = V.troopName(t.unit, more)})
    elseif kind == 3 then
        local currency = resource.get(e.state)
        if currency == gold then currency = if e.mithril then C.resource.mithril else C.resource.gems end
        r.payment.change[currency] = V.credit(e, currency, amount)
        V.picture(r.pictures[0], currency, r.payment.change[currency])
        r.prompt = words.resources()
    elseif kind == 4 and V.canBuy(e, id) and V.hasRoom(e) then
        r.artifact = id
        V.picture(r.pictures[0], V.icon.artifact, id)
        r.prompt = words.artifact({artifact = G.name("artifact", id)})
    elseif kind == 5 and t.count > 0 and beforeUpgrade(t.unit) >= 0 then
        local base = beforeUpgrade(t.unit)
        for i = 0, #e.troops - 1 do
            if e.troops[i].unit == t.unit and e.troops[i].banners == 0 then
                r.stacks[i].kind = "retrain"
                r.stacks[i].unit = base
                r.stacks[i].count = e.troops[i].count
            end
        end
        r.prompt = words.retrained({troops = G.name("units", t.unit), untrained = G.name("units", base)})
    elseif kind == 6 then
        local vulnerable = if otherTroops(e, slot) then t.count else t.count - 1
        local loss = math.min(vulnerable, math.max(1, t.count // 10) * severity.get(e.state))
        if loss <= 0 then
            r.prompt = words.trapMiss()
            return
        end
        r.stacks[slot].kind = "casualties"
        r.stacks[slot].unit = t.unit
        r.stacks[slot].count = loss
        r.prompt = words.trapHit({count = loss, troops = V.troopName(t.unit, loss)})
    elseif kind == 7 and scroll >= 0 and e.allowed[scroll] and V.hasRoom(e) then
        r.scroll = scroll
        V.picture(r.pictures[0], V.icon.spell, scroll)
        r.prompt = words.scroll({spell = G.name("spell", scroll)})
    else
        r.payment.change[gold] = V.credit(e, gold, amount * 100)
        r.prompt = words.recoverGold({gold = r.payment.change[gold]})
    end
end

local function deadEnd(e: E.Visit, r: E.VisitResult)
    local unit = if e.expanded then G.roll(creature.supremeArchangel, creature.sacredPhoenix) else creature.blackDragon
    guard.set(r.memo, unit)
    mineral.set(r.memo, G.roll(0, 5))
    spoils.set(r.memo, G.roll(4, 8))
    coins.set(r.memo, G.roll(2000, 4000))
    V.ask(r, treasure, words.challenge({guardian = G.name("unit", unit)}))
end

local function findWell(r: E.VisitResult, phase: number)
    r.action = "find"
    r.phase = phase
    r.search = "well"
    r.includeSelf = true
    r.underVisitors = true
end

local function visit(e: E.Visit, r: E.VisitResult)
    if not e.human then
        r.reply = "refuse"
        return
    end
    r.requireArmy = true
    local slot = math.clamp(troopSlot.get(e.state), 0, 6)
    local t = e.troops[slot]
    if e.phase == arrive or (e.phase >= pending and e.phase < pending + #catches) then
        collect(e, r, pending, offer)
    elseif e.phase == offer then
        if e.movement <= 0 then r.prompt = words.noMovement() else V.ask(r, castLine, words.castLine()) end
    elseif e.phase == castLine then
        if e.choice ~= 1 or e.movement <= 0 then
            r.reply = "cancel"
            return
        end
        r.action = "stage"
        r.command = if e.randomMap then "explore" else "cast"
        r.phase = drawn
        r.otherwise = empty
        r.settleChoice = "cancel"
    elseif e.phase >= drawn and e.phase < drawn + #catches then
        collect(e, r, drawn, empty)
    elseif e.phase == empty then
        r.prompt = words.emptyWell()
    elseif e.phase == oddity then
        catchLine(e, r, slot)
    elseif e.phase == trade then
        if e.choice ~= 1 then
            r.reply = "cancel"
        elseif t.unit == buyerUnit.get(e.memo) and t.count == buyerCount.get(e.memo)
            and price.get(e.memo) > 0 and bid(e, slot) == price.get(e.memo) then
            r.stacks[slot].kind = "dismiss"
            r.payment.change[gold] = price.get(e.memo)
            r.prompt = words.sold()
        end
    elseif e.phase == beast then
        V.fight(r, victory, creature.waterElemental, 8, 1)
        r.command = "beast"
    elseif e.phase == chest then
        local kind = prize.get(e.state)
        hazard.set(r.memo, if kind == 5 and beforeUpgrade(t.unit) < 0 then 6 else kind)
        r.hazard = true
        V.ask(r, openChest, words.openChest())
    elseif e.phase == openChest then
        open(e, r, slot)
    elseif e.phase == tunnel then
        V.ask(r, dive, words.dive())
    elseif e.phase == dive then
        if e.choice ~= 1 then r.reply = "cancel"
        elseif slot > 1 then deadEnd(e, r)
        else findWell(r, countWells) end
    elseif e.phase == countWells then
        if e.hits == 0 then
            deadEnd(e, r)
        else
            findWell(r, exit)
            r.pick = G.roll(0, e.hits - 1)
        end
    elseif e.phase == exit then
        -- A covered well or the tunnel's own mouth is a dead end.
        if e.found and not e.targetCovered and (e.x ~= e.targetX or e.y ~= e.targetY or e.z ~= e.targetZ) then
            r.action = "travel"
            r.prompt = words.current()
        else
            deadEnd(e, r)
        end
    elseif e.phase == treasure then
        if e.choice == 1 then V.fight(r, reward, guard.get(e.memo), 1) else r.reply = "cancel" end
    elseif e.phase == reward and e.victory then
        local currency = mineral.get(e.memo)
        r.payment.change[currency] = V.credit(e, currency, spoils.get(e.memo))
        r.payment.change[gold] = V.credit(e, gold, coins.get(e.memo))
        V.picture(r.pictures[0], currency, r.payment.change[currency])
        V.picture(r.pictures[1], gold, r.payment.change[gold])
        r.prompt = words.hoard()
    end
end

return V.site({
    id = well,
    name = words.name,
    attach = "magicWell",
    configure = function(_: E.Landmark, r: E.LandmarkResult) r.early = true end,
    start = fill,
    describe = describe,
    visit = visit,
})
