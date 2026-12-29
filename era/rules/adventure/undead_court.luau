--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Hex = require("../api/hex")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").death_chamber

local gold, mithril = C.resource.gold, C.resource.mithril
local creature, picture, trait = C.creature, C.picture, C.trait
local largest = 2147483647
local deathRipple, aging, fireShield, counterstrike = C.spell.deathRipple, 75, C.spell.fireShield, C.spell.counterstrike

-- A court begins with a strength of 1 to 4 and grows every week. After its
-- defeat the chamber is empty for some days.
local origin = State.object("death_chamber.strength")
local grown = State.object("death_chamber.weeks")
local empty = State.object("death_chamber.empty")
-- A bit for each player who has been there since the court returned.
local known = State.object("death_chamber.known")

-- The strength of the court that a hero is about to fight or fights, 0 for
-- none, and the number of its king.
local trial = State.game("death_chamber.trial")
local king = State.battle("death_chamber.king")

local function chambers(): {W.Object}
    local list: {W.Object} = {}
    for _, one in ipairs(W.game:objects(C.object.pyramid)) do
        if one.variant == Site.subtypes.chamber then table.insert(list, one) end
    end
    return list
end

local function begin(_: E.MapPrepared, _: E.MapPreparedResult)
    for _, chamber in ipairs(chambers()) do origin:set(chamber, G.roll(1, 4)) end
end

local function dawn(_: E.DayStarted, _: E.DayStartedResult)
    local day = W.game.day
    if day <= 1 then return end
    for _, chamber in ipairs(chambers()) do
        local left = empty:get(chamber)
        if left > 0 then
            empty:set(chamber, left - 1)
            if left == 1 then known:set(chamber, 0) end
        elseif day % 7 == 1 then
            grown:set(chamber, math.min(grown:get(chamber), 95) + 1)
        end
    end
end

local function visit(hero: W.Hero, chamber: W.Object, owner: W.Player): boolean
    local ui = W.ui
    known:set(chamber, bit32.bor(known:get(chamber), bit32.lshift(1, owner.color)))
    if empty:get(chamber) > 0 then return Site.refuse(words.emptyChamber({days = empty:get(chamber)})) end
    if not owner.human then return false end
    local court = math.max(1, origin:get(chamber)) + grown:get(chamber)
    if not ui:ask(words.challenge({strength = court}), {picture.creature, creature.powerLich}) then return true end
    trial:set(court)
    local won = hero:fight(creature.powerLich, 1)
    trial:set(0)
    if not won then return true end

    local function pay(resource: number, amount: number): number
        local gain = math.min(amount, largest - math.max(0, owner:resource(resource)))
        owner:give(resource, gain)
        return gain
    end
    local treasure = pay(gold, G.measure("reward", 6000, {rank = court}))
    local spirit = if W.game:creature(creature.ghost) then creature.ghost else creature.wraith
    local count = 10 * (court + 1)
    local pictures = {gold, treasure, picture.creature, count * 65536 + spirit}
    if G.enabled("mithril") then
        table.insert(pictures, mithril)
        table.insert(pictures, pay(mithril, 2 + 2 * court))
    end
    grown:set(chamber, 0)
    empty:set(chamber, G.measure("duration", 0, {low = 1, high = 1000000}))
    ui:refresh()
    ui:message(words.victory(), pictures)
    if not hero.army:add(spirit, count) then hero:offerTroops(spirit, count) end
    return true
end

local walls = {
    {id = 65, hexes = {59, 127, 89, 97}},
    {id = 34, hexes = {3, 5, 7, 9, 11, 13, 173, 175, 177, 179, 181, 183}},
    {id = 62, hexes = {21, 24, 26, 27, 30, 157, 160, 162, 163, 166}},
    {id = 61, hexes = {75, 79, 109, 113}},
}

-- The chamber lies in an evil fog, without a picture of the land above.
local function descend(_: E.FieldChosen, r: E.FieldChosenResult)
    if trial:get() == 0 then return end
    r.ground = C.ground.evilFog
    r.picture = ""
end

local function furnish(e: E.FieldLaid, r: E.FieldLaidResult)
    if trial:get() == 0 then return end
    r.own = true
    r.tactics = false
    for _, wall in ipairs(walls) do
        for _, hex in ipairs(wall.hexes) do e.battle:obstruct(wall.id, hex) end
    end
end

