--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local H = require("../api/hex")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local words, trait = T.night_patrols, C.trait

-- The assassins who follow a hero, and whether they hold still in battles.
local hired, resting = State.hero("night_patrols.company"),
    State.hero("night_patrols.resting") :: State.Saved<W.Hero, C.Flag>
-- The round in which those of a side last struck, with the attempt at the battle.
local struck = State.side("night_patrols.struck")

-- The free hexes around a stack, each once.
local function landings(battle: W.Battle, enemy: W.Stack): {number}
    local found: {number} = {}
    for _, hex in ipairs({enemy.hex, enemy.front}) do
        for _, at in ipairs(H.neighbors(hex)) do
            if battle:free(at) and not table.find(found, at) then table.insert(found, at) end
        end
    end
    return found
end

-- Once a round, as the turn of a stack comes up, the assassins of its side may
-- appear beside an enemy, strike and vanish.
local function ambush(e: E.StackReady, _: E.StackReadyResult)
    local battle, side = e.battle, e.stack.side
    local hero = battle:hero(side)
    if battle.placement or not e.stack.alive or not hero then return end
    local count, now = hired:get(hero), 1000 * battle.attempt + battle.round
    if count < 1 or resting:on(hero) or struck:get(side) == now then return end

    local targets: {{stack: W.Stack, hexes: {number}}} = {}
    for _, enemy in ipairs(battle:stacks(Combat.enemy(side))) do
        if not enemy.alive or enemy.disabled or enemy.speed <= 0 or not W.game:creature(enemy.creature) then continue end
        local hexes = landings(battle, enemy)
        if #hexes > 0 then table.insert(targets, {stack = enemy, hexes = hexes}) end
    end
    if #targets == 0 or G.roll(0, 3) ~= 0 then return end

    local target = targets[G.roll(1, #targets)]
    local team = battle:summon(side, C.creature.rogue, count, target.hexes[G.roll(1, #target.hexes)])
    if not team then return end
    struck:set(side, now)
    W.ui:log(words.strike())
    W.ui:sound("CLONE.82M")
    team:rename(words.assassin(), words.assassins())
    team:mark(trait.alive, false)
    for _, id in ipairs({trait.summoned, trait.freeAttack, trait.noMorale, trait.immuneToFireSpells}) do team:mark(id, true) end
    team.attack = 10
    team.defense = 10
    team.health = 20
    team.maxDamage = 7
    team.minDamage = 5
    team.luck = 0
    team:affect(C.spell.antiMagic, 10, C.mastery.expert)
    team:strike(target.stack)
    if not team.alive then return end
    battle:showAt(C.effect.resurrection, team.hex)
    W.ui:log(words.vanish())
    team:dismiss()
end

local function company(count: number): string
    return if count == 1 then words.single({count = count}) else words.company({count = count})
end

-- What the victor can take from a hero with assassins.
export type Spoils = number
local spoils = table.freeze({ransom = 1, company = 2})

-- Bounties are settled first. A hired outlaw keeps the company.
local function capture(e: E.HeroFought, _: E.HeroFoughtResult)
    local loser, winner = e.hero, e.opponent
    if e.escaped or loser.guest or loser.owner or not winner or winner.guest then return end
    local player, count = winner.owner, hired:get(loser)
    if not player or count < 1 then return end
    hired:set(loser, 0)
    local gold = C.resource.gold
    local ransom = math.min(2147483647 - math.max(0, player:resource(gold)), count * G.measure("reward", 0))
    if player:choose(words.ransom(),
        {C.picture.gold, ransom, C.picture.monster, N.crowd(C.creature.rogue, count)}) == spoils.ransom then
        player:give(gold, ransom)
    else
        hired:set(winner, math.min(1000000, hired:get(winner) + count))
    end
end

local function controls(_: E.ScreenOpened, _r: E.ScreenOpenedResult)
    local button = W.ui:button("assassins", "assasins.def", 522, 430)
    if not button then return end
    button.hint = words.assassins()
    button.help = words.assassins()
    button.covers = "dismiss"
end

local function orders(e: E.Clicked, r: E.ClickedResult)
    local hero, ui = e.hero, W.ui
    if not hero or (e.item == "portrait" and ui.held >= 0) then return end
    r.handled = true
    local count = hired:get(hero)
    local picture, caption = {C.picture.monster, C.creature.rogue}, {company(count)}
    local text = if count > 0 then words.ambush() else words.noAssassins()
    if count == 0 or hero.owner ~= e.player then
        ui:message(text, picture, caption)
        return
    end
    local idle = resting:get(hero) ~= 0
    text ..= "\n\n" .. (if idle then words.resume() else words.suspend())
    if ui:ask(text, picture, caption) then resting:set(hero, if idle then 0 else 1) end
end

-- The next master gives his own orders. The company stays.
local function released(e: E.HeroLeft, _: E.HeroLeftResult)
    if e.hero and not e.fled then resting:set(e.hero, 0) end
end

return table.freeze({released = released, ambush = ambush, capture = capture, controls = controls, orders = orders})
