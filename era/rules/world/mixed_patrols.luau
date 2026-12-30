--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local U, F = C.creature, C.faction
local W = require("../api/world")
local Guard = require("./guard_helpers")
local game, monster = W.game, C.object.monster

-- A neutral's recruiting preference belongs to this encounter. It never
-- changes the creature's native terrain or alignment in a hero army.
local homes: {[C.Creature]: C.Faction} = {
    [U.halfling] = F.castle, [U.peasant] = F.castle, [U.rogue] = F.castle, [U.warZealot] = F.castle,
    [U.faerieDragon] = F.rampart, [U.sharpshooter] = F.rampart, [U.sylvanCentaur] = F.rampart,
    [U.goldGolem] = F.tower, [U.diamondGolem] = F.tower, [U.azureDragon] = F.tower,
    [U.enchanter] = F.tower, [U.arcticSharpshooter] = F.tower, [U.santaGremlin] = F.tower,
    [U.lavaSharpshooter] = F.inferno, [U.hellSteed] = F.inferno,
    [U.mummy] = F.necropolis, [U.ghost] = F.necropolis, [U.nightmare] = F.necropolis, [U.dracolich] = F.necropolis,
    [U.boar] = F.stronghold, [U.nomad] = F.stronghold, [U.troll] = F.stronghold, [U.werewolf] = F.stronghold,
    [U.rustDragon] = F.fortress, [U.gorynych] = F.fortress,
    [U.crystalDragon] = F.conflux, [U.fireMessenger] = F.conflux, [U.earthMessenger] = F.conflux,
    [U.airMessenger] = F.conflux, [U.waterMessenger] = F.conflux, [U.sorceress] = F.conflux,
}
local function home(id: C.Creature, faction: C.Faction): C.Faction
    if faction >= 0 and faction < F.count then return faction end
    if Combat.eighthLevel(id) then return Combat.eighthFaction(id) end
    return homes[id] or F.neutral
end

-- Factions whose creatures march together: Castle and Rampart, Tower and
-- Conflux, then Inferno, Necropolis and Dungeon, and last Stronghold and
-- Fortress.
type Alliance = number
local alliance = table.freeze({light = 0, magic = 1, darkness = 2, wilderness = 3})
local allies: {Alliance} = {alliance.light, alliance.light, alliance.magic, alliance.darkness, alliance.darkness,
    alliance.darkness, alliance.wilderness, alliance.wilderness, alliance.magic}
local function affinity(a: C.Faction, b: C.Faction): C.Amount
    if a == b then return 2 end
    if a >= 0 and b >= 0 and allies[a + 1] == allies[b + 1] then return 1 end
    return 0
end

-- What the draw needs to know of every creature that can march.
type Kind = {unit: C.Creature, tier: number, fight: number, town: C.Faction}
local function kinds(): ({Kind}, {[number]: Kind})
    local list: {Kind} = {}
    local known: {[number]: Kind} = {}
    for id = 0, U.dracolich do
        local unit = if Guard.soldier(id) then game:creature(id) else nil
        if unit and unit.tier >= 1 and unit.fightValue >= 1 then
            local kind = {unit = id, tier = unit.tier, fight = unit.fightValue, town = home(id, unit.faction)}
            table.insert(list, kind)
            known[id] = kind
        end
    end
    return list, known
end

type Candidate = {kind: Kind, tickets: number}
type Group = {kind: Kind, count: number}
local sizes = {2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 6, 6, 7, 7}
-- The places from the center outward.
local order = {4, 3, 5, 2, 6, 1, 7}

