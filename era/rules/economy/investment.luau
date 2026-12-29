--!strict
local E = require("../api/events")
local G = require("../api/game")
local R = require("../api/catalog").resource
local words = require("../api/text").town_investment
local gcd = require("./holdings").commonDivisor

local function income(e: E.TownIncome, r: E.TownIncomeResult)
    r.total = math.min(2147483647, r.total + e.reserve)
end

local function hint(e: E.TownNote, r: E.TownNoteResult)
    if e.kind == "dwellings" then
        r.message = words.dwellingHint()
    elseif e.kind == "hall" then
        r.message = words.hallHint()
    elseif e.kind == "growth" then
        r.message = "\n" .. words.growthBonus({growth = e.number})
    end
end

local function reserveGain(): number
    return G.measure("reward", 0, {low = 1, high = 1000000})
end

local function growth(tier: E.ProjectTier): number
    local normal = math.max(0, tier.growth - tier.weekBonus)
    return G.measure("growth", normal, {low = 1, high = 10})
end

-- A computer town spends its daily permit only on a finished building
-- that can still grow. One roll covers both kinds of subsidy.
local function subsidy(e: E.TownProject, r: E.TownProjectResult)
    if e.day <= 1 or not e.computer or e.locked then return end
    local chance = G.measure("chance", 0)
    local hallChance = chance // 3
    local step = gcd(100, gcd(chance, hallChance))
    local roll = G.roll(1, 10000 // step) * step
    if roll > chance then return end
    if roll <= hallChance then
        if not e.hall or e.reserve >= 1000000 then return end
        r.slot = -1
        r.increase = math.min(reserveGain(), 1000000 - e.reserve)
    else
        local slot = G.roll(0, 6)
        local tier = e.tiers[slot]
        if not tier.built or tier.issued >= 16000 then return end
        r.slot = slot
        r.increase = math.min(growth(tier), 16000 - tier.issued)
    end
    r.action = "grant"
end

local rareByFaction = {R.gems, R.crystal, R.gems, R.mercury, R.mercury,
    R.sulfur, R.crystal, R.sulfur, R.mercury}

local function rareMaterial(tier: E.ProjectTier): number?
    for _, id in ipairs({R.mercury, R.sulfur, R.crystal, R.gems}) do
        if tier.price[id] > 0 then return id end
    end
    return nil
end

local function invest(e: E.TownProject, r: E.TownProjectResult)
    if e.step == "daily" then
        subsidy(e, r)
        return
    end
    r.action = "notice"
    if e.locked then
        r.message = words.alreadyInvested()
        return
    end
    if e.step == "menu" then
        for slot = 0, #e.tiers - 1 do
            if e.tiers[slot].built then
                r.action, r.message = "choose", words.chooseDwelling()
                return
            end
        end
        r.message = words.needDwelling()
        return
    end
    local hall = e.step == "hall"
    if hall and not e.hall then
        r.message = words.needHall()
        return
    end
    local tier = e.tiers[if hall then 6 else e.slot]
    if not hall and not tier.built then return end
    local issued = if hall then e.reserve else tier.issued
    local room = (if hall then 1000000 else 16000) - issued
    if room <= 0 then
        r.message = words.productionLimit()
        return
    end

    local rare = rareMaterial(tier)
    r.slot = if hall then -1 else e.slot
    local gain = if hall then reserveGain() else growth(tier)
    r.increase = math.min(room, gain)
    if hall then
        local price = G.measure("cost", 0, {rank = issued // gain, low = 1, high = 2147483})
        r.cost[R.gold] = 1000 * price
        if e.mithril then
            r.cost[R.mithril] = price
        else
            r.cost[R.wood], r.cost[R.ore] = price, price
            r.cost[rare or rareByFaction[e.faction + 1]] = price
        end
    else
        local multiple = 1 + issued // gain
        for _, id in ipairs({R.wood, R.ore}) do
            r.cost[id] = if tier.price[id] < 5 then 5 * multiple else tier.price[id]
        end
        -- A sale has already reduced the price in the town's offer.
        local factor = 5 * gain
        local gold = tier.price[R.gold] * factor * multiple * (if e.sale then 2 else 1) // 100 * 100
        if gold > 2147483647 or (rare and tier.price[rare] * factor > 2147483647) then
            r.increase, r.message = 0, words.treasuryLimit()
            return
        end
        r.cost[R.gold] = gold
        if rare then r.cost[rare] = tier.price[rare] * factor end
    end

    local affordable = true
    for id = 0, #r.cost - 1 do
        if r.cost[id] > 0 and r.cost[id] > e.wallet.resources[id] then affordable = false end
    end
    local offer = if hall then words.hallOffer({current = issued, increase = r.increase})
        else words.dwellingOffer({current = issued, increase = r.increase, units = G.name("units", tier.unit)})
    r.message = offer .. "\n\n" .. (if affordable then words.confirm() else words.needResources())
    if affordable then r.action = "buy" end
end

return table.freeze({invest = invest, income = income, hint = hint})
