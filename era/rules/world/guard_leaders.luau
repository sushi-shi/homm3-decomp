--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local U, game = C.creature, W.game
local maxStock = 2147483647
local Guard = require("./guard_helpers")

local function leader(_e: E.NeutralLeader, r: E.NeutralLeaderResult)
    r.lead = G.enabled("led_neutrals") or Guard.drawChance(G.measure("chance", 0, {of = "wandering_leaders"}), 4)
end

-- A wandering Commander who joins the guards, 0 for none.
local visitor = State.game("guard_champions.visitor")
local function approach(e: E.BattleAhead, _: E.BattleAheadResult)
    local hero = e.hero
    visitor:set(0)
    if not hero or not e.human or e.bank or e.foe or e.owner or hero.level < 10 then return end
    if not Guard.drawChance(G.measure("chance", 0, {level = hero.level}), 100) then return end
    local commander = if e.leader >= 0 then U.paladinD + e.leader // 2 else G.roll(U.paladinD, U.astralSpiritD)
    if not game:creature(commander) then return end
    visitor:set(commander)
    W.ui:message(T.guard_champions.arrival(), {C.picture.creature, commander})
end

-- A battle that is fought again meets the same visitor.
local speedDie, lowDie, highDie = State.battle("guard_champions.speed"), State.battle("guard_champions.low"), State.battle("guard_champions.high")
local shieldDie = State.battle("guard_champions.shield")
local wardDice = {State.battle("guard_champions.ward1"), State.battle("guard_champions.ward2"), State.battle("guard_champions.ward3")}
local function roll(battle: W.Battle, level: number)
    speedDie:set(battle, G.roll(0, 1))
    lowDie:set(battle, G.roll(0, 30))
    highDie:set(battle, G.roll(0, 55))
    for i = 1, if level >= 35 then 3 elseif level >= 25 then 2 else 1 do wardDice[i]:set(battle, 1 + G.roll(i - 1, 3)) end
    shieldDie:set(battle, G.roll(0, 2))
end

local post = 98 -- the hex of a Commander on the right side
local function reinforce(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    local lead = battle:hero(0)
    if visitor:get() == 0 or not lead or not battle:human(0) then return end
    local health = 0
    for _, stack in ipairs(battle:stacks(0)) do health = math.min(maxStock, health + stack.count * stack.health) end
    local guest = battle:summon(1, visitor:get(), 1, post)
    if not guest then
        visitor:set(0)
        return
    end
    local level = lead.level
    if battle.attempt == 1 then roll(battle, level) end
    local week = 1 + (game.day - 1) // 7
    guest.attack = 2 * lead:primary(0) + week
    guest.defense = 2 * lead:primary(1) + week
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

    local wards, rounds, ranks = {30, 31, 32, 33}, {5, 3, 7}, {2, 2, 3}
    for i, die in ipairs(wardDice) do
        local pos = die:get(battle)
        if pos == 0 then break end
        wards[i], wards[pos] = wards[pos], wards[i]
        guest:affect(wards[i], rounds[i], ranks[i])
    end
    local shield = shieldDie:get(battle)
    if level >= 25 and shield >= 1 then guest:affect(28, 10, 2) end
    if level >= 30 and shield <= 1 then guest:affect(27, 10, 2) end
end

local function share(base: number, other: number, percent: number): number
    return math.min(maxStock, base + math.max(0, other) * percent // 100)
end

-- The Commander and the Henchman of the guards learn from those of the
-- person in the first round, if all still stand where they were placed.
local function officer(battle: W.Battle, side: number, hex: number, commander: boolean): W.Stack?
    local stack = battle:at(hex)
    if not stack or stack.side ~= side or stack.hex ~= hex then return nil end
    local first = if side == 0 then U.paladinA else U.paladinD
    local found = if commander then stack.creature >= first and stack.creature < first + 9
        else stack:effect(C.spell.disguise) > 0
    return if found then stack else nil
end

local function mirror(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round ~= 1 or not battle:hero(0) or not battle:human(0) or battle:player(1) then return end
    local chief, rival = officer(battle, 1, post, true), officer(battle, 0, 88, true)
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
    local hench, other = officer(battle, 1, 30, false), officer(battle, 0, 20, false)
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
