--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local U = C.creature
local Guard = require("./guard_helpers")
local Draw = require("./world_draws")

-- A neutral's recruiting preference belongs to this encounter. It never
-- changes the creature's native terrain or alignment in a hero army.
local homes: {[number]: number} = {
    [U.halfling] = 0, [U.peasant] = 0, [U.rogue] = 0, [U.warZealot] = 0,
    [U.faerieDragon] = 1, [U.sharpshooter] = 1, [U.sylvanCentaur] = 1,
    [U.goldGolem] = 2, [U.diamondGolem] = 2, [U.azureDragon] = 2,
    [U.enchanter] = 2, [U.arcticSharpshooter] = 2, [U.santaGremlin] = 2,
    [U.lavaSharpshooter] = 3, [U.hellSteed] = 3,
    [U.mummy] = 4, [U.ghost] = 4, [U.nightmare] = 4, [U.dracolich] = 4,
    [U.boar] = 6, [U.nomad] = 6, [U.troll] = 6, [U.werewolf] = 6,
    [U.rustDragon] = 7, [U.gorynych] = 7,
    [U.crystalDragon] = 8, [U.fireMessenger] = 8, [U.earthMessenger] = 8,
    [U.airMessenger] = 8, [U.waterMessenger] = 8, [U.sorceress] = 8,
}
local function home(id: number, faction: number): number
    if faction >= 0 and faction < 9 then return faction end
    if id >= U.supremeArchangel and id <= U.sacredPhoenix then return id - U.supremeArchangel end
    return homes[id] or -1
end

local allies = {0, 0, 1, 2, 2, 2, 3, 3, 1}
local function affinity(a: number, b: number): number
    if a == b then return 2 end
    if a >= 0 and b >= 0 and allies[a + 1] == allies[b + 1] then return 1 end
    return 0
end

type Candidate = {unit: number, tickets: number}
type Group = {unit: number, count: number}
local sizes = {2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 6, 6, 7, 7}
local order = {3, 2, 4, 1, 5, 0, 6}

local function muster(e: E.MixSeed, r: E.MixSeedResult)
    if not Guard.soldier(e.unit) or e.count < 2 or e.fight[e.unit] < 1 or e.tier[e.unit] < 0 then return end
    local budget = e.count * e.fight[e.unit]
    local town = home(e.unit, e.faction[e.unit])
    local pool: {Candidate} = {}
    local tickets = 0
    for id = 0, U.dracolich do
        if id == e.unit or not Guard.soldier(id) or e.tier[id] < 0 or e.fight[id] < 1
            or e.fight[id] > budget // 2 or math.abs(e.tier[id] - e.tier[e.unit]) > 1 then continue end
        local weight = affinity(town, home(id, e.faction[id]))
        if weight > 0 then
            tickets += weight
            table.insert(pool, {unit = id, tickets = weight})
        end
    end
    if tickets == 0 then return end

    local target = sizes[1 + G.roll(0, #sizes - 1)]
    local variety = G.measure("limit", 7, {low = 2, high = 7})
    local kinds = math.min(target, #pool + 1, G.roll(2, variety))
    local groups: {Group} = {{unit = e.unit, count = 0}}
    local remaining = budget
    -- Reserve at least a third for the creature visible on the map.
    local reserve = (budget + 2) // 3
    for k = 1, kinds - 1 do
        local draw = G.roll(1, tickets)
        for pos, entry in ipairs(pool) do
            draw -= entry.tickets
            if draw > 0 then continue end
            local share = (remaining - reserve) // (kinds - k)
            local count = math.min(40000, share // e.fight[entry.unit])
            if count > 0 then
                table.insert(groups, {unit = entry.unit, count = count})
                remaining -= count * e.fight[entry.unit]
            end
            tickets -= entry.tickets
            table.remove(pool, pos)
            break
        end
    end
    if #groups == 1 then return end

    groups[1].count = remaining // e.fight[e.unit]
    remaining %= e.fight[e.unit]
    for i = 2, #groups do
        if remaining == 0 then break end
        local group = groups[i]
        local added = math.min(40000 - group.count, remaining // e.fight[group.unit])
        group.count += added
        remaining -= added * e.fight[group.unit]
    end

    -- Split the first largest group. The original kind keeps the center
    -- slot and every other occupied slot receives at least one creature.
    while #groups < target do
        local largest = groups[1]
        for i = 2, #groups do
            if groups[i].count > largest.count then largest = groups[i] end
        end
        if largest.count < 2 then break end
        local split = largest.count // 2
        largest.count -= split
        table.insert(groups, {unit = largest.unit, count = split})
    end
    r.known = true
    local total = r.count
    for i, group in ipairs(groups) do
        local slot = r.slots[order[i]]
        slot.unit = group.unit
        slot.weight = group.count
        total += group.count
    end
    r.count = math.min(2147483647, total)
end

local reports = {"scouting_reports", "mixed_neutrals", "neutral_growth"}
local S = T.scouting_reports
local thresholds = {5, 10, 20, 50, 100, 250, 500, 1000, 4000, 10000, 20000}
local estimates = {
    S.few, S.several, S.pack, S.lots, S.horde, S.throng, S.swarm,
    S.zounds, S.legion, S.fourThousand, S.tenThousand,
}
local function quantity(count: number, exact: boolean): string
    if exact then return tostring(count) end
    for i, limit in ipairs(thresholds) do
        if count < limit then return estimates[i]() end
    end
    return S.twentyThousand()
end

local function scout(e: E.MixView, r: E.MixViewResult)
    if not Draw.owns(reports) or r.hide or e.count == 0 then return end
    local reportsEnabled = G.enabled("scouting_reports")
    local scouting = if reportsEnabled then e.scouting else 0
    -- For ordinary bands, the game's own Visions report takes precedence.
    if not e.saved and (scouting == 0 or e.identified) then return end
    r.exact = e.identified or scouting >= 2
    r.single = e.hint or not e.saved or not reportsEnabled or (not e.identified and scouting < 3)
    if r.single then
        local count = quantity(e.count, r.exact)
        local band = if e.rules.enabled then S.led({unit = e.name}) else e.name
        r.text = if e.map then "{" .. count .. "}\n" .. band else count .. " " .. band
        return
    end
    local report = "{" .. e.name .. "}"
    for i = 0, #e.counts - 1 do
        if e.counts[i] > 0 then report ..= "\n" .. quantity(e.counts[i], r.exact) .. " " .. e.names[i] end
    end
    r.text = report
end

return table.freeze({muster = muster, scout = scout})
