--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Chance = require("../api/numbers")
local W = require("../api/world")
local Signature = require("./signature_spells")
local specialty = require("./hero_armies").specialty
local unit = C.creature

-- Leave campaign heroes' fixed bonuses alone. Only the five elemental
-- specialties switch to a bonus that grows with the hero.
local function elementals(_: E.Configuring, _r: E.ConfiguringResult)
    local game = W.game
    for id = 0, 155 do
        local hero = game:hero(id)
        if not hero or hero.specialty ~= specialty.fixedTroops then continue end
        local troops = hero.specialtySubject
        if troops ~= unit.fireElemental and troops ~= unit.waterElemental and troops ~= unit.earthElemental
            and troops ~= unit.psychicElemental and troops ~= unit.airElemental then continue end
        if game.rules:specialty(id, specialty.troops, troops, -1, -1, 0, 0, 0) then
            game.rules:specialtyText(id, "", T.creature_specialists.elemental())
        end
    end
end

local function attackPoints(level: number): number
    return G.measure("power", 0, {level = level, high = level})
end

-- Exactly one point per level. Defense gets what Attack leaves.
local function growth(e: E.TroopStats, r: E.TroopStatsResult)
    local hero, creature = assert(e.hero), assert(e.creature)
    if not e.specialty or hero.specialty ~= specialty.troops then return end
    local points = math.max(0, hero.level)
    local attack = attackPoints(points)
    r.replaced = true
    r.attack += attack
    r.defense += points - attack
    if not creature:is(C.trait.machine) then r.speed += 1 end
end

local function troops(_: E.Configuring, _r: E.ConfiguringResult)
    local attack = attackPoints(5)
    local bonus = {attack = attack, defense = 5 - attack}
    local text, rules = T.creature_specialists, W.game.rules
    rules:describeSpecialty(specialty.troops, -1, text.troops(bonus))
    rules:describeSpecialty(specialty.troops, unit.ballista, text.ballista(bonus))
end

local function damageBoost(tier: number): number
    return G.measure("power", 0, {rank = tier + 1, high = 1000})
end

local function extraHealth(hp: number, level: number): number
    return G.measure("health", hp, {level = level, high = 1000000})
end

local function troopRules(): boolean
    return G.enabled("creature_specialists") or G.enabled("advanced_classes")
end

local function gainsHealth(id: number): boolean
    return id ~= unit.skeleton and id ~= unit.vampire
end

local function commandersActive(): boolean
    return G.provider("commanders") ~= nil
end

-- Without another rule for them the troops of a specialty gain damage by
-- their level and health by the hero's.
local function hardened(e: E.TroopStats, r: E.TroopStatsResult)
    local hero = assert(e.hero)
    if not e.specialty or hero.specialty ~= specialty.troops or troopRules() then return end
    if hero.specialtySubject == unit.ballista or not gainsHealth(hero.specialtySubject) then return end
    local damage = damageBoost(assert(e.creature).tier - 1)
    r.health += extraHealth(r.health, math.max(1, hero.level))
    r.low += damage
    r.high += damage
end

local gifts = Signature.gifts

local function gift(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    local bonus = Signature.benefit(hero.specialty, hero.specialtySubject, math.max(1, hero.level))
    if bonus and bonus.kind == "commander" then r.value = bit32.bor(r.value, bonus.mask) end
end

local function bonusText(bonus: Signature.Bonus): string?
    local words = T.specialization
    if bonus.kind == "opening" then
        local cast = {spell = G.name("spell", bonus.spell)}
        return if bonus.hostile then words.opensOnEnemy(cast) else words.opensOnAllies(cast)
    elseif bonus.kind == "mana" and bonus.amount > 0 then
        return words.gainMana({mana = bonus.amount})
    elseif bonus.kind == "drain" and bonus.amount > 0 then
        return words.drainMana({mana = bonus.amount})
    elseif bonus.kind == "flight" then
        return words.flight()
    elseif bonus.kind == "commander" and commandersActive() then
        if bonus.mask == gifts.shoot then return words.commanderShoots() end
        if bonus.mask == gifts.fly then return words.commanderFlies() end
        return words.commanderStare()
    end
    return nil
end

local function describe(e: E.HeroSheet, r: E.HeroSheetResult)
    local detail = e.detail
    if e.view ~= "details" or detail.topic ~= "specialty" then return end
    local level = math.max(1, e.level)
    local words = T.specialization
    local text = if r.detail.text ~= "" then r.detail.text else detail.base
    -- A hero without an additional bonus still has a specialty popup.
    if r.detail.text == "" then r.detail.text = detail.base end
    if detail.ability == specialty.troops and detail.subject ~= unit.ballista then
        if troopRules() or detail.tier < 0 then return end
        text = words.troops({
            creatures = G.name("units", detail.subject), percent = 5 * (level // (detail.tier + 1)),
        })
        if gainsHealth(detail.subject) then
            text ..= "\n" .. words.troopHealth({
                damage = damageBoost(detail.tier), health = Chance.percentage(extraHealth(10000, level)),
            })
        end
    elseif detail.ability == specialty.spell then
        local id = Signature.spell(detail.subject)
        if id < 0 then return end
        local hero = W.game:hero(e.id)
        local chance = if hero then Signature.nextCast(hero) else 0
        text ..= "\n\n" .. words.freeCast({frequency = Signature.interval(detail.subject, id), spell = G.name("spell", id)})
        if chance > 0 then text ..= " " .. words.nextCast({chance = chance}) end
    else
        local bonus = Signature.benefit(detail.ability, detail.subject, level)
        if not bonus then return end
        local description = bonusText(bonus)
        if not description then return end
        text ..= "\n\n" .. description
    end
    r.detail.text = text
end

return table.freeze({
    elementals = elementals, growth = growth, hardened = hardened, troops = troops,
    gifts = gift, describe = describe,
})
