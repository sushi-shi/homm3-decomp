--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")

local words = T.potion_fountains
local attack, defense, power = C.primary.attack, C.primary.defense, C.primary.power
local picture = C.picture

-- `pictures` goes by twos, a kind of picture and its amount.
type Brew = {
    subtype: C.Landmark, also: C.Object?, name: string, effect: string, pictures: {C.Amount}, risky: boolean,
    title: () -> string, doses: State.Saved<W.Hero>, drink: (W.Hero) -> (),
}

-- What the brews added for the battle in progress, the spell points that
-- Berserker holds back until it is over, and how many of the two brews that
-- do not mix the hero has drunk.
local addedAttack = State.hero("potion_fountains.attack")
local addedDefense = State.hero("potion_fountains.defense")
local withheld = State.hero("potion_fountains.mana")
local risks = State.hero("potion_fountains.risks")
-- One more than the day on which the hero lacks a point of Power.
local weak = State.hero("potion_fountains.weak")

local function strengthen(hero: W.Hero, stat: C.Primary, amount: number, added: State.Saved<W.Hero>)
    local gain = math.min(amount, hero:primaryRoom(stat))
    if gain > 0 and hero:improve(stat, gain) then added:set(hero, added:get(hero) + gain) end
end

-- Both sides are offered Hydromel first and Venus last.
local brews: {Brew} = {
    {
        subtype = C.landmark.hydromel, also = C.object.fountainOfFortune, name = "Hydromel",
        effect = "+2 Attack and Defense", pictures = {picture.primarySkillAttack, 2, picture.primarySkillDefense, 2}, risky = true,
        title = words.fortune, doses = State.hero("potion_fountains.hydromel"),
        drink = function(hero: W.Hero)
            strengthen(hero, attack, 2, addedAttack)
            strengthen(hero, defense, 2, addedDefense)
        end,
    },
    {
        subtype = C.landmark.berserker, name = "Berserker",
        effect = "+10 Attack, Luck 3 and no spell points",
        pictures = {picture.primarySkillAttack, 10, picture.goodLuck, 3, picture.mana, 0}, risky = true,
        title = function(): string return words.name({brew = "Berserker"}) end,
        doses = State.hero("potion_fountains.berserker"),
        drink = function(hero: W.Hero)
            strengthen(hero, attack, 10, addedAttack)
            hero.luckBonus = 3
            withheld:set(hero, hero.mana)
            hero.mana = 0
        end,
    },
    {
        subtype = C.landmark.venus, name = "Venus", effect = "Luck and Morale 3",
        pictures = {picture.goodLuck, 3, picture.goodMorale, 3}, risky = false,
        title = function(): string return words.name({brew = "Venus"}) end,
        doses = State.hero("potion_fountains.venus"),
        drink = function(hero: W.Hero)
            hero.luckBonus = 3
            hero.moraleBonus = 3
        end,
    },
}

local buildings: {Site.Building} = {}
for _, brew in ipairs(brews) do
    table.insert(buildings, {
        subtype = brew.subtype, also = brew.also, shared = {first = true, hint = false}, name = brew.title,
        hint = function(): string return words.doses({brew = brew.name, remaining = 0}) end,
        status = function(hero: W.Hero, _: W.Object): string
            return words.doses({brew = brew.name, remaining = brew.doses:get(hero)})
        end,
        worth = function(hero: W.Hero, _: W.Object): number return if brew.doses:get(hero) < 3 then 900 else 0 end,
        visit = function(hero: W.Hero, _: W.Object, owner: W.Player): boolean
            brew.doses:set(hero, 3)
            owner:message(words.bottled({brew = brew.name, effect = brew.effect, hero = hero.name}), brew.pictures)
            return true
        end,
    })
end
local fountains = Site.define("potion_fountains", buildings)

local function offer(hero: W.Hero, brew: Brew)
    local owner = hero.owner
    local left = brew.doses:get(hero)
    if not owner or left == 0 then return end
    if owner.human then
        local prompt = words.drink({brew = brew.name, effect = brew.effect, hero = hero.name, remaining = left})
        if brew.risky then prompt ..= "\n" .. words.mixingRisk() end
        if not owner:ask(prompt, brew.pictures) then return end
    elseif brew.subtype == C.landmark.berserker then
        return
    end
    brew.doses:set(hero, left - 1)
    brew.drink(hero)
    if brew.risky then risks:set(hero, risks:get(hero) + 1) end
end

local function drink(e: E.HeroFights, _: E.HeroFightsResult)
    for _, brew in ipairs(brews) do offer(e.hero, brew) end
end

-- Keep new levels and earned spell points. The game itself ends Morale and
-- Luck with the battle. A beaten hero has left the map by then with all spell
-- points for whoever hires the hero next.
local function sober(hero: W.Hero, beaten: boolean)
    local strength, armor, mana = addedAttack:get(hero), addedDefense:get(hero), withheld:get(hero)
    if strength > 0 then hero:improve(attack, -strength) end
    if armor > 0 then hero:improve(defense, -armor) end
    if mana > 0 and not beaten then hero.mana = math.min(32767, hero.mana + mana) end
    addedAttack:set(hero, 0)
    addedDefense:set(hero, 0)
    withheld:set(hero, 0)
end

local function part(e: E.HeroFought, _: E.HeroFoughtResult)
    sober(e.hero, not e.won and not e.escaped)
end

local function mixture(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    local drunk = risks:get(hero)
    risks:set(hero, 0)
    if drunk < 2 or not hero.owner or hero:primary(power) <= 1 then return end
    -- Reduce the fraction so a half chance still uses the original 0..1 draw.
    local chance = G.measure("chance", 0)
    local divisor, rest = 10000, chance
    while rest ~= 0 do
        divisor, rest = rest, divisor % rest
    end
    if G.roll(0, 10000 // divisor - 1) < (10000 - chance) // divisor then return end
    -- A second mixture on the same day costs nothing more.
    if weak:get(hero) == 0 and hero:improve(power, -1) then weak:set(hero, W.game.day + 1) end
    local owner = hero.owner
    if owner then owner:message(words.powerLost({hero = hero.name}), {picture.primarySkillPower, 0}) end
end

local function dawn(_: E.DayStarted, _: E.DayStartedResult)
    for _, hero in ipairs(W.game.heroes) do
        local day = weak:get(hero)
        if day == 0 or day > W.game.day then continue end
        weak:set(hero, 0)
        hero:improve(power, 1)
    end
end

return table.freeze({
    look = fountains.look, weigh = fountains.weigh, visit = fountains.visit,
    drink = drink, part = part, mixture = mixture, dawn = dawn,
})
