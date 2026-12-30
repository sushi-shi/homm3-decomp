--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local U, game = C.creature, W.game
local maxStock = 2147483647
local Henchmen = require("../heroes/henchmen")
local Guard = require("./guard_helpers")

-- A person's hero attacks wild creatures.
local function wild(e: E.HeroFights): boolean
    return e.side == C.side.attacker and e.human and not e.opponent and not e.enemy and not e.bank
end

-- The class of the hero who leads the band of this battle, plus one.
local class = State.game("neutral_leadership.class") :: State.Global<C.Saved>
local spell = C.spell
-- Any hero who still waits for work may lead a band for one battle. He gets
-- better every two weeks, but no more than twenty times.
local function leader(e: E.HeroFights, _: E.HeroFightsResult)
    if e.side == C.side.attacker then class:set(0) end
    local owner = e.hero.owner
    if not wild(e) or not owner or not game.bandAhead then return end
    if not G.enabled("led_neutrals") and not Guard.drawChance(G.measure("chance", 0, {of = "wandering_leaders"}), 4) then return end
    local pool: {W.Hero} = {}
    for _, hero in ipairs(game.heroes) do
        if hero.available and hero:recruitable(owner) then table.insert(pool, hero) end
    end
    if #pool == 0 then return end
    local hero = pool[G.roll(1, #pool)]
    local growth = math.min(20, (game.day - 1) // 14)
    if game:lead(hero, 1 + 2 * growth, growth, {
        spell.magicBolt, spell.shield, spell.bloodLust, spell.tailWind, spell.lightningBolt,
    }) then class:set(hero.profession + 1) end
end

-- A wandering Commander who joins the guards.
local visitor = State.game("guard_champions.visitor") :: State.Global<C.Creature>
local function approach(e: E.HeroFights, _: E.HeroFightsResult)
    local hero = e.hero
    if e.side == C.side.attacker then visitor:set(0) end
    if not wild(e) or hero.level < 10 then return end
    if not Guard.drawChance(G.measure("chance", 0, {level = hero.level}), 100) then return end
    local commander = if class:get() > 0 then U.paladinD + (class:get() - 1) // 2 else G.roll(U.paladinD, U.astralSpiritD)
    if not game:creature(commander) then return end
    visitor:set(commander)
    W.ui:message(T.guard_champions.arrival(), {C.picture.monster, commander})
end

-- A battle that is fought again meets the same visitor.
local speedDie, lowDie, highDie = State.battle("guard_champions.speed"), State.battle("guard_champions.low"), State.battle("guard_champions.high")
-- Which shields the Commander has against a strong hero.
type Shelter = number
local shelter = table.freeze({shield = 0, both = 1, airShield = 2})
local shieldDie = State.battle("guard_champions.shield") :: State.Saved<W.Battle, Shelter>
-- The places in the list of wards that change with the first ones.
local wardDice: {State.Saved<W.Battle, C.Row>} = {
    State.battle("guard_champions.ward1"), State.battle("guard_champions.ward2"), State.battle("guard_champions.ward3")
}
local function roll(battle: W.Battle, level: number)
    speedDie:set(battle, G.roll(0, 1))
    lowDie:set(battle, G.roll(0, 30))
    highDie:set(battle, G.roll(0, 55))
    for i = 1, if level >= 35 then 3 elseif level >= 25 then 2 else 1 do wardDice[i]:set(battle, 1 + G.roll(i - 1, 3)) end
    shieldDie:set(battle, G.roll(shelter.shield, shelter.airShield))
end

-- The hexes where the Commander and the Henchman of each side begin.
type Post = number
local post = table.freeze({commander = 88, henchman = 20, guardCommander = 98, guardHenchman = 30})
local function reinforce(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    local lead = battle:hero(C.side.attacker)
    if visitor:get() == 0 or not lead or not battle:human(C.side.attacker) then return end
    local health = 0
    for _, stack in ipairs(battle:stacks(C.side.attacker)) do
        health = math.min(maxStock, health + stack.count * stack.health)
    end
    local guest = battle:summon(C.side.defender, visitor:get(), 1, post.guardCommander)
    if not guest then
        visitor:set(0)
        return
    end
    local level = lead.level
    if battle.attempt == 1 then roll(battle, level) end
    local week = 1 + (game.day - 1) // 7
    guest.attack = 2 * lead:primary(C.primary.attack) + week
    guest.defense = 2 * lead:primary(C.primary.defense) + week
    local hp = math.clamp((health // 9 + 200 * level + 100 * week + 50) // 2, 1, 5000000)
    local speed = level // 10 + 1 + speedDie:get(battle)
    if hp >= 500000 then speed += 1 end
    if hp >= 1000000 then speed += 1 end
    if hp >= 5000000 then speed += 1 end
    guest.health, guest.speed = hp, speed
    local low = math.min(maxStock, health // 275 + 5 * level + 5 + lowDie:get(battle))
    guest.maxDamage = math.clamp(health // 200 + 5 * level + 31 + highDie:get(battle), low, maxStock)
    guest.minDamage = low
    guest.shots, guest.casts = 0, 0

    local wards, rounds, ranks =
        {spell.protectionFromAir, spell.protectionFromFire, spell.protectionFromWater, spell.protectionFromEarth},
        {5, 3, 7}, {C.mastery.advanced, C.mastery.advanced, C.mastery.expert}
    for i, die in ipairs(wardDice) do
        local pos: C.Row = die:get(battle)
        if pos == 0 then break end
        wards[i], wards[pos] = wards[pos], wards[i]
        guest:affect(wards[i], rounds[i], ranks[i])
    end
    local shield: Shelter = shieldDie:get(battle)
    if level >= 25 and shield >= shelter.both then guest:affect(spell.airShield, 10, C.mastery.advanced) end
    if level >= 30 and shield <= shelter.both then guest:affect(spell.shield, 10, C.mastery.advanced) end
end

local function share(base: number, other: number, percent: number): number
    return math.min(maxStock, base + math.max(0, other) * percent // 100)
end

-- The Commander and the Henchman of the guards learn from those of the
-- person in the first round, if all still stand where they were placed.
local function officer(battle: W.Battle, side: C.Side, hex: Post, commander: boolean): W.Stack?
    local stack = battle:at(hex)
    if not stack or stack.side ~= side or stack.hex ~= hex then return nil end
    local first = if side == C.side.attacker then U.paladinA else U.paladinD
    local found = if commander then stack.creature >= first and stack.creature < first + 9
        else Henchmen.leads(stack)
    return if found then stack else nil
end

local function mirror(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round ~= 1 or not battle:hero(C.side.attacker) or not battle:human(C.side.attacker)
        or battle:player(C.side.defender) then return end
    local chief, rival = officer(battle, C.side.defender, post.guardCommander, true),
        officer(battle, C.side.attacker, post.commander, true)
    if chief and rival and visitor:get() == 0 and rival.speed > 0 then
        chief.attack = share(0, rival.attack, G.roll(20, 130))
        chief.defense = share(0, rival.defense, G.roll(20, 130))
        chief.health = math.max(1, share(0, rival.health, G.roll(30, 140)))
        local damage = G.roll(40, 160)
        local low = share(0, rival.minDamage, damage)
        chief.maxDamage = math.max(low, share(0, rival.maxDamage, damage))
        chief.minDamage = low
        chief.speed = math.max(4, share(1, rival.speed, G.roll(30, 90)))
    end
    local hench, other = officer(battle, C.side.defender, post.guardHenchman, false),
        officer(battle, C.side.attacker, post.henchman, false)
    if hench and other and other.speed > 0 then
        hench.attack = share(hench.attack, other.attack, G.roll(30, 100))
        hench.defense = share(hench.defense, other.defense, G.roll(30, 100))
        hench.health = share(hench.health, other.health, G.roll(40, 120))
        local low = share(hench.minDamage, other.minDamage, G.roll(50, 130))
        hench.maxDamage = math.max(low, share(hench.maxDamage, other.maxDamage, G.roll(50, 150)))
        hench.minDamage = low
        hench.speed += 1
    end
end

return table.freeze({leader = leader, approach = approach, reinforce = reinforce, mirror = mirror, visitor = visitor})
