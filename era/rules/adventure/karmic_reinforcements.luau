--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local unit, game = C.creature, W.game

-- How many bands a hero has met since the last defeat. What the die said
-- for the fight ahead, 0 for no reinforcements, and the seed of their roster.
local karma, die, roster = State.hero("karmic_battles.met"),
    State.hero("karmic_battles.die") :: State.Saved<W.Hero, C.Saved>, State.hero("karmic_battles.seed")

local function wandering(object: W.Object?): boolean
    return object ~= nil and object.kind == C.object.monster
end

local function prepare(e: E.HeroFights, _: E.HeroFightsResult)
    local hero = e.hero
    die:set(hero, C.saved.none)
    if not wandering(e.object) or e.enemy then return end
    -- Before a fight with a wandering band the game seeds its random numbers
    -- from the band's square alone, and this is the first draw after that.
    -- So a square always gives the same die, also on another day or to
    -- another hero. The script of the mod reads as if it wanted a fresh draw
    -- for every battle. Decided 2026-12-30: it stays as the game seeds it.
    -- For a fresh draw, mix the day and the hero into the die here.
    local roll: C.Amount = G.roll(0, 9)
    die:set(hero, roll)
    karma:set(hero, math.min(2147483647, math.max(1, karma:get(hero)) + (if roll == C.saved.none then 0 else 1)))
    if roll > C.saved.none and e.player and e.player.human then roster:set(hero, G.roll(1, 1000000000)) end
end

-- Replay the encounter's minstd_rand stream from the saved seed. Use
-- equally sized buckets and redraw the short tail, even for one option.
local function draws(seed: number): (number) -> number
    local state = math.max(1, seed % 2147483647)
    return function(count: number): number
        local width = 2147483645 // count
        repeat
            state = state * 48271 % 2147483647
        until state - 1 < count * width
        return (state - 1) // width
    end
end

-- Repeated entries give a creature a larger share of its band.
local bands = {
    {unit.peasant, unit.pixie},
    {unit.sprite, unit.halfling},
    {unit.airElemental, unit.boar, unit.rogue},
    {unit.stormElemental, unit.ghost, unit.ghost},
    {unit.waterElemental, unit.mummy, unit.nomad},
    {unit.iceElemental, unit.airMessenger, unit.sylvanCentaur},
    {unit.fireElemental, unit.fireMessenger, unit.sharpshooter},
    {unit.energyElemental, unit.earthMessenger, unit.waterMessenger},
    {unit.earthElemental, unit.arcticSharpshooter, unit.werewolf},
    {unit.magmaElemental, unit.lavaSharpshooter, unit.troll},
    {unit.psychicElemental, unit.warZealot, unit.sorceress},
    {unit.magicElemental, unit.nightmare, unit.enchanter, unit.hellSteed},
    {unit.firebird, unit.gorynych},
    {unit.phoenix, unit.gorynych},
}

local function neutral(level: number, pick: (number) -> number): C.Creature
    local choices: {number} = {}
    local function consider(id: C.Creature)
        if game:creature(id) then table.insert(choices, id) end
    end
    if level < #bands then
        for _, id in ipairs(bands[level + 1]) do consider(id) end
    else
        if pick(2) == 1 then
            for id = unit.supremeArchangel, unit.sacredPhoenix do consider(id) end
        end
        if #choices == 0 then
            for id = unit.azureDragon, unit.rustDragon do consider(id) end
            consider(unit.dracolich)
        end
    end
    return if #choices == 0 then unit.none else choices[pick(#choices) + 1]
end

local function deploy(e: E.BattleStarted, _: E.BattleStartedResult)
    local battle = e.battle
    local hero = battle:hero(C.side.attacker)
    if not hero or not battle:human(C.side.attacker) or battle:player(C.side.defender) or not wandering(battle.place) then return end
    local met, roll = karma:get(hero), die:get(hero)
    if roll == C.saved.none or met <= 0 then return end

    local pick = draws(roster:get(hero))
    local function add(id: C.Creature, count: number, start: number)
        local creature = if id < unit.first then nil else game:creature(id)
        if not creature then return end
        -- A wide defender's front hex is immediately left of its own.
        local offset = if creature:is(C.trait.doubleWide) then -1 else 0
        local spaces: {number} = {}
        for hex = start, start + 7 do
            if battle:free(hex) and battle:free(hex + offset) then table.insert(spaces, hex) end
        end
        if #spaces > 0 then battle:summon(C.side.defender, id, math.min(1000000, count), spaces[pick(#spaces) + 1]) end
    end

    local level, troops = met // 10, met
    if G.enabled("tougher_karma") then
        troops = G.measure("growth", troops, {of = "tougher_karma", low = 1, high = 1000000})
    end
    if roll >= 8 then
        local id = neutral(level, pick)
        add(id, troops, 73)
        add(id, troops, 107)
        return
    end

    local groups = if roll > 5 then 1 elseif roll > 3 then 3 else 6
    local start = if groups == 1 then 91 elseif groups == 3 then 39 else 5
    troops *= if groups == 1 then 4 elseif groups == 3 then 2 else 1
    level = math.min(level, 13)
    local dwelling = level // 2 + (if level >= 7 then 7 else 0)

    -- Choose the entire roster before looking for landing spaces. A rematch
    -- keeps these choices even if different hexes are free this time.
    local wave: {number} = {}
    for i = 1, groups do
        local bred = game.rules:bred(pick(8), dwelling)
        wave[i] = if bred then bred.id else unit.none
    end
    for i = 1, groups do add(wave[i], troops, start + (i - 1) * 34) end
end

local function settle(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    if not e.won then
        if not e.escaped and not hero.guest then karma:set(hero, 1) end
        return
    end
    if not wandering(e.object) or e.enemy or not e.player or e.player.human or die:get(hero) == C.saved.none then return end
    -- Computer battles skip the wave and award experience once on victory.
    local option = if G.enabled("tougher_karma") then "tougher_karma" else "karmic_battles"
    local reward = G.measure("reward", 0, {of = option, rank = karma:get(hero) // 10 + 1})
    if reward > 0 then hero:addExperience(reward) end
end

return table.freeze({prepare = prepare, deploy = deploy, settle = settle})
