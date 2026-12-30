--!strict
-- What the hero screen of the advanced classes tells about a specialty, luck,
-- mana, Diplomacy and the sets of artifacts.
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local A = require("./class_traits")
local D = require("./class_adventure")
local Facts = require("./class_facts")
local Magic = require("./class_magic")
local Mornings = require("./class_mornings")
local Skills = require("./career_skills")
local Kinds = require("./skill_kinds")

-- "picture" is a pair as in `ui:message`, empty for none.
type Detail = {read text: string, read picture: {number}}
local rampart, grail = C.faction.rampart, C.building.holyGrail

local function skillSpecialty(hero: W.Hero): Detail?
    local training = T.advanced_classes.training
    local h, id = Facts.leader(hero), hero.specialtySubject
    local level = h.level
    local base = A.rankValue(id, h.career.skills[id])
    if id == C.skill.necromancy then base = base // 2 end
    local gain = A.percent(base, level * (if id == C.skill.estates then 5 else 3))
    local text = "{" .. hero.name .. " - " .. A.lessonName(id) .. "}\n" .. A.curves[id].effect
    if id == C.skill.scouting then
        text ..= "\n" .. training.scouting({bonus = 4 * level + 75})
    elseif id == C.skill.diplomacy then
        local terms = D.appeal(h)
        text ..= "\n" .. training.diplomacy({chance = terms.probability, recruits = terms.extra + 2})
    elseif id == C.skill.navigation then
        text ..= "\n" .. training.recruitment({bonus = 3 * level})
    elseif id == C.skill.mysticism then
        text ..= "\n" .. training.empower()
    elseif id == C.skill.luck then
        text ..= "\n" .. training.luckyBlow({damage = 10 + level})
    elseif id == C.skill.sorcery or Kinds.school(id) then
        text ..= "\n" .. training.regainCast({chance = math.min(level + 9, 100)})
    elseif gain ~= 0 then
        text ..= "\n" .. training.specialtyBonus({bonus = gain})
    end
    return {text = text, picture = {C.picture.secondarySkill, N.skillPicture(id, C.mastery.expert)}}
end

