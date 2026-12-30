--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local I = C.item
local W = require("../api/world")
local Draw = require("./world_draws")
local Artifacts = require("../heroes/artifact_kinds")
local game, O = W.game, C.object

local function rarities(_: E.Configuring, _r: E.ConfiguringResult)
    for _, id in ipairs({I.slavasRingOfPower, I.crimsonShieldOfRetribution}) do
        local artifact = W.game:artifact(id)
        if artifact then artifact.quality = C.quality.major end
    end
end

-- What is counted. The first five measure the spacing between drops. The last
-- three count rare items across the whole map, regardless of spacing.
type Tally = number
local tally = table.freeze({
    officers = 0, relics = 1, majors = 2, minors = 3, sets = 4, shields = 5, rings = 6, axes = 7,
})
local pools: {[Tally]: {C.Item}} = {
    [tally.officers] = {
        I.axeOfSmashing, I.mithrilMail, I.swordOfSharpness, I.helmOfImmortality, I.pendantOfSorcery,
        I.bootsOfHaste, I.bowOfSeeking, I.dragonEyeRing, I.hardenedShield,
    },
    [tally.relics] = {I.diplomatsSuit, I.miredInNeutrality, I.ironfistOfTheOgre, I.dragonheart, I.gateKey},
    [tally.majors] = {I.crimsonShieldOfRetribution, I.slavasRingOfPower},
    [tally.minors] = {I.warlordsBanner},
    [tally.sets] = {I.barbarianLordsAxeOfFerocity},
}
local limits: {[C.Item]: Tally} = {
    [I.crimsonShieldOfRetribution] = tally.shields, [I.slavasRingOfPower] = tally.rings,
    [I.barbarianLordsAxeOfFerocity] = tally.axes,
}

local function interval(counter: Tally): C.Amount
    return G.measure("limit", 0, {rank = counter + 1, low = 1, high = 32767})
end

type Counters = {[Tally]: C.Amount}
local function due(counters: Counters, counter: Tally): boolean
    counters[counter] = math.min(2147483647, counters[counter] + 1)
    return counters[counter] >= interval(counter)
end

local function draw(counters: Counters, counter: Tally, stock: {[C.Item]: boolean}): C.Item?
    local cap = G.measure("limit", 0)
    local valid: {C.Item} = {}
    for _, id in ipairs(pools[counter]) do
        local limit = limits[id]
        if stock[id] and (not limit or counters[limit] < cap) then table.insert(valid, id) end
    end
    if #valid == 0 then return nil end
    local id = valid[1 + G.roll(0, #valid - 1)]
    local limit = limits[id]
    if limit then counters[limit] += 1 end
    counters[counter] = 0
    return id
end

-- The replacement of one artifact, and whether it counts as a minor one
-- for the rest of the game.
local function choose(old: W.Artifact, counters: Counters, stock: {[C.Item]: boolean},
    officer: boolean): (C.Item?, boolean)
    local id, quality = old.id, old.quality
    if old.set >= 0 then
        if due(counters, tally.sets) and not G.enabled("no_ferocity") then
            return draw(counters, tally.sets, stock), false
        end
        return nil, false
    elseif quality == C.quality.relic then
        return if due(counters, tally.relics) then draw(counters, tally.relics, stock) else nil, false
    end
    local item: C.Item? = nil
    if quality == C.quality.major and due(counters, tally.majors) then item = draw(counters, tally.majors, stock) end
    if quality == C.quality.minor and due(counters, tally.minors) then item = draw(counters, tally.minors, stock) end
    if item or not officer or quality < C.quality.treasure or quality > C.quality.major
        or not due(counters, tally.officers) then
        return item, false
    end
    item = draw(counters, tally.officers, stock)
    return item, item ~= nil
end

-- The artifacts that a map of the game itself can have. Its last three are
-- unfinished, and WoG's own stand behind those.
local function replaceable(id: C.Item): boolean
    return not Artifacts.special(id) and id ~= I.armageddonsBlade and id < I.diplomatsSuit
end

-- From the last square of the map to the first. An artifact that a quest or
-- the victory condition asks for stays, and none is placed as a shortcut.
local function scatter(_: E.MapPrepared, _: E.MapPreparedResult)
    local found: {W.Object} = {}
    local copies: {[C.Item]: C.Amount} = {}
    for _, object in ipairs(game:objects(O.artifact)) do
        if object.kind == O.artifact then
            table.insert(found, object)
            copies[object.subtype] = (copies[object.subtype] or 0) + 1
        end
    end
    if #found == 0 then return end

    local commanders = G.provider("commanders") ~= nil and game:creature(C.creature.paladinA) ~= nil
    local officer = commanders or G.enabled("commander_gear")
    local counters: Counters = {}
    for i = tally.officers, tally.sets do counters[i] = G.roll(0, interval(i) - 1) end
    counters[tally.shields] = copies[I.crimsonShieldOfRetribution] or 0
    counters[tally.rings] = copies[I.slavasRingOfPower] or 0
    counters[tally.axes] = copies[I.barbarianLordsAxeOfFerocity] or 0
    local stock: {[C.Item]: boolean} = {}
    for counter = tally.officers, tally.sets do
        for _, id in ipairs(pools[counter]) do
            local item = game:artifact(id)
            stock[id] = item ~= nil and not item.goal and not item.disabled and not item.banned
                and (officer or id ~= I.slavasRingOfPower)
        end
    end

    for i = #found, 1, -1 do
        local object = found[i]
        local old = game:artifact(object.subtype)
        if not old or object.goal or object.custom or old.banned or not replaceable(old.id) then continue end
        -- A replacement that finds no room leaves the spacing as it was.
        local trial = table.clone(counters)
        local id, minor = choose(old, trial, stock, officer)
        if id then
            local item = game:artifact(id)
            if not object:replace(O.artifact, id) then continue end
            if minor and item then item.quality = C.quality.minor end
        end
        counters = trial
    end
end

-- One more Warlord's Banner for half of the banks when troops are trained,
-- and one for every Dragon Utopia.
local vaults = {O.creatureBank, O.derelictShip, O.dragonCity, O.sepulcher, O.shipwreck}
local function banners(_: E.MapPrepared, _: E.MapPreparedResult)
    local banner = game:artifact(I.warlordsBanner)
    if not G.enabled("army_experience") or G.enabled("no_banners")
        or not banner or banner.disabled or banner.banned then return end
    for _, kind in ipairs(vaults) do
        for _, vault in ipairs(game:objects(kind)) do
            if vault.kind ~= kind or vault.emptied then continue end
            local count = if Draw.succeeds("wild_relics") then 1 else 0
            if kind == O.dragonCity then count += 1 end
            for _ = 1, count do vault:addArtifact(I.warlordsBanner) end
        end
    end
end

return table.freeze({rarities = rarities, scatter = scatter, banners = banners})
