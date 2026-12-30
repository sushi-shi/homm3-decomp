--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Policy = require("./roster_policy")
local Origins = require("../heroes/hero_origins")

local unit, skill = C.creature, C.skill
local text = T.rebalanced_heroes

-- A portrait and the hero it describes use the same specialty.
type Talent = {
    kind: C.Specialty, target: number, title: string, detail: string,
    attack: number?, defense: number?, damage: number?, alternate: C.Creature?, upgrade: C.Creature?,
}

local function apply(hero: C.Hero, talent: Talent)
    local rules = W.game.rules
    if not rules:specialty(hero, talent.kind, talent.target, talent.alternate or unit.none, talent.upgrade or unit.none,
        talent.attack or 0, talent.defense or 0, talent.damage or 0) then return end
    rules:specialtyText(hero, talent.title, talent.detail)
    rules:specialtyPicture(hero, C.specialtyPicture.none)
end

local function specialty(id: C.Skill): Talent
    local name = G.name("skill", id)
    return {kind = C.specialty.secondarySkill, target = id, title = name, detail = text.skillBonus({skill = name})}
end

local function fixed(id: C.Creature, attack: C.Amount, defense: C.Amount, damage: C.Amount): Talent
    local name = G.name("units", id)
    return {
        kind = C.specialty.creatureUniversal, target = id, title = name,
        attack = attack, defense = defense, damage = damage,
        detail = text.troopBonus({troops = name, attack = attack, defense = defense, damage = damage}),
    }
end

local function training(id: C.Creature, upgrade: C.Creature, other: C.Creature?): Talent
    local from, to = G.name("units", id), G.name("units", upgrade)
    local detail = if other then text.jointTraining({first = from, second = G.name("units", other), to = to})
        else text.training({from = from, to = to})
    return {kind = C.specialty.creatureUpgrade, target = id, alternate = other or id, upgrade = upgrade, title = to, detail = detail}
end

local function ability(hero: C.Hero): Talent?
    if G.enabled("specialization") and hero ~= C.hero.thant then return nil end
    if Policy.neutralTown() and Origins.professionOf(hero) == C.profession.planeswalker then return nil end
    if hero == C.hero.ufretin then return training(unit.dwarf, unit.battleDwarf)
    elseif hero == C.hero.clancy then return fixed(unit.unicorn, 3, 2, 1)
    elseif hero == C.hero.rugard then return training(unit.obsidianGargoyle, unit.ironGolem, unit.stoneGolem)
    elseif hero == C.hero.fafner then return fixed(unit.nagaSentinel, 3, 1, 1)
    elseif hero == C.hero.aragorn then return fixed(unit.efreet, 3, 3, 0)
    elseif hero == C.hero.nymus then return fixed(unit.pitFiend, 2, 3, 1)
    elseif hero == C.hero.straker then return training(unit.zombie, unit.zombieLord)
    elseif hero == C.hero.vokial then return fixed(unit.vampire, 2, 2, 0)
    elseif hero == C.hero.charna then return fixed(unit.wight, 3, 3, 3)
    elseif hero == C.hero.skullreaver then return fixed(unit.blackKnight, 3, 3, 0)
    elseif hero == C.hero.thant then return training(unit.skeleton, unit.skeletonWarrior)
    elseif hero == C.hero.xsi then return training(unit.lich, unit.powerLich)
    elseif hero == C.hero.synca then return fixed(unit.manticore, 1, 3, 1)
    elseif hero == C.hero.yog then return training(unit.ogreMage, unit.cyclopsLord, unit.cyclops)
    elseif hero == C.hero.shiva then return fixed(unit.roc, 1, 3, 1)
    elseif hero == C.hero.zubin then return training(unit.orc, unit.orcChieftain)
    elseif hero == C.hero.broghild then return fixed(unit.wyvern, 0, 3, 1)
    elseif hero == C.hero.monere then return specialty(skill.intelligence)
    elseif hero == C.hero.erdamon then return training(unit.earthElemental, unit.magmaElemental)
    elseif hero == C.hero.fiur then return specialty(skill.offense)
    elseif hero == C.hero.kalt then
        return {kind = C.specialty.none, target = C.subject.none, title = text.experience(),
            detail = text.experienceBonus()}
    end
    return nil
end

local function champions(_: E.Configuring, _r: E.ConfiguringResult)
    if not Policy.heroes() then return end
    for hero = 0, C.hero.last do
        local talent = ability(hero)
        if talent then apply(hero, talent) end
    end
end

local function neutralExperience(): number
    return G.measure("reward", 0, {of = "neutral_town", high = 1000000})
end

local function neutral(_: E.Configuring, _r: E.ConfiguringResult)
    if not Policy.neutralTown() then return end
    local note = T.neutral_town
    local hero = C.hero
    apply(hero.pasis, fixed(unit.werewolf, 2, 1, 2))
    apply(hero.thunar, specialty(skill.estates))
    apply(hero.ignissa, specialty(skill.battlefieldBallistics))
    apply(hero.lacus, {kind = C.specialty.speed, target = 2 :: C.Amount,
        title = note.speed(), detail = note.speedBonus()})
    apply(hero.monere, fixed(unit.sorceress, 3, 3, 3))
    apply(hero.erdamon, specialty(skill.defense))
    apply(hero.fiur, {kind = C.specialty.creature, target = unit.fireMessenger, title = note.messengers(),
        detail = note.messengerBonus()})
    apply(hero.kalt, {kind = C.specialty.secondarySkill, target = skill.learning, title = note.learning(),
        detail = note.learningBonus({experience = neutralExperience()})})
end

local daysOfBlessing, gainsExperience = 999, C.fate.gainsExperience
local function neutralBonus(_: E.MapPrepared, _: E.MapPreparedResult)
    local kalt = W.game:hero(C.hero.kalt)
    local daily = neutralExperience()
    if kalt and daily > 0 and Policy.neutralTown() then kalt:afflict(gainsExperience, daily, daysOfBlessing) end
end

return table.freeze({
    champions = champions, ability = ability, neutral = neutral, neutralBonus = neutralBonus,
})
