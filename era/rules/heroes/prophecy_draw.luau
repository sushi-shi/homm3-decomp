--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local words = T.cards_of_prophecy

local faces = table.freeze({words.invertedAce, words.ace, words.page, words.knight, words.queen, words.king})
-- The suits by the primary skill that each one adds to, one more than the
-- number of the skill. All lists of this file go by them.
export type Suit = number
local suit = table.freeze({attack = 1, defense = 2, power = 3, knowledge = 4})
local suits = table.freeze({words.swords, words.pentacles, words.wands, words.cups})
local inverted = table.freeze({words.emperor, words.empress, words.magician, words.hermit})

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local cards = W.game:artifact(C.item.cardsOfProphecy)
    if cards then cards.description ..= "\n\n" .. words.effect() end
end

-- What a hero can draw. The four suits come first, one after the other with
-- each face, and the last four are inverted.
export type Tarot = number
local tarot = table.freeze({
    firstOfSuits = 0, lastOfSuits = 23, hierophant = 24, fool = 25,
    emperor = 26, empress = 27, magician = 28, hermit = 29,
})

-- The Fool chooses uniformly among all other orders, including orders
-- whose values happen to coincide. Keep Power and Knowledge positive.
local function shuffled(initial: {number}): {number}
    local choices: {{number}} = {}
    for attack: Suit = suit.attack, suit.knowledge do
        for defense: Suit = suit.attack, suit.knowledge do
            if defense == attack then continue end
            for power: Suit = suit.attack, suit.knowledge do
                if power == attack or power == defense then continue end
                if attack == suit.attack and defense == suit.defense and power == suit.power then continue end
                local knowledge = 10 - attack - defense - power
                if initial[power] < 1 or initial[knowledge] < 1 then continue end
                table.insert(choices, {initial[attack], initial[defense], initial[power], initial[knowledge]})
            end
        end
    end
    return choices[1 + G.roll(0, #choices - 1)]
end

local function minimum(stat: Suit): number
    return if stat >= suit.power then 1 else 0
end

local function project(initial: {number}, limit: number, draw: Tarot): ({number}, string)
    local result = table.clone(initial)
    if draw < tarot.hierophant then
        local stat: Suit = draw % 4 + 1
        local face = draw // 4
        result[stat] = G.measure("power", initial[stat], {rank = face, low = minimum(stat), high = limit})
        return result, words.suit({face = faces[face + 1](), suit = suits[stat]()})
    elseif draw == tarot.hierophant then
        local average = (initial[suit.attack] + initial[suit.defense] + initial[suit.power]
            + initial[suit.knowledge] + 3) // 4
        return {average, average, average, average}, words.hierophant()
    elseif draw == tarot.fool then
        return shuffled(initial), words.fool()
    end

    local sacrificed: Suit = draw - tarot.emperor + 1
    local floor = minimum(sacrificed)
    local share = G.measure("reward", initial[sacrificed] - floor, {high = limit})
    for stat: Suit = suit.attack, suit.knowledge do
        result[stat] = if stat == sacrificed then floor else initial[stat] + share
    end
    return result, words.inverted({card = inverted[sacrificed]()})
end

-- What the cards have added to a hero for the fight. The player may have
-- asked not to hear of it.
local loans = table.freeze({
    State.hero("cards_of_prophecy.attack"), State.hero("cards_of_prophecy.defense"),
    State.hero("cards_of_prophecy.power"), State.hero("cards_of_prophecy.knowledge"),
})
local borrowed = State.hero("cards_of_prophecy.mana")
local muted = State.player("messages.prophecy")

local function lend(hero: W.Hero, stat: C.Primary, amount: number): number
    local change = math.clamp(amount, -hero:rawPrimary(stat), hero:primaryRoom(stat))
    return if change ~= 0 and hero:improve(stat, change) then change else 0
end

local function draw(e: E.HeroFights, _: E.HeroFightsResult)
    local hero, player, enemy = e.hero, e.player, e.enemy
    if hero.guest or not player or not hero:wears(C.item.cardsOfProphecy) then return end
    -- No cards are drawn if one of the two players sits at another computer.
    if player.human and enemy and enemy.human and not (player.present and enemy.present) then return end
    local limit = W.game.rules.primaryTop
    local initial: {number} = {}
    for stat: Suit = suit.attack, suit.knowledge do
        local value = hero:rawPrimary(stat - 1)
        initial[stat] = if value > 0 and (limit == 99 or value <= limit) then math.min(value, limit) else minimum(stat)
    end
    local projected, card = project(initial, limit, G.roll(tarot.firstOfSuits,
        if W.game.difficulty <= C.difficulty.normal then tarot.fool else tarot.hermit))
    local capacity = hero.maxMana
    for stat: Suit = suit.attack, suit.knowledge do
        projected[stat] = math.clamp(projected[stat], minimum(stat), limit)
        local change = if projected[stat] == initial[stat] then 0 else projected[stat] - hero:rawPrimary(stat - 1)
        loans[stat]:set(hero, lend(hero, stat - 1, change))
    end

    -- New Knowledge brings its spell points at once and takes them away again.
    local mana = math.clamp(hero.maxMana - capacity, -hero.mana, 32767 - hero.mana)
    hero.mana += mana
    borrowed:set(hero, mana)
    if muted:on(player) then return end
    player:message(words.draw({
        card = card, hero = hero.name, attack = projected[suit.attack], defense = projected[suit.defense],
        power = projected[suit.power], knowledge = projected[suit.knowledge],
    }), {C.picture.artifact, C.item.cardsOfProphecy})
end

local function giveBack(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    if hero.guest then return end
    for stat: Suit = suit.attack, suit.knowledge do
        lend(hero, stat - 1, -loans[stat]:get(hero))
        loans[stat]:set(hero, 0)
    end
    hero.mana = math.clamp(hero.mana - borrowed:get(hero), 0, 32767)
    borrowed:set(hero, 0)
end

return table.freeze({draw = draw, giveBack = giveBack, describe = describe})
