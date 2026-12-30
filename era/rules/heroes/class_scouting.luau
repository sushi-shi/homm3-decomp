--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local A = require("./class_traits")
local Careers = require("./careers")
local unit, item, picture = C.creature, C.item, C.picture
local text = T.advanced_classes.adventure

-- What a step can bring. Some finds have several draws.
export type Find = number
local find = table.freeze({
    none = 0, spring = 1, gold = 2, supplies = 3, largeSupplies = 4, allies = 5, morale = 6, luck = 7, archive = 8,
    shortcut = 9, lookout = 10, firstPatrol = 11, secondPatrol = 12, lastPatrol = 13, mithril = 14, treasure = 15,
    spell = 16, moreAllies = 17, insight = 18,
})

-- What the rarest find improves, in the order of `Records.discovery`.
export type Improvement = number
local improvement = table.freeze({
    spellStrength = 1, spellDamage = 2, spellCriticalChance = 3, spellCriticalDamage = 4, physicalCriticalChance = 5,
    physicalCriticalDamage = 6,
})

-- Patrols, wanderers and the goblin crew draw from the same live roster:
-- all creatures that wander the map and are weaker than a Blood Dragon.
local function wanderer(): C.Creature
    local dragon = W.game:creature(unit.bloodDragon)
    local ceiling = if dragon then dragon.fightValue else 0
    local found: {C.Creature} = {}
    for id = 0, unit.last do
        local excluded = (unit.notUsed1 <= id and id <= unit.notUsed4 and id % 2 == 0)
            or (unit.emissaryOfWar <= id and id <= unit.emissaryOfLore)
            or (unit.paladinA <= id and id <= unit.astralSpiritD)
        local one = if excluded then nil else W.game:creature(id)
        if one and one.tier >= 1 and one.tier <= 7 and one.bandHigh > 0 and one.fightValue > 0
            and one.fightValue < ceiling then
            table.insert(found, id)
        end
    end
    return if #found == 0 then unit.none else found[G.roll(1, #found)]
end

local function strays(hero: W.Hero, human: boolean): C.Creature
    if hero.id == C.hero.fion and G.roll(1, 3) < 3 then
        return G.roll(unit.hellHound, unit.cerberus)
    elseif hero.id == C.hero.gundula and G.roll(1, 3) < 3 then
        return G.roll(unit.goblin, unit.ancientBehemoth)
    elseif not human or G.roll(1, 3) == 1 then
        local troops = hero.army.troops
        local id = if #troops > 0 then troops[G.roll(1, #troops)].creature
            else hero.profession // 2 * 14 + G.roll(0, 13)
        if id == unit.notUsed1 or id == unit.notUsed2 then return unit.stormElemental end
        if id >= 0 then return id end
    end
    return wanderer()
end

-- Tells the owner of a find. Computer heroes find things in silence.
type Tell = (words: string, kind: C.Picture?, number: number?) -> ()

local function recruit(hero: W.Hero, human: boolean, tell: Tell)
    local id = strays(hero, human)
    if id < 0 or id >= unit.count then return end
    local extra = G.roll(0, 2)
    local found = W.game:creature(id)
    if not found then return end
    local count = found.growth + extra
    -- Early allies keep the weekly growth of the creature first drawn.
    local day = W.game.day
    if (day < 30 and id >= unit.azureDragon and id <= unit.rustDragon) or (day < 20 and found.tier == 7) then
        id = unit.sharpshooter
    elseif day < 8 and found.tier == 6 then
        id = unit.halfling
    end
    local ally = W.game:creature(id)
    if not ally then return end
    local troops = if count == 1 then ally.name else ally.plural
    tell(text.scoutAllies({hero = hero.name, count = count, troops = troops}))
    if count > 0 then hero:offerTroops(id, count) end
end

