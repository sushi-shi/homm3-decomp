--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Inventory = require("./relic_inventory")

local a, m, spell = C.item, C.creature, Inventory.spell
local keepSkeletons = bit32.lshift(1, Inventory.gift.skeletonWarriors)
local promotions = {
    { relic = a.deadMansBoots, unit = m.skeleton, upgrade = m.skeletonWarrior, undead = true },
    { relic = a.vampiresCowl, unit = m.vampire, upgrade = m.nosferatu, undead = true },
    { relic = a.amuletOfTheUndertaker, unit = m.zombie, upgrade = m.zombieLord, undead = true },
    { relic = a.centaursAxe, unit = m.centaur, upgrade = m.eliteCentaur, undead = false },
    { relic = a.shieldOfTheDwarvenLords, unit = m.dwarf, upgrade = m.battleDwarf, undead = false },
    { relic = a.breastplateOfPetrifiedWood, unit = m.treefolk, upgrade = m.briarTreefolk, undead = false },
    { relic = a.helmOfTheAlabasterUnicorn, unit = m.unicorn, upgrade = m.warUnicorn, undead = false },
}
local protections = {
    { relic = a.pendantOfDispassion, spell = spell.bloodLust },
    { relic = a.pendantOfSecondSight, spell = spell.airShield },
    { relic = a.pendantOfHoliness, spell = spell.bless },
    { relic = a.pendantOfFreeWill, spell = spell.toughSkin },
    { relic = a.pendantOfTotalRecall, spell = spell.precision },
    { relic = a.orbOfTheFirmament, spell = spell.protectionFromAir },
    { relic = a.orbOfSilt, spell = spell.protectionFromEarth },
    { relic = a.orbOfTempestuousFire, spell = spell.protectionFromFire },
    { relic = a.orbOfDrivingRain, spell = spell.protectionFromWater },
}
local diplomacy = { a.statesmansMedal, a.diplomatsRing, a.ambassadorsSash }
local conjuring = {
    { relic = a.collarOfConjuring, percent = 5 },
    { relic = a.ringOfConjuring, percent = 10 },
    { relic = a.capeOfConjuring, percent = 15 },
}

local function prices(_: E.Configuring, _r: E.ConfiguringResult)
    local life, death = W.game:artifact(a.pendantOfLife), W.game:artifact(a.pendantOfDeath)
    if life then life.price = 5000 end
    if death then death.price = 4000 end
end

-- The map has drawn its own treasures by the old classes. The new ones hold
-- for everything that comes later.
local classes: {[C.Quality]: {C.Item}} = {
    {a.ringOfLife},
    {a.vialOfLifeblood, a.pendantOfDispassion, a.pendantOfSecondSight, a.pendantOfFreeWill, a.pendantOfTotalRecall},
    {a.pendantOfLife, a.pendantOfDeath, a.pendantOfHoliness},
}
local function rarity(_: E.MapPrepared, _r: E.MapPreparedResult)
    local function classify(items: {C.Item}, quality: C.Quality)
        for _, id in ipairs(items) do
            local artifact = W.game:artifact(id)
            if artifact then artifact.quality = quality end
        end
    end
    classify(diplomacy, C.quality.treasure)
    for quality, items in ipairs(classes) do classify(items, quality) end
end

local function undeadBonus(): number
    return G.measure("power", 0, { high = 1000 })
end

