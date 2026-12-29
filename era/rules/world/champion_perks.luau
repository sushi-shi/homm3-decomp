--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Policy = require("./roster_policy")

local unit, skill = C.creature, C.skill
local text = T.rebalanced_heroes

-- A portrait and the hero it describes use the same specialty.
type Talent = {
    kind: number, target: number, title: string, detail: string,
    attack: number?, defense: number?, damage: number?, alternate: number?, upgrade: number?,
}

local function apply(r: E.ChampionResult, talent: Talent)
    r.kind = talent.kind
    r.target = talent.target
    r.title = talent.title
    r.detail = talent.detail
    r.attack = talent.attack or 0
    r.defense = talent.defense or 0
    r.damage = talent.damage or 0
    r.alternate = talent.alternate or -1
    r.upgrade = talent.upgrade or -1
    r.picture = -1
    r.afterMap = false
end

local function specialty(id: number): Talent
    local name = G.name("skill", id)
    return {kind = C.specialty.skill, target = id, title = name, detail = text.skillBonus({skill = name})}
end

local function fixed(id: number, attack: number, defense: number, damage: number): Talent
    local name = G.name("units", id)
    return {
        kind = C.specialty.universal, target = id, title = name,
        attack = attack, defense = defense, damage = damage,
        detail = text.troopBonus({troops = name, attack = attack, defense = defense, damage = damage}),
    }
end

local function training(id: number, upgrade: number, other: number?): Talent
    local from, to = G.name("units", id), G.name("units", upgrade)
    local detail = if other then text.jointTraining({first = from, second = G.name("units", other), to = to})
        else text.training({from = from, to = to})
    return {kind = C.specialty.upgrade, target = id, alternate = other or id, upgrade = upgrade, title = to, detail = detail}
end

local function ability(hero: number): Talent?
    if G.enabled("specialization") and hero ~= C.hero.thant then return nil end
    if Policy.neutralTown() and hero >= C.hero.pasis and hero <= C.hero.kalt then return nil end
    if hero == C.hero.ufretin then return training(unit.dwarf, unit.battleDwarf)
    elseif hero == C.hero.clancy then return fixed(unit.unicorn, 3, 2, 1)
    elseif hero == C.hero.josephine then return training(unit.obsidianGargoyle, unit.ironGolem, unit.stoneGolem)
    elseif hero == C.hero.fafner then return fixed(unit.naga, 3, 1, 1)
    elseif hero == C.hero.rashka then return fixed(unit.efreeti, 3, 3, 0)
    elseif hero == C.hero.nymus then return fixed(unit.pitFiend, 2, 3, 1)
    elseif hero == C.hero.straker then return training(unit.walkingDead, unit.zombie)
    elseif hero == C.hero.vokial then return fixed(unit.vampire, 2, 2, 0)
    elseif hero == C.hero.charna then return fixed(unit.wight, 3, 3, 3)
    elseif hero == C.hero.tamika then return fixed(unit.blackKnight, 3, 3, 0)
    elseif hero == C.hero.thant then return training(unit.skeleton, unit.skeletonWarrior)
    elseif hero == C.hero.xsi then return training(unit.lich, unit.powerLich)
    elseif hero == C.hero.synca then return fixed(unit.manticore, 1, 3, 1)
    elseif hero == C.hero.yog then return training(unit.ogreMage, unit.cyclopsKing, unit.cyclops)
    elseif hero == C.hero.shiva then return fixed(unit.roc, 1, 3, 1)
    elseif hero == C.hero.zubin then return training(unit.orc, unit.orcChieftain)
    elseif hero == C.hero.broghild then return fixed(unit.wyvern, 0, 3, 1)
    elseif hero == C.hero.monere then return specialty(skill.intelligence)
    elseif hero == C.hero.erdamon then return training(unit.earthElemental, unit.magmaElemental)
    elseif hero == C.hero.fiur then return specialty(skill.offence)
    elseif hero == C.hero.kalt then
        return {kind = -1, target = -1, title = text.experience(), detail = text.experienceBonus()}
    end
    return nil
end

local function champion(e: E.Champion, r: E.ChampionResult)
    if not Policy.heroes() then return end
    local talent = ability(e.hero)
    if talent then apply(r, talent) end
end

local function neutralExperience(): number
    return G.measure("reward", 0, {of = "neutral_town", high = 1000000})
end

local function neutral(e: E.Champion, r: E.ChampionResult)
    if not Policy.neutralTown() then return end
    local note = T.neutral_town
    local hero = e.hero
    if hero == C.hero.pasis then apply(r, fixed(unit.werewolf, 2, 1, 2))
    elseif hero == C.hero.thunar then apply(r, specialty(skill.estates))
    elseif hero == C.hero.ignissa then apply(r, specialty(skill.artillery))
    elseif hero == C.hero.lacus then
        apply(r, {kind = C.specialty.speed, target = 2, title = note.speed(), detail = note.speedBonus()})
    elseif hero == C.hero.monere then apply(r, fixed(unit.sorceress, 3, 3, 3))
    elseif hero == C.hero.erdamon then apply(r, specialty(skill.armorer))
    elseif hero == C.hero.fiur then
        apply(r, {kind = C.specialty.creature, target = unit.fireMessenger, title = note.messengers(), detail = note.messengerBonus()})
    elseif hero == C.hero.kalt then
        apply(r, {kind = C.specialty.skill, target = skill.learning, title = note.learning(),
            detail = note.learningBonus({experience = neutralExperience()})})
    end
end

local daysOfBlessing, gainsExperience = 999, 9
local function neutralBonus(_: E.MapPrepared, _: E.MapPreparedResult)
    local kalt = W.game:hero(C.hero.kalt)
    local daily = neutralExperience()
    if kalt and daily > 0 and Policy.neutralTown() then kalt:afflict(gainsExperience, daily, daysOfBlessing) end
end

return table.freeze({
    champion = champion, ability = ability, neutral = neutral, neutralBonus = neutralBonus,
})
