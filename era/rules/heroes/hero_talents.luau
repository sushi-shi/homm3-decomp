--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Chance = require("../api/numbers")
local specialty = require("./hero_armies").specialty
local spell = require("./hero_spells").id
local unit, skill = C.creature, C.skill

local function policy(_: E.FactionSetup, r: E.FactionSetupResult)
    r.options.specialty = true
end

-- Leave campaign heroes' fixed bonuses alone. Only the five elemental
-- specialties switch to a bonus that grows with the hero.
local function elementals(e: E.Champion, r: E.ChampionResult)
    local kind = if r.kind < 0 then e.ability else r.kind
    if kind ~= specialty.fixedTroops then return end
    local id = if r.kind < 0 then e.subject else r.target
    if id ~= unit.fireElemental and id ~= unit.waterElemental and id ~= unit.earthElemental
        and id ~= unit.psychicElemental and id ~= unit.airElemental then return end
    r.kind = specialty.troops
    r.target = id
    r.attack = 0
    r.defense = 0
    r.damage = 0
    r.afterMap = false
    r.detail = T.creature_specialists.elemental()
end

local function attackPoints(level: number): number
    return G.measure("power", 0, {level = level, high = level})
end

local function growth(e: E.CreatureSpecialty, r: E.CreatureSpecialtyResult)
    -- Exactly one point per level. Defense gets what Attack leaves.
    local points = math.max(0, e.level)
    r.replace = true
    r.attack = attackPoints(points)
    r.defense = points - r.attack
    r.speed = if e.machine then 0 else 1
end

local function troops(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "specialty" or e.ability ~= specialty.troops then return end
    local attack = attackPoints(5)
    local bonus = {attack = attack, defense = 5 - attack}
    local text = T.creature_specialists
    r.text = if e.subject == unit.ballista then text.ballista(bonus) else text.troops(bonus)
end

local function signature(e: E.Specialist): number
    -- Walls, resurrection and area spells can lack a single safe target.
    -- Each has a paired effect for automatic casts.
    local id = e.subject
    if id == spell.fireWall then return spell.shield end
    if id == spell.fireball or id == spell.inferno then return spell.fireShield end
    if id == spell.precision then return spell.airShield end
    if id == spell.resurrection or id == spell.animateDead then return spell.slow end
    if id == spell.deathRipple then return spell.magicArrow end
    if id < spell.quicksand or id > spell.summonAir then return -1 end
    if e.damage and (e.spellLevel > 2 or e.anyHex) then return spell.magicArrow end
    if e.anyHex or id == spell.sacrifice or id == spell.teleport or id >= spell.removeObstacle then
        return spell.slow
    end
    return id
end

local function damageBoost(tier: number): number
    return G.measure("power", 0, {rank = tier + 1, high = 1000})
end

local function extraHealth(hp: number, level: number): number
    return G.measure("health", hp, {level = level, high = 1000000})
end

local function troopRules(): boolean
    return G.enabled("creature_specialists") or (G.provider("careers") ~= nil)
end

local function gainsHealth(id: number): boolean
    return id ~= unit.skeleton and id ~= unit.vampire
end

local function commandersActive(): boolean
    return G.enabled("commanders") or G.enabled("hire_commanders") or G.enabled("commander_class")
        or G.enabled("enhanced_commanders") or G.enabled("officers")
end

local shoot, stare, fly = 2 ^ 4, 2 ^ 12, 2 ^ 14
type Bonus = {kind: "commander", mask: number}
    | {kind: "opening", spell: number, hostile: boolean}
    | {kind: "mana", amount: number}
    | {kind: "drain", amount: number}
    | {kind: "flight"}

-- The battle and the hero sheet use the same specialty bonus.
local function benefit(ability: number, subject: number, level: number): Bonus?
    if ability == specialty.troops and subject == unit.ballista then
        return {kind = "commander", mask = shoot}
    end
    if ability ~= specialty.secondary then return nil end
    if subject == skill.navigation then
        return {kind = "commander", mask = fly}
    elseif subject == skill.intelligence then
        return {kind = "commander", mask = stare}
    elseif subject == skill.mysticism or subject == skill.resistance then
        local amount = G.measure("reward", 0, {level = level, high = 1000})
        if subject == skill.mysticism then return {kind = "mana", amount = amount} end
        return {kind = "drain", amount = amount}
    elseif subject == skill.eagleEye then
        return {kind = "flight"}
    elseif subject == skill.archery then
        return {kind = "opening", spell = spell.precision, hostile = false}
    elseif subject == skill.firstAid then
        return {kind = "opening", spell = spell.stoneSkin, hostile = false}
    elseif subject == skill.sorcery then
        return {kind = "opening", spell = spell.misfortune, hostile = true}
    elseif subject == skill.fireMagic then
        return {kind = "opening", spell = spell.curse, hostile = true}
    end
    return nil
end

local function talent(e: E.Specialist, r: E.SpecialistResult)
    local level = math.max(1, e.level)
    if e.ability == specialty.spell then
        r.spell = signature(e)
    elseif e.ability == specialty.troops and e.subject ~= unit.ballista then
        if not troopRules() and gainsHealth(e.subject) and e.tier >= 0 then
            r.damage = damageBoost(e.tier)
            r.hp = extraHealth(e.hp, level)
        end
    else
        local bonus = benefit(e.ability, e.subject, level)
        if not bonus then return end
        if bonus.kind == "opening" then
            r.opening = bonus.spell
            r.openingPower = 5
            r.openingRank = 3
            if bonus.hostile then r.hostile = true end
        elseif bonus.kind == "commander" then
            r.commander = bonus.mask
        elseif bonus.kind == "flight" then
            r.flyingTiers = 2
        elseif bonus.kind == "mana" then
            r.mana = bonus.amount
        elseif bonus.kind == "drain" then
            r.drain = bonus.amount
        end
    end
end

local function frequency(e: E.AutomaticSpell, r: E.AutomaticSpellResult)
    if e.step == "turn" then
        -- Every miss improves the odds. A successful turn starts the
        -- interval over and draws one of the eligible targets at random.
        r.cast = e.roll == 1
        r.remaining = if r.cast then e.interval else e.remaining - 1
        r.target = -1
        return
    end
    local turns = 5 * e.level
    if e.spell == spell.magicArrow then
        turns = if e.original == e.spell then 9 else 14
    elseif e.damage then
        turns += 3
    elseif e.level > 1 then
        turns -= e.level
    end
    r.interval = 2 * math.clamp(turns, 7, 25)
    r.side = if e.damage or e.hostile then "enemy" else "own"
    r.skipDisabled = r.side == "enemy"
end

local function bonusText(bonus: Bonus): string?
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
        if bonus.mask == shoot then return words.commanderShoots() end
        if bonus.mask == fly then return words.commanderFlies() end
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
    elseif detail.ability == specialty.spell and detail.frequency > 0 then
        text ..= "\n\n" .. words.freeCast({frequency = detail.frequency, spell = G.name("spell", detail.spell)})
        if detail.chance > 0 then text ..= " " .. words.nextCast({chance = detail.chance}) end
    else
        local bonus = benefit(detail.ability, detail.subject, level)
        if not bonus then return end
        local description = bonusText(bonus)
        if not description then return end
        text ..= "\n\n" .. description
    end
    r.detail.text = text
end

return table.freeze({
    policy = policy, elementals = elementals, growth = growth, troops = troops,
    talent = talent, frequency = frequency, describe = describe,
})
