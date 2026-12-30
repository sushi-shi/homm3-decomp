--!strict
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local C = require("../api/catalog")
local State = require("../api/state")
local Goods = require("./mission_goods")

-- Marks a color that a raid brought into the game. The raiders of later
-- weeks take another vacant color and fight on the same side.
local raider = State.player("hidden_enemies.raider")

-- The last clear square of the rows below the gate, read from left to right.
--         . . T . .
--         + + + + +
--         + + + + +
--         + + + + +
local function landing(town: W.Town): W.Square?
    local found: W.Square? = nil
    for y = town.y + 1, town.y + 3 do
        for x = town.x - 2, town.x + 2 do
            local square = W.game:square(x, y, town.z)
            if square and square.clear then found = square end
        end
    end
    return found
end

-- A town without a fort and a town of a person or of nobody are in danger.
local function threatened(town: W.Town): boolean
    local owner = town.owner
    local scaled = not owner or owner.human
    local chance = G.measure("chance", if scaled then 500 else 1000, {
        rank = if scaled then W.game.difficulty else 0,
        level = if town.fort > C.fort.none then C.flag.yes else C.flag.no,
    })
    return G.roll(0, 99) < chance // 100
end

type Band = {read creature: C.Creature, read count: number}

-- Up to as many weeks of growth as have passed, from the lowest dwellings of
-- the hero's faction. One dwelling more joins every week.
local function muster(hero: W.Hero, weeks: number): {Band}?
    local faction = hero.profession // 2
    local plain: {W.Creature}, elite: {W.Creature} = {}, {}
    for level = 1, 7 do
        local first, second = W.game.rules:bred(faction, level - 1),
            W.game.rules:bred(faction, level + C.townDwelling.tier7)
        if not first or not second then return nil end
        plain[level], elite[level] = first, second
    end
    local bands: {Band}, total = {}, 0
    for level = 1, math.min(6, weeks) + 1 do
        local creature = if G.roll(0, 1) == 1 then elite[level] else plain[level]
        local limit = G.measure("growth", math.max(0, creature.growth), {rank = weeks, high = 1000000})
        local count = G.roll(0, limit)
        bands[level] = {creature = creature.id, count = count}
        total += count
    end
    if total == 0 then bands[1] = {creature = bands[1].creature, count = 1} end
    return bands
end

local percent = {100, 125, 150, 200}

-- The spells and the artifact are drawn before the experience.
local function equip(hero: W.Hero, day: number)
    local game = W.game
    local spells: {number}, gifts: {number} = {}, {}
    for id = C.spell.firstCombatSpell, C.spell.lastCombatSpell do
        local spell = game:spell(id)
        if spell and not spell.banned and spell.level <= 3 then table.insert(spells, id) end
    end
    local learned: {number} = {}
    for _ = 1, if #spells > 0 then 4 else 0 do table.insert(learned, spells[G.roll(1, #spells)]) end
    for id = C.item.centaursAxe, C.item.headOfLegion do
        local item = game:artifact(id)
        if item and not item.disabled and not item.banned
            and (item.quality == C.quality.treasure or item.quality == C.quality.minor) then
            table.insert(gifts, id)
        end
    end
    local gift = if #gifts > 0 then gifts[G.roll(1, #gifts)] else C.item.none

    hero:addExperience(G.measure("reward", 0, {rank = day, high = 1000000}))
    hero.book = true
    for _, id in ipairs(learned) do hero:teach(id) end
    if gift >= C.item.first then hero:equip(gift) end
    hero.mana = hero:primary(C.primary.knowledge)
        * percent[math.min(C.mastery.expert, hero:skill(C.skill.intelligence)) + 1] // 10
end

-- The color of the raiders. It enters the game with the first of them.
local function banner(): W.Player?
    local color = W.game.vacancy
    if not color then return nil end
    local ally: W.Player? = nil
    for _, player in ipairs(W.game.players) do
        if raider:on(player) then ally = player end
    end
    if not color:enter(127, ally) then return nil end
    raider:mark(color, true)
    Goods.endow(color, 30, 10, 30000)
    return color
end

local function invade(e: E.TurnStarted, _: E.TurnStartedResult)
    local game = W.game
    if not e.first or game.weekday ~= C.weekday.monday or game.day <= 28 or not game.vacancy then return end
    local pool: {W.Hero} = {}
    for _, hero in ipairs(game.heroes) do
        if hero.idle then table.insert(pool, hero) end
    end
    local weeks = math.min(1000000, (game.day - 1) // 7 + 1)
    local color: W.Player? = nil
    for _, town in ipairs(game.towns) do
        if #pool == 0 or (color and #color.heroes >= game.maxHeroes) then return end
        local square = landing(town)
        if not square or not threatened(town) then continue end
        local pick = G.roll(1, #pool)
        local hero = pool[pick]
        local bands = muster(hero, weeks)
        if not bands then continue end
        color = color or banner()
        if not color or not hero:enlist(color, square) then continue end
        table.remove(pool, pick)
        for slot, band in ipairs(bands) do hero.army:set(slot, band.creature, band.count) end
        equip(hero, game.day)
        hero:rest()
    end
end

-- The next to play this color need not be a raider.
local function lost(e: E.PlayerLost, _: E.PlayerLostResult)
    if e.player then raider:mark(e.player, false) end
end

return table.freeze({invade = invade, lost = lost})