local function regalia(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    local points = 0
    for _, id in ipairs(diplomacy) do
        if hero:equipped(id) > 0 then points += 1 end
    end
    if e.what == "diplomacy" then
        r.value = math.min(C.mastery.expert, r.value + points)
    elseif points == 3 then
        -- An army beyond counting stays beyond counting.
        -- bare number: these are strengths of an army
        r.value = if r.value < 0 then 2147483647 else math.min(2147483647, 3 * r.value)
    end
end

local function power(e: E.TroopStats, r: E.TroopStatsResult)
    local hero, creature = assert(e.hero), assert(e.creature)
    if creature:is(C.trait.undead) then
        if hero:equipped(a.pendantOfDeath) > 0 then
            local bonus = undeadBonus()
            r.attack += bonus
            r.defense += bonus
            r.speed += 1
        end
    elseif creature.living then
        if hero:equipped(a.pendantOfLife) > 0 then
            r.health += G.measure("health", 0, { rank = creature.tier, high = 1000000 })
        end
    elseif hero:equipped(a.sphereOfPermanence) > 0 then
        r.health += 10
    end
end

-- Pendants and orbs protect the hero's own side. The Orb of Vulnerability
-- weakens the living of the other one.
local function aura(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle, rounds = e.battle, G.measure("duration", 0, { high = 100 })
    if rounds == 0 then return end
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        if not hero then continue end
        local function lay(group: C.Side, id: C.Spell, livingOnly: boolean)
            for _, stack in ipairs(battle:stacks(group)) do
                if stack.alive and (not livingOnly or stack:is(C.trait.alive)) and stack:accepts(id, side) then
                    stack:affect(id, rounds, C.mastery.none)
                end
            end
        end
        for _, effect in ipairs(protections) do
            if hero:equipped(effect.relic) > 0 then lay(side, effect.spell, false) end
        end
        if hero:equipped(a.orbOfVulnerability) > 0 then lay(1 - side, spell.disease, true) end
    end
end

local function magic(e: E.SpellNumber, r: E.SpellNumberResult)
    local hero = assert(e.hero)
    local bonus = 0
    if hero:equipped(a.ringOfTheMagi) > 0 then
        bonus = 50
    else
        for _, piece in ipairs(conjuring) do
            if hero:equipped(piece.relic) > 0 then bonus += piece.percent end
        end
    end
    r.value = math.min(2147483647, r.value + e.base * bonus // 100)
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local text, append = T.enhanced_artifacts, Inventory.append
    for _, p in ipairs(promotions) do
        append(p.relic, text.upgrade({ from = G.name("units", p.unit), to = G.name("units", p.upgrade) }))
        if not p.undead then append(p.relic, text.forestSet()) end
    end
    for _, effect in ipairs(protections) do
        append(effect.relic, text.openingSpell({ spell = G.name("spell", effect.spell) }))
    end
    for _, piece in ipairs(conjuring) do
        append(piece.relic, text.spellDamage({ percent = piece.percent }))
    end
    append(a.cloakOfTheUndeadKing, text.undeadUpgrades())
    append(a.cloakOfTheUndeadKing, text.keepSkeletons())
    append(a.deadMansBoots, text.keepSkeletons())
    for _, id in ipairs(diplomacy) do append(id, text.diplomacy()) end
    append(a.pendantOfLife, text.pendantOfLife())
    append(a.pendantOfDeath, text.pendantOfDeath({ bonus = undeadBonus() }))
    append(a.sphereOfPermanence, text.sphereOfPermanence())
    append(a.orbOfVulnerability, text.orbOfVulnerability())
    append(a.ringOfTheMagi, text.ringOfTheMagi())
end

local function skeletons(e: E.Clicked, r: E.ClickedResult)
    for _, relic in ipairs({a.deadMansBoots, a.cloakOfTheUndeadKing}) do
        Inventory.toggle(e, r, relic, keepSkeletons, function(stop: boolean, description: string): string
            local text, args = T.enhanced_artifacts, {description = description}
            return if stop then text.stopUpgrades(args) else text.startUpgrades(args)
        end)
    end
end

local function promote(e: E.TurnStarted, _: E.TurnStartedResult)
    for _, hero in ipairs(Inventory.monday(e)) do
        local cloak = hero:equipped(a.cloakOfTheUndeadKing) > 0
        for _, p in ipairs(promotions) do
            if not (cloak and p.undead) and hero:equipped(p.relic) == 0 then continue end
            if p.unit == m.skeleton and Inventory.paused(hero, keepSkeletons) then continue end
            for _, troop in ipairs(hero.army.troops) do
                if troop.creature == p.unit then troop:become(p.upgrade) end
            end
        end
    end
    W.ui:refresh()
end

return table.freeze({
    prices = prices, rarity = rarity, regalia = regalia, power = power, aura = aura, magic = magic,
    describe = describe, skeletons = skeletons, promote = promote,
})
