--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local R = C.resource
local words = require("../api/text").town_investment
local gcd = require("./holdings").commonDivisor

-- What a town has bought so far. It stays with the town, whoever rules it.
local reserve = State.town("town_investment.gold")
local breeding: {State.Saved<W.Town>} = {}
for tier = 1, 7 do breeding[tier] = State.town("town_investment.growth" .. tier) end
-- One improvement a day.
local lastDay = State.town("town_investment.day")
local mostGold, mostGrowth = 1000000, 16000

-- The upgraded dwellings follow that of the last tier on the town's list.
local lastTier = C.townDwelling.tier7
local function standing(town: W.Town, tier: number): boolean
    return town:has(C.building.dwelling0Upg + tier - 1) and town:unit(tier + lastTier) >= C.creature.first
end

local function richTown(town: W.Town): boolean
    return town.hall >= C.hall.city
end

local function number(e: E.TownNumber, r: E.TownNumberResult)
    local town = e.town
    if not town then return end
    if e.what == "income" then
        r.value = math.min(2147483647, r.value + reserve:get(town))
    elseif e.what == "growth" and e.id >= C.townDwelling.upgraded1 then
        r.value += breeding[e.id - lastTier]:get(town)
    end
end

local function hint(e: E.Describing, r: E.DescribingResult)
    if e.item == "growth" and e.town and e.slot >= C.townDwelling.upgraded1 then
        local more = breeding[e.slot - lastTier]:get(e.town)
        if more > 0 then r.text ..= "\n" .. words.growthBonus({growth = more}) end
    elseif e.popup then
        return
    elseif e.item == "portrait" then
        r.text = words.dwellingHint()
    elseif e.item == "hall" then
        r.text = words.hallHint()
    end
end

local function goldGain(): number
    return G.measure("reward", 0, {low = 1, high = 1000000})
end

-- What the week or a sale changes does not count for good.
local function growthGain(unit: W.Creature): number
    return G.measure("growth", unit.usualGrowth, {low = 1, high = 10})
end

