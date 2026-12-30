--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local U, O = C.creature, C.object
local Draw = require("./world_draws")
local game, ui = W.game, W.ui

-- A band replaces another with a fresh temper. It can flee and grow but
-- never joins anybody.
local function replace(band: W.Object, count: C.Amount, level: C.Amount, unit: C.Creature, promotion: Draw.Promotion)
    local size = if promotion == Draw.promotion.none then math.min(4095, count) else G.measure("power", count, {
        of = if unit == U.ghost then "wild_ghosts" else "wild_monsters",
        rank = promotion, level = level, low = 1, high = 4095, creature = unit, quantity = count,
    })
    if size > 0 and band:replace(O.monster, unit) then
        band.amount = size
        band.mood = C.mood.fights
    end
end

local recruits: {[number]: {C.Creature}} = {
    [3] = {U.santaGremlin, U.sylvanCentaur},
    [4] = {U.fireMessenger, U.earthMessenger, U.airMessenger, U.waterMessenger},
    [5] = {U.warZealot, U.arcticSharpshooter, U.lavaSharpshooter, U.werewolf},
    [6] = {U.nightmare, U.gorynych, U.hellSteed, U.sorceress},
}

local function draw(band: W.Object, unit: C.Creature, level: C.Amount, count: C.Amount)
    local monsters = G.enabled("wild_monsters")
    local ghosts = level == 3 and G.enabled("wild_ghosts")
    if not monsters and not ghosts then return end

    local ticket = G.roll(0, 9999)
    local remaining = if monsters then G.measure("chance", 0, {of = "wild_monsters"}) else 0
    if ticket < remaining then
        local elite = Draw.elite(unit)
        if elite then
            if unit == U.ghostDragon and Draw.succeeds("wild_monsters", 0, 7, U.dracolich) then
                replace(band, count, level, U.dracolich, Draw.promotion.quarter)
            else
                replace(band, count, level, elite, Draw.promotion.half)
            end
            return
        elseif unit == U.faerieDragon then
            replace(band, count, level, U.crystalDragon, Draw.promotion.none)
            return
        elseif unit == U.rustDragon then
            replace(band, count, level, U.azureDragon, Draw.promotion.half)
            return
        end
    end

    -- Ghosts spend the same ticket as the tier-three recruits. Their own
    -- share stays available if a map lowers the ordinary monster ceiling.
    local weight = if game.size < 80 then 2 else 1
    local choices = recruits[level]
    if choices and remaining > 0 and (ghosts or ticket < remaining) then
        for _, candidate in ipairs(choices) do
            local chance = G.measure("chance", 0, {
                of = "wild_monsters", level = level, creature = candidate, quantity = 1,
            })
            local share = math.min(remaining, weight * chance)
            if ticket < share then
                local promotion: Draw.Promotion =
                    if candidate == U.sylvanCentaur or candidate == U.gorynych then Draw.promotion.half
                    else Draw.promotion.none
                replace(band, count, level, candidate, promotion)
                return
            end
            ticket -= share
            remaining -= share
        end
    end
    if ghosts and ticket < weight * G.measure("chance", 0, {of = "wild_ghosts"}) then
        replace(band, count, level, U.ghost, Draw.promotion.half)
    end
end

-- From the last square of the map to the first. A band that a quest asks
-- for, or that has a message, a treasure or an order to stay, is left alone.
local function stacks(_: E.MapPrepared, _: E.MapPreparedResult)
    local bands = game:objects(O.monster)
    for i = #bands, 1, -1 do
        local band = bands[i]
        if band.kind ~= O.monster or band.steadfast or band.goal or band.custom or band.artifact >= 0
            or not band.grows then continue end
        local unit, mood, count = game:creature(band.subtype), band.mood, band.amount
        if not unit or not Combat.original(unit.id) or mood == C.mood.joins or mood == C.mood.fights
            or count <= 0 then continue end
        draw(band, unit.id, unit.tier, count)
    end
end

-- Four offset patches on the surface. The two large grounds need one. They
-- run under trees and buildings, only the corner of each patch must be open.
--     . B . D
--     A . C .
local fields = {
    O.cloverField2, O.cursedGround, O.evilFog, O.fieryFields, O.holyGround,
    O.lucidPools, O.magicClouds, O.magicPlains, O.rocklands,
}
local function grounds(_: E.MapPrepared, _: E.MapPreparedResult)
    local width = game.size
    for _ = 1, math.min(256, width // 9) do
        local x = G.roll(0, math.min(255, width - 4))
        local y = G.roll(1, math.min(255, width - 1))
        local field = fields[1 + G.roll(0, #fields - 1)]
        local base = game:square(x, y, C.layer.surface)
        if not base then continue end
        local water = base.water
        local single = not water and (field == O.cursedGround or field == O.magicPlains)
        for j = 0, if single then 0 else 3 do
            local square = game:square(x + j, y - j % 2, C.layer.surface)
            if square and square.water == water then
                square:lay(if water then O.favorableWinds else field, 0)
            end
        end
    end
end

-- What a scroll becomes: a pile of gold, or a chest with a purse of three
-- sizes or with an artifact.
type Prize = number
local prize = table.freeze({none = 0, pile = 1, smallPurse = 2, fairPurse = 3, largePurse = 4, artifactChest = 5})

local function scrolls(_: E.MapPrepared, _: E.MapPreparedResult)
    for _, scroll in ipairs(game:objects(O.spellScroll)) do
        local spell = if scroll.kind == O.spellScroll and not scroll.custom then game:spell(scroll.spell) else nil
        if not spell then continue end
        local level = spell.level
        if level < 1 or level > G.measure("limit", 0, {high = 5}) then continue end
        local rank: Prize = Draw.prizeRank(5)
        if rank == prize.pile then
            local base = G.roll(0, 5) * 100
            local gold = G.measure("reward", base, {rank = rank, level = level, low = 100, high = 1000000})
            if scroll:replace(O.resource, C.resource.gold) then scroll.amount = math.min(4095, gold // 100) * 100 end
        elseif rank > prize.pile then
            local gold = G.measure("reward", 0, {rank = rank, level = level, low = 500, high = 7500}) // 500
            if not scroll:replace(O.treasureChest, C.chest.ordinary) then continue end
            -- The purse remains when the map bans every such artifact.
            local artifact = if rank == prize.artifactChest then game:drawArtifact(C.quality.treasure) else nil
            if artifact then scroll.artifact = artifact else scroll.amount = gold * 500 end
        end
    end
end

-- Once the guards of a Lost Bottle are gone, it blocks the way of ships
-- until a hero picks it up.
local function bottle(e: E.Visited, _: E.VisitedResult)
    local object = e.object
    if not e.human or not object or object.kind ~= O.creatureBank or object.subtype ~= C.bank.lostBottle
        or not object.emptied or not ui:ask(T.wild_banks.emptyBottle()) then return end
    ui:message(T.wild_banks.note({message = game:gossip()}))
    ui:sound("pickup0" .. G.roll(1, 6) .. ".82m")
    object:remove()
end

return table.freeze({stacks = stacks, grounds = grounds, scrolls = scrolls, bottle = bottle})
