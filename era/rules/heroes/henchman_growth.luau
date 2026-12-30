--!strict
-- What a Henchman can do and how it learns.
local C = require("../api/catalog")
local G = require("../api/game")
local N = require("../api/numbers")
local T = require("../api/text")
local W = require("../api/world")
local Training = require("../battle/troop_training")
local Henchmen = require("./henchmen")
local game, unit = W.game, C.creature

type Henchman = Henchmen.Henchman

-- What the level and the hero add to the numbers of the creature.
export type Numbers = {
    level: number, experience: number, step: number,   -- the experience for each level
    attack: number, defense: number, health: number, low: number, high: number, speed: number,
    casts: number,
    magic: number,       -- more damage with each of its spells
    guards: number,      -- how many times it brings the friends of a Santa Gremlin
    training: number,    -- the points of its rank in a battle
}

local function growth(base: number, extra: number, percent: number): number
    local total = math.modf((base + extra) * percent / 100)
    return math.clamp(total - base, 0, 1000000)
end

-- "tactics" are more hexes in a battle. Enhanced training uses single
-- precision before it drops the fractional part of the strength.
local function measure(hero: W.Hero, h: Henchman, tactics: number): Numbers?
    local kind = game:creature(h.unit)
    if not kind then return nil end
    local rates, enhanced = Henchmen.rates(), Henchmen.enhanced()
    local owner = hero.owner
    local human = owner ~= nil and owner.human
    local fight = if kind.fightValue >= 13 then kind.fightValue elseif kind.worth >= 13 then kind.worth else 650
    local strength = if enhanced then math.floor(N.single(N.single(fight) ^ N.single(0.6))) else fight
    local step = G.measure("limit", strength, {
        of = "wog_henchmen", low = 3, rank = if enhanced then C.flag.yes else C.flag.no,
    })
    local xp = math.clamp(h.experience + math.max(0, hero.level - 1) * rates.level
        + math.max(0, game.day - 1) * rates.day, 0, N.maximum)
    local level, damage = xp // step + 1, 100 + xp * 100 // step
    local points = 0
    if rates.ranks then
        points = math.clamp(h.training * (if human then 1 else game.difficulty + 1), 0,
            Training.schedule(h.unit, kind.tier - 1).most)
    end
    return {
        level = level, experience = xp, step = step,
        attack = growth(kind.attack, xp // 250, 100 + xp // 25),
        defense = growth(kind.defense, xp // 250, 100 + xp // 25),
        health = G.measure("health", growth(kind.health, 0, damage), {of = "wog_henchmen", high = 1000000}),
        low = growth(kind.minDamage, 1, damage), high = growth(kind.maxDamage, 2, damage),
        speed = math.min(99, growth(kind.speed, xp // 1000, 100 + xp // 50) + math.max(0, tactics)),
        casts = if enhanced and kind.casts > 0
            then math.min(1000000, math.max(0, hero:primary(C.primary.knowledge) - 1) // 30) else 0,
        magic = if enhanced then math.min(N.maximum, math.max(0, hero:primary(C.primary.power) - 1) * 10) else 0,
        guards = if enhanced and h.unit == unit.santaGremlin then math.min(1000000, level) else 1,
        training = points,
    }
end

-- The computer pays nothing for the revival.
local function price(hero: W.Hero, h: Henchman, level: number): number
    local kind, owner = game:creature(h.unit), hero.owner
    if not kind or not owner or not owner.human then return 0 end
    return G.measure("cost", math.max(0, kind:cost(C.resource.gold)), {of = "wog_henchmen", level = level})
end

-- By the order of a banner, see `Training.order`.
local banners: {[Training.Order]: string} = {
    "Health", "Attack", "Defense", "Damage", "Speed", "Experience", "Piercing", "Blocking", "Retaliation",
}
-- What the player reads about a Henchman, with "offer" a question.
local function sheet(hero: W.Hero, h: Henchman, offer: boolean): string
    local kind, n = game:creature(h.unit), measure(hero, h, 0)
    if not kind or not n then return "" end
    local text = T.henchmen
    local info = text.sheet({
        level = n.level, experience = n.experience, battle = h.experience, bonus = n.experience - h.experience,
        rate = n.step, remaining = n.step - n.experience % n.step,
        attack = kind.attack + n.attack, defense = kind.defense + n.defense, health = kind.health + n.health,
        low = kind.minDamage + n.low, high = kind.maxDamage + n.high, speed = kind.speed + n.speed,
    })
    if Henchmen.rates().ranks then
        local ranked = T.enhanced_henchmen
        local rank = Training.rankAt(Training.schedule(h.unit, kind.tier - 1), h.training)
        info ..= "\n" .. (if h.order > Training.order.none
            then ranked.rankWithBanner({rank = rank, banner = banners[h.order]})
            else ranked.rankWithoutBanner({rank = rank}))
    end
    if h.status == "dead" then info ..= "\n" .. text.fallen() end
    if offer then info ..= "\n\n" .. text.replace() end
    return info
end

-- After a battle that it has survived. "gain" is what the hero has earned. An
-- enhanced Henchman learns nothing where the hero learns nothing.
local function learn(hero: W.Hero, h: Henchman, gain: number, human: boolean)
    local rates, enhanced = Henchmen.rates(), Henchmen.enhanced()
    if enhanced and gain == 0 then return end
    local award = if rates.share > 0 then G.measure("reward", gain, {of = "wog_henchmen"}) else 0
    local xp = math.clamp(rates.victory + G.roll(0, rates.random) + award * rates.share // 100, 0, 1000)
    h.experience = math.min(N.maximum, h.experience + xp * (if human then 100 else rates.computer) // 100)
    local kind = game:creature(h.unit)
    if not rates.ranks or not kind then return end
    local plan = Training.schedule(h.unit, kind.tier - 1)
    local skeleton = h.unit == unit.skeleton or h.unit == unit.skeletonWarrior
    local points = math.min(plan.single, if skeleton then gain // 2 else gain)
    if h.order == Training.order.training then points += points // 2 end
    h.training = math.min(plan.most, h.training + points)
end

return table.freeze({measure = measure, price = price, sheet = sheet, learn = learn})