local function creatureSpecialty(hero: W.Hero): Detail?
    local training = T.advanced_classes.training
    local h, id = Facts.leader(hero), hero.specialtySubject
    if id == C.creature.ballista then
        local text = if h.hero == C.hero.arlach then training.machineEfficiency({bonus = h.level + 14})
            else training.ballistaShots({shots = 1 + math.min(5, h.level // 20)})
        return {text = text, picture = {C.picture.secondarySkill, N.skillPicture(C.skill.battlefieldBallistics, C.mastery.expert)}}
    elseif G.enabled("creature_specialists") then
        return nil
    else
        local kind = W.game:creature(id)
        if not kind then return nil end
        local text = G.name("units", id) .. "\n"
        if id == C.creature.firebird then
            text ..= "Health +" .. tostring(math.max(0, h.level * 2 - 52))
        else
            local t = A.specialist(h.level, kind.tier - 1, kind.attack, kind.defense)
            text ..= "Attack +" .. tostring(t.attack) .. ", Defense +" .. tostring(t.defense)
                .. ", damage +" .. tostring(t.damage) .. ", health +" .. tostring(t.health) .. "%, speed +1."
        end
        return {text = text, picture = {C.picture.monster, id}}
    end
end

-- The spells whose specialist casts again in a battle, and once more for so
-- many levels.
local castIntervals: {[C.Spell]: C.Amount} = {
    [C.spell.fireWall] = 10, [C.spell.magicBolt] = 7, [C.spell.iceRay] = 8, [C.spell.lightningBolt] = 10,
    [C.spell.decay] = 16, [C.spell.chainLightning] = 15, [C.spell.frostRing] = 10, [C.spell.spontaneousCombustion] = 10,
    [C.spell.fireblast] = 13, [C.spell.meteorShower] = 12, [C.spell.deathRipple] = 15,
}

local function spellSpecialty(hero: W.Hero): Detail?
    local training = T.advanced_classes.training
    local h, id = Facts.leader(hero), hero.specialtySubject
    local level = h.level
    local text = "{" .. G.name("spell", id) .. "}"
    local gain = Magic.specialtyEffect(h, id)
    if gain ~= 0 then
        text ..= "\n" .. training.spellEffect({bonus = gain})
    elseif id == C.spell.resurrection or id == C.spell.animateDead then
        text ..= "\n" .. training.recoveredHealth({health = 20 * (level + h.primary[C.primary.power])})
    elseif id == C.spell.titansLightningBolt then
        text ..= "\n" .. training.criticalStrike()
    elseif h.hero == C.hero.alamar or h.hero == C.hero.thunar then
        text ..= "\n" .. training.summonedHealth({bonus = 22 + 3 * level})
    elseif id == C.spell.cure and h.hero == C.hero.clova then
        text ..= "\n" .. (if level >= 50 then training.quadrupleHealing() else training.doubleHealing())
    elseif id == C.spell.identify and A.oneOf(h.hero, {C.hero.lordHaart, C.hero.torosar, C.hero.vey, C.hero.pasis}) then
        text = training.commanderSkills({hero = hero.name})
    elseif castIntervals[id] then
        local interval = castIntervals[id]
        text ..= "\n" .. training.extraCasts({casts = level // interval, levels = interval})
    else
        return nil
    end
    return {text = text, picture = {C.picture.spell, id}}
end

local function specialty(hero: W.Hero): Detail?
    local kind = hero.specialty
    if kind == C.specialty.secondarySkill then return skillSpecialty(hero) end
    if kind == C.specialty.creature then return creatureSpecialty(hero) end
    if kind == C.specialty.resource then
        return {text = T.advanced_classes.training.production({hero = hero.name, bonus = 1 + hero.level // 10}), picture = {}}
    end
    return if kind == C.specialty.spell then spellSpecialty(hero) else nil
end

local function luck(hero: W.Hero): Detail
    local training, h = T.advanced_classes.training, Facts.leader(hero)
    local rank = h.career.skills[C.skill.luck]
    local luck = rank + hero.luckBonus
    if h.worn[C.item.pendantOfCourage] then luck += 3 end
    for _, town in ipairs(W.game.towns) do
        if town.owner and town.owner == hero.owner and town.faction == rampart and town:built(grail) then
            luck += 2
            break
        end
    end
    for _, id in ipairs(A.sets.Fortune.items) do luck += hero:equipped(id) end
    local odds = Magic.fortune(luck, rank, h.specialty == C.skill.luck, h.level, A.count(A.sets.Fortune, h.worn) == 4)
    return {
        text = if luck < 0 then training.badLuck({luck = luck, chance = odds.chance})
            else training.goodLuck({luck = luck, chance = odds.chance, damage = odds.power}),
        picture = {if luck > 0 then C.picture.goodLuck elseif luck < 0 then C.picture.badLuck else C.picture.neutralLuck, 0},
    }
end

local function mana(hero: W.Hero): Detail
    return {text = T.advanced_classes.training.dailyMana({hero = hero.name, mana = Skills.dailyMana(hero)}), picture = {}}
end

-- What the troops of an Explorer have gained by themselves.
local function gathered(hero: W.Hero): Detail?
    local career = A.following(hero)
    if career.path ~= A.path.explorer or career.level ~= C.mastery.grandmaster then return nil end
    local text = T.advanced_classes.career.weeklyGrowth()
    for tier = 1, 7 do text ..= "\nTier " .. tostring(tier) .. "   " .. tostring(Mornings.gathered(hero, tier)) end
    return {text = text, picture = {}}
end

local function diplomacy(hero: W.Hero): Detail?
    if hero:rank(C.skill.diplomacy) == 0 then return nil end
    local terms = D.appeal(Facts.leader(hero))
    return {
        text = T.advanced_classes.training.recruitOffer({
            chance = terms.probability, troops = terms.extra + 2, cost = D.diplomacyPrice() * terms.rate // 100,
        }),
        picture = {},
    }
end

local pages = {specialty = specialty, luck = luck, mana = mana, gathered = gathered, diplomacy = diplomacy}
export type Page = "specialty" | "luck" | "mana" | "gathered" | "diplomacy"
local function show(hero: W.Hero, page: Page, popup: boolean): boolean
    local detail = pages[page](hero)
    if not detail then return false end
    if popup then W.ui:popup(detail.text, detail.picture) else W.ui:message(detail.text, detail.picture) end
    return true
end

-- The same words wherever else the game tells of a specialty.
local function note(e: E.HeroText, r: E.HeroTextResult)
    local detail = specialty(e.hero)
    if detail then r.text = detail.text end
end

-- The box of an artifact lists the other pieces of its set or combination.
local function artifact(e: E.Describing, r: E.DescribingResult)
    local hero, item = e.hero, W.game:artifact(e.id)
    if not hero or not item then return end
    local text = T.advanced_classes.training
    local function list(pieces: {number})
        for _, id in ipairs(pieces) do
            local name = G.name("artifact", id)
            if hero:equipped(id) > 0 then name = text.wornPiece({artifact = name})
            elseif hero:packed(id) > 0 then name = text.packedPiece({artifact = name}) end
            r.text ..= "\n" .. name
        end
    end
    for _, set in ipairs(A.collections) do
        if table.find(set.items, e.id) then
            r.text ..= "\n\n{" .. set.name .. "}"
            list(set.items)
            return
        end
    end
    local whole = W.game:artifact(item.whole)
    if whole then
        if not string.find(r.text, whole.name, 1, true) then r.text ..= "\n\n{" .. whole.name .. "}" end
        list(whole.parts)
    end
end

return table.freeze({show = show, note = note, artifact = artifact})
