--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local U = C.creature
local Guard = require("./guard_helpers")
local sites = Guard.sites

local function growth(_e: E.Scenario, r: E.ScenarioResult)
    r.guardGrowth = true
end

local function initialBank(e: E.ChallengeWeek, r: E.ChallengeWeekResult)
    r.banks = e.options.day == 1
end

local function bankBonus(e: E.BankGrowth, r: E.BankGrowthResult)
    local slots = 0
    for i = 0, #e.tiers - 1 do
        if e.tiers[i] >= 0 then slots += 1 end
    end
    if slots == 0 then return end
    local carry = 0
    for i = 0, #e.tiers - 1 do
        if e.tiers[i] < 0 then continue end
        carry += Guard.headStart(e.tiers[i])
        r.extra[i] = carry // slots
        carry %= slots
    end
end

local function weekly(count: number, veteran: boolean): number
    if count <= 0 or count >= 500000 then return count end
    return G.measure("growth", count, {
        of = if veteran then "veteran_guards" else "guard_growth", low = count + 1, high = 500000,
    })
end

local function fillBank(g: E.GuardView, r: E.GuardChange, kind: number)
    -- The day after a bank falls is the first day of its recovery.
    local days = if g.timer > 0 then g.timer else G.measure("duration", 0, {low = 1, high = 1000001})
    r.timer = days - 1
    if r.timer > 0 then
        r.action = "timer"
        return
    end

    r.action = "refill"
    local function post(slot: number, unit: number, count: number)
        r.guards[slot].unit = unit
        r.guards[slot].count = count
    end
    if kind == sites.utopia and not G.enabled("dragonmaster") then
        post(0, U.faerieDragon, 3)
        post(1, U.rustDragon, 2)
        post(2, U.crystalDragon, 2)
        post(3, U.azureDragon, 1)
        if g.dragons then
            post(4, U.diamondDragon, 3)
            post(5, U.darknessDragon, 3)
        end
        r.loot = 70000
        r.quality = 4
        r.artifacts = 7
    elseif kind == sites.crypt then
        post(0, U.skeletonWarrior, 20)
        post(1, U.zombie, 20)
        post(2, U.wight, 20)
        post(3, U.vampire, 10)
        post(4, U.vampireLord, 6)
        post(5, U.lich, 3)
        r.loot = 6000
        r.quality = 2
        r.artifacts = 2
        r.reverse = true
    end
    -- Other banks draw their new guards and treasure from the scenario.
end

local function trainBank(g: E.GuardView, r: E.GuardChange, week: number, veteran: boolean)
    local first, officer = -1, -1
    for i = 0, #g.army - 1 do
        local stack = g.army[i]
        if stack.count <= 0 or Guard.commander(stack.unit) then continue end
        if first < 0 then first = i end
        if officer < 0 and stack.faction >= 0 and stack.faction < #g.officers then
            officer = g.officers[stack.faction]
        end
    end

    -- A reopened site catches up once, including a Monday reopening.
    local start = if g.fresh then 1 else week
    for i = 0, #r.guards - 1 do
        local row = r.guards[i]
        if row.count == 0 and first >= 0 then
            if i == 6 then
                if officer >= 0 then
                    row.unit = officer
                    row.count = 1
                end
            else
                row.unit = g.army[first].unit
                row.count = 1 + g.army[first].count // 2
            end
        end
        if row.count > 0 and not Guard.commander(row.unit) then
            local count = row.count
            for _ = start, week do
                if count >= 500000 then break end
                count = weekly(count, veteran)
            end
            row.count = count
        end
        local funds = g.rewards[i]
        for w = start, week do
            if funds <= 0 or funds >= 2147483647 then break end
            funds = G.measure("reward", funds, {low = funds + (if w % 3 == 0 then 1 else 0)})
        end
        r.rewards[i] = funds
    end
    r.rewardUnit = g.rewardUnit
    r.troops = g.troops
    if g.rewardUnit >= 0 and g.troops > 0 then
        r.troops = math.min(127, g.troops + week // 3 - (start - 1) // 3)
    end
end

local daily = {sites.bank, sites.derelict, sites.utopia, sites.crypt, sites.wreck, sites.mine}
local mondayOnly = {sites.town, sites.event, sites.pandora}
local function day(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "day" or e.day <= 1 then return end
    local monday = e.weekday == 1
    if e.subject == "summary" then
        for _, kind in ipairs(daily) do Guard.selectSite(r, kind) end
        if monday then
            for _, kind in ipairs(mondayOnly) do Guard.selectSite(r, kind) end
        end
        return
    end
    if e.subject ~= "object" then return end

    local g, out = e.guard, r.guard
    if g.kind == "bank" and g.empty then
        fillBank(g, out, e.site.kind)
        return
    end
    if g.kind ~= "mine" and not monday and not g.fresh then return end
    if g.kind ~= "bank" and g.kind ~= "town" and g.kind ~= "mine" and g.kind ~= "event" then return end
    out.action = "replace"
    for i = 0, #out.guards - 1 do
        out.guards[i].unit = g.army[i].unit
        out.guards[i].count = g.army[i].count
    end
    local veteran = G.enabled("veteran_guards")
    if g.kind == "bank" then
        trainBank(g, out, e.week, veteran)
        return
    end

    local added = false
    for i = 0, #out.guards - 1 do
        local stack = out.guards[i]
        if g.kind == "mine" then
            stack.unit = if g.ghosts then U.ghost else U.troglodyte
            if stack.count < 500000 then
                local base = math.max(50, stack.count)
                local extra = math.max(1, base * G.roll(1, 3) // 100)
                stack.count = math.min(500000, base + extra + G.roll(1, 3))
            end
        elseif g.kind == "event" then
            if stack.count > 0 and not Guard.commander(stack.unit) then stack.count = weekly(stack.count, false) end
        elseif g.kind == "town" then
            local tier = if stack.count > 0 then g.army[i].level else math.min(e.week, i)
            if stack.count > 0 and not Guard.commander(stack.unit) then stack.count = weekly(stack.count, veteran) end
            if tier < 0 or tier >= #g.base or g.base[tier] < 0 then continue end
            if stack.count == 0 and not added and g.growth[tier] > 0 then
                stack.unit = g.base[tier]
                stack.count = math.max(1, g.growth[tier] * (if veteran then 4 else 3) // 2)
                added = true
            end
            if stack.count > 0 and stack.unit == g.base[tier] and g.upgraded[tier] >= 0 and G.roll(1, 10) == 1 then
                stack.unit = g.upgraded[tier]
            end
        end
    end
end

return table.freeze({growth = growth, initialBank = initialBank, bankBonus = bankBonus, day = day})