local function muster(band: W.Object, army: W.Army, lead: Kind, list: {Kind})
    local count = band.amount
    if count < 2 then return end
    local budget = count * lead.fight
    local pool: {Candidate} = {}
    local tickets = 0
    for _, kind in ipairs(list) do
        if kind == lead or kind.fight > budget // 2 or math.abs(kind.tier - lead.tier) > 1 then continue end
        local weight = affinity(lead.town, kind.town)
        if weight > 0 then
            tickets += weight
            table.insert(pool, {kind = kind, tickets = weight})
        end
    end
    if tickets == 0 then return end

    local target = sizes[1 + G.roll(0, #sizes - 1)]
    local variety = G.measure("limit", 7, {low = 2, high = 7})
    local species = math.min(target, #pool + 1, G.roll(2, variety))
    local groups: {Group} = {{kind = lead, count = 0}}
    local remaining = budget
    -- Reserve at least a third for the creature visible on the map.
    local reserve = (budget + 2) // 3
    for k = 1, species - 1 do
        local draw = G.roll(1, tickets)
        for pos, entry in ipairs(pool) do
            draw -= entry.tickets
            if draw > 0 then continue end
            local fight = entry.kind.fight
            local share = (remaining - reserve) // (species - k)
            local part = math.min(40000, share // fight)
            if part > 0 then
                table.insert(groups, {kind = entry.kind, count = part})
                remaining -= part * fight
            end
            tickets -= entry.tickets
            table.remove(pool, pos)
            break
        end
    end
    if #groups == 1 then return end

    groups[1].count = remaining // lead.fight
    remaining %= lead.fight
    for i = 2, #groups do
        if remaining == 0 then break end
        local group = groups[i]
        local added = math.min(40000 - group.count, remaining // group.kind.fight)
        group.count += added
        remaining -= added * group.kind.fight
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
        table.insert(groups, {kind = largest.kind, count = split})
    end
    -- The band stood in the first place alone. Clear that one last.
    for i, group in ipairs(groups) do army:set(order[i], group.kind.unit, group.count) end
    if #groups < 6 then army:set(1, lead.unit, 0) end
end

-- Later than the promotions of the first day. The formation stays.
local function patrols(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or game.day ~= 1 then return end
    local list, known = kinds()
    for _, band in ipairs(game:objects(monster)) do
        local lead, army = known[band.subtype], band.guards
        if band.kind == monster and lead and army and #army.troops == 1
            and not band.custom and band.grows and band.mood > C.mood.joins then muster(band, army, lead, list) end
    end
end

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

local function name(unit: W.Creature, count: number): string
    return if count == 1 then unit.name else unit.plural
end

-- A text replaces the game's own line, or its window after a right click.
local function scout(e: E.Looking, r: E.LookingResult)
    local band, hero = e.object, e.hero
    if not band or band.kind ~= monster then return end
    local unit, army, count = game:creature(band.subtype), band.guards, band.amount
    if not unit or not army or count == 0 then return end
    local troops = army.troops
    local formed = #troops > 1
    local reports = G.enabled("scouting_reports")
    local identified, scouting: C.Mastery = false, 0
    if hero and hero.z == band.z then
        identified = hero:identifies(band)
        if reports and hero:sees(band) then scouting = hero:skill(C.skill.scouting) end
    end
    -- For ordinary bands, the game's own Visions report takes precedence.
    if not formed and (scouting == 0 or identified) then return end

    if formed and army:count(unit.id) == 0 then unit = game:creature(troops[1].creature) or unit end
    local mixed = false
    for _, troop in ipairs(troops) do
        if troop.creature ~= unit.id then mixed = true end
    end
    local exact = identified or scouting >= C.mastery.advanced
    if not e.popup or not formed or not reports or (not identified and scouting < C.mastery.expert) then
        local size = quantity(count, exact)
        local force = if mixed then S.led({unit = unit.plural}) else unit.plural
        r.text = if e.label then "{" .. size .. "}\n" .. force else size .. " " .. force
        return
    end
    local report = "{" .. unit.plural .. "}"
    for _, troop in ipairs(troops) do
        local kind = game:creature(troop.creature)
        if kind then report ..= "\n" .. quantity(troop.count, exact) .. " " .. name(kind, troop.count) end
    end
    r.text = report
end

return table.freeze({patrols = patrols, scout = scout})