-- A computer town spends its daily permit only on a finished building
-- that can still grow. One roll covers both kinds of subsidy.
local function subsidize(town: W.Town, owner: W.Player)
    local chance = G.measure("chance", 0)
    local hallChance = chance // 3
    local step = gcd(100, gcd(chance, hallChance))
    local roll = G.roll(1, 10000 // step) * step
    if roll > chance then return end
    if roll <= hallChance then
        local spent = reserve:get(town)
        if not richTown(town) or spent >= mostGold then return end
        local gain = math.min(goldGain(), mostGold - spent)
        reserve:set(town, spent + gain)
        -- The income of this day is paid already.
        owner:give(R.gold, gain)
    else
        local tier = 1 + G.roll(0, 6)
        local unit = W.game:creature(town:unit(tier + lastTier))
        local spent = breeding[tier]:get(town)
        if not unit or not standing(town, tier) or spent >= mostGrowth then return end
        breeding[tier]:set(town, spent + math.min(growthGain(unit), mostGrowth - spent))
    end
    lastDay:set(town, W.game.day)
end

local function dawn(_: E.DayStarted, _: E.DayStartedResult)
    if W.game.day <= 1 then return end
    for _, town in ipairs(W.game.towns) do
        local owner = town.owner
        if owner and owner.alive and not owner.human then subsidize(town, owner) end
    end
end

local rares: {C.Resource} = {R.mercury, R.sulfur, R.crystal, R.gems}
local rareByFaction: {C.Resource} = {R.gems, R.crystal, R.gems, R.mercury, R.mercury,
    R.sulfur, R.crystal, R.sulfur, R.mercury}

local function rareMaterial(unit: W.Creature?): C.Resource?
    if unit then
        for _, id in ipairs(rares) do
            if unit:cost(id) > 0 then return id end
        end
    end
    return nil
end

type Bill = {[C.Resource]: C.Amount}

local function hallPrice(town: W.Town, spent: number, gain: number): Bill
    local price = G.measure("cost", 0, {rank = spent // gain, low = 1, high = 2147483})
    local bill: Bill = {[R.gold] = 1000 * price}
    if G.enabled("mithril") then
        bill[R.mithril] = price
    else
        bill[R.wood], bill[R.ore] = price, price
        local strongest = C.townDwelling.upgraded7
        bill[rareMaterial(W.game:creature(town:unit(strongest))) or rareByFaction[town.faction + 1]] = price
    end
    return bill
end

-- Nothing when the sum passes what a treasury can hold.
local function dwellingPrice(unit: W.Creature, spent: number, gain: number): Bill?
    local multiple = 1 + spent // gain
    local bill: Bill = {}
    for _, id in ipairs({R.wood, R.ore}) do
        local price: C.Amount = unit:cost(id)
        bill[id] = if price < 5 then 5 * multiple else price
    end
    -- A sale has already reduced the price of today.
    local today = unit:cost(R.gold)
    local factor = 5 * gain
    local gold: C.Amount = today * factor * multiple * (if today < unit:usualCost(R.gold) then 2 else 1) // 100 * 100
    local rare = rareMaterial(unit)
    if gold > 2147483647 or (rare and unit:cost(rare) * factor > 2147483647) then return nil end
    bill[R.gold] = gold
    if rare then bill[rare] = unit:cost(rare) * factor end
    return bill
end

-- Show the offer and take the payment. True once it is paid.
local function sell(owner: W.Player, text: string, bill: Bill, order: {C.Resource}, pictures: {number}): boolean
    local ui = W.ui
    local affordable = true
    for _, id in ipairs(order) do
        local price: C.Amount = bill[id] or 0
        if price > 0 then
            table.insert(pictures, C.picture.smallResource + id)
            table.insert(pictures, price)
            if price > owner:resource(id) then affordable = false end
        end
    end
    if not affordable then
        ui:message(text .. "\n\n" .. words.needResources(), pictures)
        return false
    end
    if not ui:ask(text .. "\n\n" .. words.confirm(), pictures) then return false end
    for id = R.first, R.last do
        if (bill[id] or 0) > 0 and not owner:take(id, bill[id]) then return false end
    end
    ui:sound("buildtwn.82M")
    return true
end

local function expandHall(town: W.Town, owner: W.Player)
    local ui, spent = W.ui, reserve:get(town)
    if not richTown(town) then
        ui:message(words.needHall())
        return
    elseif spent >= mostGold then
        ui:message(words.productionLimit())
        return
    end
    local gain = goldGain()
    local more = math.min(mostGold - spent, gain)
    if sell(owner, words.hallOffer({current = spent, increase = more}), hallPrice(town, spent, gain),
        {R.gold, R.mercury, R.sulfur, R.crystal, R.gems, R.mithril, R.wood, R.ore}, {}) then
        reserve:set(town, spent + more)
        lastDay:set(town, W.game.day)
    end
end

local function expandDwelling(town: W.Town, owner: W.Player)
    local ui = W.ui
    local tiers: {number}, pictures: {number} = {}, {}
    for tier = 1, 7 do
        if standing(town, tier) then
            table.insert(tiers, tier)
            table.insert(pictures, C.picture.monster)
            table.insert(pictures, town:unit(tier + lastTier) + 65536 * breeding[tier]:get(town))
        end
    end
    if #tiers == 0 then
        ui:message(words.needDwelling())
        return
    end
    local choice = ui:choose(words.chooseDwelling(), pictures, true)
    if not choice then return end
    local tier = tiers[choice]
    local unit = W.game:creature(town:unit(tier + lastTier))
    if not unit then return end
    local spent = breeding[tier]:get(town)
    if spent >= mostGrowth then
        ui:message(words.productionLimit())
        return
    end
    local gain = growthGain(unit)
    local more = math.min(mostGrowth - spent, gain)
    local bill = dwellingPrice(unit, spent, gain)
    if not bill then
        ui:message(words.treasuryLimit())
        return
    end
    local offer = words.dwellingOffer({current = spent, increase = more, units = G.name("units", unit.id)})
    if sell(owner, offer, bill, {R.wood, R.ore, R.gold, R.mercury, R.sulfur, R.crystal, R.gems, R.mithril},
        {C.picture.monster, unit.id}) then
        breeding[tier]:set(town, spent + more)
        lastDay:set(town, W.game.day)
    end
end

local function click(e: E.Clicked, r: E.ClickedResult)
    local town, owner = e.town, W.game.current
    if not town or not owner or town.owner ~= owner or (e.item ~= "hall" and e.item ~= "portrait") then return end
    r.handled = true
    if lastDay:get(town) == W.game.day then
        W.ui:message(words.alreadyInvested())
    elseif e.item == "hall" then
        expandHall(town, owner)
    else
        expandDwelling(town, owner)
    end
end

return table.freeze({number = number, hint = hint, dawn = dawn, click = click})
