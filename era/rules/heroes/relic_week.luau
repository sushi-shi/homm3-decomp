--!strict
-- What worn relics do on the first morning of a week: gifts first, then the
-- trades that cost the relic, and last the Ogres who want their shield back.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Inventory = require("./relic_inventory")
local Gifts = require("./relic_gifts")
local Roster = require("./companion_roster")

local a, m, spell, trait = C.item, C.creature, Inventory.spell, C.trait
local game, ui = W.game, W.ui
local text = T.artifact_boost
local maxStack = 2147483647

local function worn(hero: W.Hero, id: C.Item): boolean
    return hero:equipped(id) > 0
end

-- The price of a trade is the worn copy.
local function trade(hero: W.Hero, relic: C.Item, question: string): boolean
    if not ui:ask(question, {C.picture.artifact, relic}) then return false end
    for _, piece in ipairs(hero.worn) do
        if piece.artifact == relic then return piece:remove() end
    end
    return false
end

local ranged = {
    [m.lightCrossbowman] = m.heavyCrossbowman, [m.woodElf] = m.grandElf, [m.apprenticeGremlin] = m.masterGremlin,
    [m.gog] = m.magog, [m.beholder] = m.evilEye, [m.orc] = m.orcChieftain,
    [m.primitiveLizardman] = m.advancedLizardman, [m.airElemental] = m.stormElemental,
}

local function graduate(unit: C.Creature, sight: boolean, will: boolean, doubled: boolean): C.Creature?
    if sight and ranged[unit] then return ranged[unit] end
    if will then
        if unit == m.peasant then return m.rogue end
        if unit == m.goldGolem then return m.diamondGolem end
        if unit == m.ironGolem then return if doubled then m.diamondGolem else m.goldGolem end
        if unit == m.stoneGolem then return if doubled then m.goldGolem else m.ironGolem end
    end
    return nil
end

local function train(hero: W.Hero, factor: number)
    local sight, will = worn(hero, a.pendantOfSecondSight), worn(hero, a.pendantOfFreeWill)
    if not sight and not will then return end
    for _, troop in ipairs(hero.army.troops) do
        local upgrade = graduate(troop.creature, sight, will, factor == 2)
        if upgrade then troop:become(upgrade) end
    end
end

local holy = {
    { spell = spell.sacredBreath, wisdom = C.mastery.basic }, { spell = spell.cure, wisdom = C.mastery.none },
    { spell = spell.resurrection, wisdom = C.mastery.advanced }, { spell = spell.bless, wisdom = C.mastery.none },
    { spell = spell.prayer, wisdom = C.mastery.advanced },
}
local function pray(hero: W.Hero)
    if not worn(hero, a.pendantOfHoliness) or not hero.book then return end
    local pool: {C.Spell} = {}
    for _, lesson in ipairs(holy) do
        if not hero:knows(lesson.spell) and hero:skill(C.skill.wisdom) >= lesson.wisdom then
            table.insert(pool, lesson.spell)
        end
    end
    if #pool > 0 then hero:teach(pool[G.roll(1, #pool)]) end
end

local function march(hero: W.Hero, factor: number)
    if not worn(hero, a.bootsOfPolarity) then return end
    local movement = math.min(Gifts.movement() * factor, maxStack - math.max(0, hero.movement))
    if movement > 0 and trade(hero, a.bootsOfPolarity, text.tradeBoots({ movement = movement })) then
        hero.movement += movement
    end
end

local function study(hero: W.Hero)
    if not worn(hero, a.garnitureOfInterference) then return end
    local pool: {C.Skill} = {}
    for id = C.skill.schoolOfFireMagic, C.skill.schoolOfEarthMagic do
        local rank = hero:skill(id)
        if rank < C.mastery.expert and (rank > C.mastery.none or hero.freeSkills > 0) then table.insert(pool, id) end
    end
    if #pool == 0 then return end
    local lesson = pool[G.roll(1, #pool)]
    if trade(hero, a.garnitureOfInterference, text.tradeGarniture({ skill = G.name("skill", lesson) })) then
        hero:setSkill(lesson, hero:skill(lesson) + 1)
    end
end

local function enlist(hero: W.Hero, factor: number)
    if not worn(hero, a.diplomatsRing) then return end
    local recruits: {W.Troop} = {}
    for _, troop in ipairs(hero.army.troops) do
        local creature = game:creature(troop.creature)
        if creature and creature.tier == 1 and troop.count < maxStack then table.insert(recruits, troop) end
    end
    if #recruits == 0 or not trade(hero, a.diplomatsRing, text.tradeRing()) then return end
    for _, troop in ipairs(recruits) do
        troop.count += math.min(maxStack - troop.count, math.min(troop.count, Gifts.allowance()) * factor)
    end
end

-- Every creature of the kind learns it, those of an enemy too.
local function inspire(hero: W.Hero)
    if not worn(hero, a.orbOfInhibition) then return end
    local pool: {W.Creature} = {}
    for _, troop in ipairs(hero.army.troops) do
        local creature = game:creature(troop.creature)
        if creature and Roster.eligible(creature.id)
            and not (creature:is(trait.twoAttacks) and creature:is(trait.freeAttack)) then
            table.insert(pool, creature)
        end
    end
    if #pool == 0 then return end
    local creature = pool[G.roll(1, #pool)]
    local twice = creature:is(trait.freeAttack)
        or (not creature:is(trait.twoAttacks) and G.roll(0, 1) == 1)
    local args = { units = creature.plural }
    if trade(hero, a.orbOfInhibition, if twice then text.tradeDoubleStrike(args) else text.tradeFreeAttack(args)) then
        creature:grant(if twice then trait.twoAttacks else trait.freeAttack, true)
    end
end

local function serve(hero: W.Hero, player: W.Player)
    local factor: C.Amount = if worn(hero, a.surcoatOfCounterpoise) then 2 else 1
    local here = hero.square
    Gifts.recruit(hero, factor)
    if worn(hero, a.deadMansBoots) and hero.packRoom > 0 and hero:packed(a.deadMansBoots) == 0 then
        hero:stow(a.deadMansBoots)
    end
    local pay = Gifts.earnings(hero, player, factor)
    if pay > 0 then player:give(C.resource.gold, pay) end
    if here and worn(hero, a.stoicWatchman) then player:reveal(here, if factor == 2 then 42 else 30) end
    train(hero, factor)
    pray(hero)
    if player.present then
        march(hero, factor)
        study(hero)
        enlist(hero, factor)
        inspire(hero)
        ui:refresh()
    end
    if here and worn(hero, a.targOfTheRampagingOgre) then
        local count = 30 * factor
        ui:message(text.ogresArrive({ count = count }))
        hero:fight(m.ogre, count)
    end
end

local function powers(e: E.TurnStarted, _: E.TurnStartedResult)
    for _, hero in ipairs(Inventory.monday(e)) do
        -- A fight can cost one of the next heroes.
        if e.player and hero.owner == e.player then serve(hero, e.player) end
    end
end

return table.freeze({ powers = powers })
