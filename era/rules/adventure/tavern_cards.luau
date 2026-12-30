--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Artifacts = require("../heroes/artifact_kinds")

local words = T.tavern_gambling
local item = C.item
local gold, fortune = C.resource.gold, C.spell.fortune
local largest = 2147483647
local patrons = {C.creature.rogue, C.creature.ogre, C.creature.orcChieftain,
    C.creature.swordsman, C.creature.nomad, C.creature.troll}

-- How far the regulars suspect a hero, 0 to 10, and the day of the last game.
local suspected = State.hero("tavern_gambling.suspicion")
local played = State.hero("tavern_gambling.day")

local function wager(players: number, tier: number): number
    -- Five regulars at most. Reserve room for a doubled stake and a cash prize.
    return players * G.measure("cost", 0, {rank = tier, low = 1, high = (largest - 5000) // 10})
end

local function luck(hero: W.Hero): number
    if hero:equipped(item.hourglassOfTheEvilHour) > 0 then return 0 end
    local points = hero:skill(C.skill.luck) + hero.luckBonus
    for _, id in ipairs(Artifacts.helps.luck) do
        if hero:equipped(id) > 0 then points += 1 end
    end
    if hero:equipped(item.pendantOfCourage) > 0 then points += 3 end
    return points
end

-- One point fades every four days, and one more after the first four.
local function suspicion(hero: W.Hero): number
    local elapsed = math.max(0, W.game.day - played:get(hero)) // 4
    return math.clamp(suspected:get(hero) - elapsed - (if elapsed > 0 then 1 else 0), 0, 10)
end

-- What the spell Fortune costs this hero, 0 if it cannot be cast.
local function spellCost(hero: W.Hero): number
    local spell = W.game:spell(fortune)
    if not spell or spell.banned or hero:equipped(item.hourglassOfTheEvilHour) > 0 then return 0 end
    local cost = if hero:skill(C.skill.schoolOfAirMagic) > 0 then 5 else 7
    if hero.mana < cost then return 0 end
    if hero.book and (hero:knows(fortune) or hero:equipped(item.tomeOfAirMagic) > 0) then return cost end
    for _, piece in ipairs(hero.worn) do
        if piece.spell == fortune then return cost end
    end
    return 0
end

local function allowed(id: C.Item): boolean
    local one = W.game:artifact(id)
    return one ~= nil and not one.banned and not one.disabled
end

local function collect(hero: W.Hero, owner: W.Player, amount: number, relic: C.Item?)
    local taken = relic ~= nil and hero:stow(relic)
    if relic and not taken then
        local one = W.game:artifact(relic)
        amount += math.clamp((if one then one.price else 0) // 4, 0, 5000)
    end
    local payout = math.min(amount, largest - owner:resource(gold))
    owner:give(gold, payout)
    W.ui:refresh()
    W.ui:message(if relic and taken then words.collectArtifact({artifact = G.name("artifact", relic), gold = payout})
        else words.collect({gold = payout}))
end

-- How a game ends for the hero: the loss of half the wager or of all of it, a
-- draw, the wager won, or more gold and an artifact. The regulars grow as much
-- more suspicious, or less.
export type Outcome = number
local outcome = table.freeze({loss = -2, halfLoss = -1, draw = 0, win = 1, prize = 2})

-- False if the hero lost the brawl and does not get into the tavern.
local function play(hero: W.Hero, owner: W.Player, players: number, bet: number, mana: number): boolean
    local ui = W.ui
    local good = luck(hero) + (if mana ~= 0 then math.max(1, hero:skill(C.skill.schoolOfAirMagic)) else 0)
    local roll = G.roll(1, 100) + G.measure("power", 0, {high = 100}) * good
    hero.mana -= mana
    hero.movement -= G.measure("duration", 0, {low = 1})
    hero.luckBonus = 0
    local change: Outcome = if roll <= 30 then outcome.loss elseif roll <= 60 then outcome.halfLoss
        elseif roll <= 75 then outcome.draw elseif roll <= 95 then outcome.win else outcome.prize
    suspected:set(hero, math.clamp(suspicion(hero) + change, 0, 10))
    played:set(hero, W.game.day)
    if change <= outcome.draw then
        local loss = -change * bet // 2
        owner:take(gold, loss)
        ui:refresh()
        ui:message(if loss > 0 then words.lose({gold = loss}) else words.draw())
        return true
    end

    local amount = if change == outcome.prize then G.measure("reward", bet, {high = largest - 5000}) else bet
    local relic: C.Item? = nil
    if change == outcome.prize then
        local prizes: {number} = {}
        for id = item.pendantOfDispassion, item.pendantOfCourage do
            if allowed(id) then table.insert(prizes, id) end
        end
        if #prizes > 0 then relic = prizes[1 + G.roll(0, #prizes - 1)] end
    end
    if roll > 100 and roll + G.roll(0, 50) > 140 then
        local patron = patrons[1 + G.roll(0, #patrons - 1)]
        local terms = {count = players, gold = amount, troops = G.name("units", patron)}
        local accusation = if relic then words.accusedArtifact({artifact = G.name("artifact", relic),
            count = terms.count, gold = terms.gold, troops = terms.troops}) else words.accused(terms)
        ui:refresh()
        if not ui:ask(accusation) then return true end
        if not hero:fight(patron, players) then return false end
    end
    collect(hero, owner, amount, relic)
    return true
end

-- What the hero can bet.
export type Stake = number
local stake = table.freeze({low = 1, high = 2})

-- A game of cards comes before the tavern opens.
local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, tavern = e.hero, e.object
    if not e.human or not hero or not tavern or tavern.kind ~= C.object.tavern then return end
    local owner = hero.owner
    if not owner then return end
    local ui = W.ui
    local doubt = suspicion(hero)
    if doubt >= 10 then
        ui:message(words.refused())
        return
    end
    local players = 2 + bit32.bxor(W.game.seed, hero.id + 13 * W.game.day) % 4
    local low, high = wager(players, 1), wager(players, 2)
    local movement = G.measure("duration", 0, {low = 1})
    if hero.movement < movement or owner:resource(gold) < low then return end
    if not ui:ask(words.join({movement = movement, players = players, suspicion = doubt, wager = low})) then return end
    local mana = spellCost(hero)
    if mana > 0 and not ui:ask(words.fortune({mana = mana}), {C.picture.spell, fortune}) then mana = 0 end
    local rows = {words.wager({gold = low})}
    if owner:resource(gold) >= high then table.insert(rows, words.wager({gold = high})) end
    local row: Stake? = ui:pick(words.chooseWager({bonus = G.measure("power", 0, {high = 100})}), rows)
    if not row then return end
    r.handled = not play(hero, owner, players, if row == stake.high then high else low, mana)
end

return table.freeze({visit = visit})