local function patrol(hero: W.Hero, pictures: {number})
    local id = wanderer()
    local found = if id >= 0 then W.game:creature(id) else nil
    if not found then return end
    local group = id % 14
    local scale = if group < 5 then G.roll(7, 9)
        elseif group < 10 then G.roll(4, 6)
        elseif group < 12 then G.roll(2, 3)
        else G.roll(1, 2)
    local size = A.amount(hero.level * hero:primary(C.primary.attack) * scale // 3, 1000000)
    if size < 50 then size = G.roll(25, 75) end
    local troops = if size == 1 then found.name else found.plural
    if not W.ui:ask(text.scoutPatrol({hero = hero.name, count = size, troops = troops}),
        {pictures[1], pictures[2], picture.monster, id}) then return end
    if not hero:fight(id, size) then return end
    local stat = G.roll(0, 4) - 1
    if stat >= 0 and hero:primaryRoom(stat) >= 1 then
        W.ui:message(text.patrolLesson({hero = hero.name}), {picture.primarySkillAttack + stat, 1})
        hero:improve(stat, 1)
    end
end

local function treasure(hero: W.Hero, tell: Tell)
    local quality = if G.roll(0, 2) == 2 then C.quality.minor else C.quality.treasure
    -- A draw consumes a place in the map's artifact pool.
    local id = if hero.packRoom > 0 then W.game:drawArtifact(quality) else nil
    if id and hero:stow(id) then tell(text.scoutTreasure({hero = hero.name}), picture.artifact, id) end
end

local function study(hero: W.Hero, tell: Tell)
    if not hero.book then return end
    local spells: {W.Spell} = {}
    for id = 0, C.spell.lastCombatSpell do
        local spell = W.game:spell(id)
        if spell and spell.level >= 1 and spell.level <= 4 and not spell.banned and not hero:knows(id) then
            table.insert(spells, spell)
        end
    end
    if #spells == 0 then return end
    -- A spell beyond the hero's Wisdom still consumes the draw.
    local spell = spells[G.roll(1, #spells)]
    if spell.level > hero:skill(C.skill.wisdom) + 2 then return end
    tell(text.scoutSpell({hero = hero.name}), picture.spell, spell.id)
    hero:teach(spell.id)
end

local insights = {
    text.improveSpellStrength, text.improveSpellDamage, text.improveSpellCriticalChance,
    text.improveSpellCriticalDamage, text.improvePhysicalCriticalChance, text.improvePhysicalCriticalDamage,
}

local function insight(hero: W.Hero, tell: Tell)
    local reward: Improvement = G.roll(improvement.spellStrength, improvement.physicalCriticalDamage)
    local field = Careers.discoveries[reward - 1]
    local known = field:get(hero)
    tell(insights[reward]({hero = hero.name}))
    field:set(hero, math.min(1000, known + (if reward == improvement.spellCriticalChance
        or reward == improvement.physicalCriticalChance then 1 else 2)))
end

local thresholds = {925, 875, 825, 725, 650}

local function scout(e: E.Stepping, _: E.SteppingResult)
    local hero, here, ahead = e.hero, e.here, e.ahead
    if not hero or not here or not ahead then return end
    local owner = hero.owner
    if not owner then return end
    local human = owner.human
    local travel = 0
    for _, id in ipairs(A.sets.Traveler.items) do
        if hero:wears(id) then travel += 1 end
    end
    local traveler = travel >= 2
    local pendant = hero:wears(item.pendantOfSecondSight)
    local skilled = hero:rank(C.skill.scouting)
    local rank = math.max(skilled, if traveler or pendant then 1 else 0)
    if rank == 0 then return end
    local special = hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == C.skill.scouting
    local own = if special then 1 else 0
    if human then owner:reveal(ahead, 5 + rank) end
    local limit: C.Amount = thresholds[rank] - own * (75 + 4 * hero.level)
    if traveler then limit -= 100 end
    if pendant then limit -= 75 end
    limit = math.max(100, limit)
    if Careers.scoutLimit:get(hero) ~= limit then Careers.scoutLimit:set(hero, limit) end
    if ahead.blocked or ahead.entrance then return end

    local n: Find = G.roll(0, limit)
    if n == 0 or n > find.insight then return end
    if n == find.insight then
        local lenses = 0
        for _, piece in ipairs(hero.worn) do
            local id = piece.artifact
            if id == item.speculum or id == item.spyglass then lenses += 1 end
        end
        if lenses < G.roll(1, 4) then return end
    end
    if (n == find.treasure or n == find.spell) and A.chance(50) then n = find.allies end

    local pictures = {picture.secondarySkill,
        3 * C.skill.scouting + 2 + math.clamp(skilled, C.mastery.basic, C.mastery.expert)}
    local function tell(words: string, kind: C.Picture?, number: number?)
        if not human then return end
        if kind and number then
            W.ui:message(words, {pictures[1], pictures[2], kind, number})
        else
            W.ui:message(words, pictures)
        end
    end
    local name = {hero = hero.name}
    if n == find.spring then
        local mana = G.roll(10, 20) + own * 5
        tell(text.scoutSpring(name), picture.mana, mana)
        hero.mana = math.min(32767, hero.mana + mana)
    elseif n == find.gold then
        local gold = G.roll(1, hero.level + 1) * 200 + 500 + G.roll(0, 1000) + 1000 * own
        tell(text.scoutGold(name), picture.gold, gold)
        owner:give(C.resource.gold, gold)
        Careers.scoutingGold:set(hero, Careers.scoutingGold:get(hero) + gold)
    elseif n == find.supplies or n == find.largeSupplies then
        local kind = G.roll(C.resource.wood, C.resource.gems)
        local quantity = (if n == find.supplies then G.roll(1, 4) else G.roll(3, 8)) + 2 * own
        if kind == C.resource.wood or kind == C.resource.ore then quantity = quantity * 3 // 2 end
        tell(text.scoutSupplies(name), kind, quantity)
        owner:give(kind, quantity)
    elseif n == find.allies or n == find.moreAllies then
        recruit(hero, human, tell)
    elseif n == find.morale then
        tell(text.scoutOmen(name), picture.goodMorale, 1)
        hero.moraleBonus = math.min(127, hero.moraleBonus + 1)
    elseif n == find.luck then
        tell(text.scoutOmen(name), picture.goodLuck, 1)
        hero.luckBonus = math.min(127, hero.luckBonus + 1)
    elseif n == find.archive then
        local xp = 150 * hero.level + G.roll(0, 500)
        if special then xp += G.roll(0, 1000) end
        for _, level in ipairs({15, 22, 42, 50}) do
            if hero.level > level then xp *= 2 end
        end
        xp = math.min(xp, 1000000)
        tell(text.scoutArchive(name), picture.experience, xp)
        hero:addExperience(xp)
    elseif n == find.shortcut then
        tell(text.scoutShortcut(name), picture.buildingTt0, C.building.extra0)
        hero.movement += 400
    elseif n == find.lookout then
        if not human then return end
        tell(text.scoutLookout(name), picture.buildingTt2, C.building.extra0)
        owner:reveal(here, 10 + 3 * math.min(C.mastery.expert, rank) + 3 * own)
    elseif n >= find.firstPatrol and n <= find.lastPatrol then
        if not human or ahead.water then return end
        patrol(hero, pictures)
    elseif n == find.mithril then
        if not W.game.rules.mithril then return end
        tell(text.scoutMithril(name), picture.mithril, 1 + own)
        owner:give(C.resource.mithril, 1 + own)
    elseif n == find.treasure then
        treasure(hero, tell)
    elseif n == find.spell then
        study(hero, tell)
    else
        insight(hero, tell)
    end
    if human then W.ui:refresh() end
end

return table.freeze({scout = scout, wanderer = wanderer})
