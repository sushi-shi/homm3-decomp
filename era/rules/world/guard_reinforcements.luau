--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local State = require("../api/state")
local W = require("../api/world")
local Guard = require("./guard_helpers")
local Banks = require("./bank_encounters")
local O, U = C.object, C.creature
local game = W.game

local gold = C.resource.gold
local vaults = {O.creatureBank, O.derelictShip, O.dragonCity, O.sepulcher, O.shipwreck}

-- The strongest creatures of tier seven count as a tier of their own.
local function rank(unit: W.Creature): C.Amount
    local blood = game:creature(U.bloodDragon)
    local tier = unit.tier - 1
    return if tier == 6 and unit.fightValue >= (if blood then blood.fightValue else 10000) then 7 else tier
end

-- Every stack brings its reinforcements, shared evenly among all of them.
local function reinforce(army: W.Army?)
    local troops: {W.Troop} = {}
    for _, troop in ipairs(if army then army.troops else {}) do
        if not Guard.commander(troop.creature) then table.insert(troops, troop) end
    end
    local carry = 0
    for _, troop in ipairs(troops) do
        local unit = game:creature(troop.creature)
        if unit then carry += Guard.headStart(rank(unit)) end
        troop.count = math.min(2147483647, troop.count + carry // #troops)
        carry %= #troops
    end
end

local function opening(_: E.DayStarted, _: E.DayStartedResult)
    if game.day ~= 1 then return end
    for _, kind in ipairs(vaults) do
        for _, vault in ipairs(game:objects(kind)) do
            if vault.kind == kind and vault.ambush and not vault.emptied then reinforce(vault.guards) end
        end
    end
end

local function weekly(count: number, veteran: boolean): number
    if count <= 0 or count >= 500000 then return count end
    return G.measure("growth", count, {
        of = if veteran then "veteran_guards" else "guard_growth", low = count + 1, high = 500000,
    })
end

local function furnish(vault: W.Object, posts: {{number}}, loot: C.Amount, quality: C.Quality, items: C.Amount,
    reverse: boolean)
    local army = vault.guards
    if not army then return end
    for slot = 1, 7 do
        local post = posts[slot]
        army:set(slot, if post then post[1] else U.pikeman, if post then post[2] else 0)
    end
    vault:clearPrize()
    vault:setPrize(gold, loot)
    local drawn: {number} = {}
    for _ = 1, items do
        local id = game:drawArtifact(quality)
        if id then table.insert(drawn, if reverse then 1 else #drawn + 1, id) end
    end
    for _, id in ipairs(drawn) do vault:addArtifact(id) end
end

-- The day after a bank falls is the first day of its recovery.
local recovery = State.object("guard_growth.recovery")
local function reopen(vault: W.Object): boolean
    local waiting = recovery:get(vault)
    local days = if waiting > 0 then waiting else G.measure("duration", 0, {low = 1, high = 1000001})
    recovery:set(vault, days - 1)
    if days > 1 then return false end

    if vault.site == O.dragonCity and not G.enabled("dragonmaster") then
        local posts = {{U.faerieDragon, 3}, {U.rustDragon, 2}, {U.crystalDragon, 2}, {U.azureDragon, 1}}
        if game:creature(U.dracolich) then
            table.insert(posts, {U.diamondDragon, 3})
            table.insert(posts, {U.darknessDragon, 3})
        end
        furnish(vault, posts, 70000, C.quality.relic, 7, false)
    elseif vault.site == O.sepulcher then
        furnish(vault, {
            {U.skeletonWarrior, 20}, {U.zombieLord, 20}, {U.wight, 20}, {U.vampire, 10}, {U.nosferatu, 6}, {U.lich, 3},
        }, 6000, C.quality.minor, 2, true)
    else
        -- Other banks draw their new guards and treasure from the scenario.
        vault:restock()
        if G.enabled("dragonmaster") then Banks.court(vault) end
    end
    reinforce(vault.guards)
    vault.emptied = false
    return true
end

-- Weeks are counted from the start of the game. A bank that has just been
-- reopened catches up with all of them at once.
--
--     week 1   10 | 10 | 10 | 10 |  - |  - | -
--     week 2   11 | 11 | 11 | 11 |  6 |  6 | Commander      half of the first and one more
--     week 3   12 | 12 | 12 | 12 |  7 |  7 | Commander
local function train(vault: W.Object, first: number, week: number, veteran: boolean)
    local army = vault.guards
    if not army then return end
    local units: {[number]: C.Creature}, counts: {[number]: C.Amount} = {}, {}
    local officer: C.Creature? = nil
    for _, troop in ipairs(army.troops) do
        units[troop.slot], counts[troop.slot] = troop.creature, troop.count
        if Guard.commander(troop.creature) then continue end
        local unit = game:creature(troop.creature)
        if not officer and unit and unit.faction >= 0 then officer = Combat.commanderOf(unit.faction, C.side.defender) end
    end
    local function trains(slot: number): boolean
        return (counts[slot] or 0) > 0 and not Guard.commander(units[slot])
    end
    for _ = first, week do
        for slot = 1, 7 do
            if trains(slot) then
                counts[slot] = weekly(counts[slot], veteran)
            elseif (counts[slot] or 0) == 0 then
                -- An empty place is filled now and grows from the next week on.
                local model = 1
                while model <= 7 and not trains(model) do model += 1 end
                if model > 7 then break end
                if slot < 7 then
                    units[slot], counts[slot] = units[model], 1 + counts[model] // 2
                elseif officer and G.provider("commanders") and game:creature(officer) then
                    units[slot], counts[slot] = officer, 1
                end
            end
        end
    end
    for slot = 1, 7 do
        if (counts[slot] or 0) > 0 then army:set(slot, units[slot], counts[slot]) end
    end
    for id = C.resource.wood, C.resource.gold do
        local funds = vault:prize(id)
        if funds <= 0 then continue end
        for w = first, week do
            if funds >= 2147483647 then break end
            funds = G.measure("reward", funds, {low = funds + (if w % 3 == 0 then 1 else 0)})
        end
        vault:setPrize(id, funds)
    end
    if vault.prizeCreature >= 0 and vault.prizeCount > 0 then
        vault.prizeCount = math.min(127, vault.prizeCount + week // 3 - (first - 1) // 3)
    end
end

-- The squatters of an abandoned mine multiply every day.
local function haunt(army: W.Army)
    local unit = if game:creature(U.ghost) then U.ghost else U.troglodyte
    local counts: {[number]: number} = {}
    for _, troop in ipairs(army.troops) do counts[troop.slot] = troop.count end
    for slot = 1, 7 do
        local count = counts[slot] or 0
        if count < 500000 then
            local base = math.max(50, count)
            local extra = math.max(1, base * G.roll(1, 3) // 100)
            count = math.min(500000, base + extra + G.roll(1, 3))
        end
        army:set(slot, unit, count)
    end
end

-- A town without an owner recruits from its own dwellings.
local function muster(town: W.Town, week: number, veteran: boolean)
    local leader = town.garrison
    if town.owner or leader and leader.owner then return end
    local army = if leader then leader.army else town.army
    if not army then return end
    local units: {[number]: C.Creature}, counts: {[number]: C.Amount} = {}, {}
    for _, troop in ipairs(army.troops) do units[troop.slot], counts[troop.slot] = troop.creature, troop.count end
    local added = false
    for slot = 1, 7 do
        local id: C.Creature = units[slot] or U.none
        local count: number = counts[slot] or 0
        local unit = if count > 0 then game:creature(id) else nil
        local tier = if unit then unit.tier else math.min(week + 1, slot)
        if count > 0 and not Guard.commander(id) then count = weekly(count, veteran) end
        local basic = if tier >= 1 and tier <= 7 then game.rules:bred(town.faction, tier - 1) else nil
        if basic then
            if count == 0 and not added and basic.growth > 0 then
                id = basic.id
                count = math.max(1, basic.growth * (if veteran then 4 else 3) // 2)
                added = true
            end
            local better = game.rules:bred(town.faction, tier + 6)
            if count > 0 and id == basic.id and better and G.roll(1, 10) == 1 then id = better.id end
        end
        if count > 0 then army:set(slot, id, count) end
    end
end

local function day(_: E.DayStarted, _: E.DayStartedResult)
    if game.day <= 1 then return end
    local monday = game.weekday == C.weekday.monday
    local week = (game.month - 1) * 4 + game.week
    local veteran = G.enabled("veteran_guards")
    for _, kind in ipairs(vaults) do
        for _, vault in ipairs(game:objects(kind)) do
            -- The Black Tower is the lair of one dragon. It neither grows nor reopens.
            if not vault.ambush then continue end
            if vault.emptied then
                if reopen(vault) then train(vault, 1, week, veteran) end
            elseif monday then
                train(vault, week, week, veteran)
            end
        end
    end
    for _, mine in ipairs(game:objects(O.mine)) do
        local army = mine.guards
        if mine.subtype == C.mine.abandoned and army and not mine.owner then haunt(army) end
    end
    if not monday then return end
    for _, object in ipairs(game:objects(O.town)) do
        if object.town then muster(object.town, week, veteran) end
    end
    for _, kind in ipairs({O.event, O.blackBox}) do
        for _, object in ipairs(game:objects(kind)) do
            local army = object.guards
            for _, troop in ipairs(if army then army.troops else {}) do
                if not Guard.commander(troop.creature) then troop.count = weekly(troop.count, false) end
            end
        end
    end
end

return table.freeze({opening = opening, day = day})