-- A guard takes the nearest open hex if somebody stands on its own.
local function post(battle: W.Battle, unit: number, count: number, hex: number)
    if battle:summon(1, unit, count, hex) then return end
    for ring = 1, 5 do
        local open: {number} = {}
        for at = 0, 186 do
            if Hex.valid(at) and Hex.distance(hex, at) == ring and battle:free(at) then table.insert(open, at) end
        end
        while #open > 0 do
            if battle:summon(1, unit, count, table.remove(open, G.roll(1, #open)) or hex) then return end
        end
    end
end

local function assemble(e: E.BattleSetup, _: E.BattleSetupResult)
    local strength = trial:get()
    if strength == 0 then return end
    local battle = e.battle
    local lich = battle:stacks(1)[1]
    king:set(battle, lich.id)
    lich.health = G.measure("health", 400, {rank = strength, low = 1, high = 1000000})
    lich.speed = 50
    local bonus = G.measure("power", 0, {rank = strength, high = 1000})
    lich.attack += bonus
    lich.defense += bonus
    lich.maxDamage += bonus
    lich.minDamage += bonus
    lich:mark(trait.twoAttacks, true)
    if strength >= 3 then
        lich:mark(trait.flying, true)
        lich:mark(trait.noMeleePenalty, true)
    end
    if strength >= 4 then
        lich:mark(trait.manyHeads, true)
        lich:mark(trait.freeAttack, true)
    end
    if strength >= 6 then lich:mark(trait.fireImmune, true) end
    for _, hex in ipairs({41, 47, 143, 149}) do post(battle, creature.dreadKnight, strength + 1, hex) end
    for _, hex in ipairs({6, 8, 10, 176, 178, 180}) do post(battle, creature.wraith, 2 * strength + 1, hex) end
    post(battle, creature.lich, 10 * strength, 94)
end

-- The king while he stands.
local function ruler(battle: W.Battle): W.Stack?
    local stack = if trial:get() > 0 then battle:stack(king:get(battle)) else nil
    return if stack and stack.alive then stack else nil
end

local function reinforce(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle, strength = e.battle, trial:get()
    if not ruler(battle) then return end
    if battle.round == 1 then
        local count = strength + G.roll(1, 10)
        for _, hex in ipairs({60, 128, 90, 98}) do post(battle, creature.lich, count, hex) end
    elseif battle.round == 2 then
        local hero = battle:hero(0)
        local count = G.measure("growth", 2, {rank = strength, level = if hero then hero.level else 1,
            low = 1, high = 1000000})
        local spirit = if W.game:creature(creature.ghost) then creature.ghost else creature.wraith
        for _, hex in ipairs({4, 12, 174, 182}) do post(battle, spirit, count, hex) end
    end
end

local curses = {C.spell.misfortune, C.spell.disruptingRay, C.spell.weakness, C.spell.sorrow}
local function curse(e: E.Ordered, _: E.OrderedResult)
    local battle, actor, strength = e.battle, e.stack, trial:get()
    local lord = ruler(battle)
    if not lord or not actor or not actor.alive or e.order == "spell" then return end
    if actor.id == lord.id then
        for i = 0, math.min(3, strength) - 1 do
            local power = math.min(200, strength + math.max(0, strength - 3) + i % 2)
            lord:cast(deathRipple, lord.hex, math.min(3, power), power)
        end
        if battle.round < 2 then return end
        for _, victim in ipairs(battle:stacks(0)) do
            if victim.alive and victim:is(trait.living) then victim:affect(aging, 5, 3) end
        end
    elseif actor.side == 1 then
        local power = math.min(strength, 20)
        if actor:effect(fireShield) == 0 then lord:cast(fireShield, actor.hex, 1, power) end
        if actor:effect(counterstrike) == 0 then lord:cast(counterstrike, actor.hex, 1, power) end
    elseif e.order == "move" or e.order == "melee" or e.order == "shoot" or e.order == "defend" then
        lord:cast(curses[if strength > 4 then 1 + G.roll(0, 3) else strength], actor.hex, 1, math.min(strength, 20))
    end
end

local site = Site.define("death_chamber", {{
    subtype = Site.subtypes.chamber, name = words.name, hint = words.guarded, visit = visit,
    status = function(hero: W.Hero, chamber: W.Object): string
        local owner = hero.owner
        if not owner or not bit32.btest(known:get(chamber), bit32.lshift(1, owner.color)) then return words.guarded() end
        local days = empty:get(chamber)
        return if days > 0 then words.recovery({days = days}) else words.gathered()
    end,
}})
return table.freeze({
    look = site.look, weigh = site.weigh, visit = site.visit, begin = begin, dawn = dawn,
    descend = descend, furnish = furnish, assemble = assemble, reinforce = reinforce, curse = curse,
})
