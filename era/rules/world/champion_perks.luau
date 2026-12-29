--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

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
    return {kind = 0, target = id, title = name, detail = text.skillBonus({skill = name})}
end

local function fixed(id: number, attack: number, defense: number, damage: number): Talent
    local name = G.name("units", id)
    return {
        kind = 4, target = id, title = name,
        attack = attack, defense = defense, damage = damage,
        detail = text.troopBonus({troops = name, attack = attack, defense = defense, damage = damage}),
    }
end

local function training(id: number, upgrade: number, other: number?): Talent
    local from, to = G.name("units", id), G.name("units", upgrade)
    local detail = if other then text.jointTraining({first = from, second = G.name("units", other), to = to})
        else text.training({from = from, to = to})
    return {kind = 6, target = id, alternate = other or id, upgrade = upgrade, title = to, detail = detail}
end

local function ability(hero: number, p: E.FactionPolicy): Talent?
    if p.specialty and hero ~= 76 then return nil end
    if p.neutral and hero >= 128 and hero <= 135 then return nil end
    if hero == 17 then return training(unit.dwarf, unit.battleDwarf)
    elseif hero == 22 then return fixed(unit.unicorn, 3, 2, 1)
    elseif hero == 34 then return training(unit.obsidianGargoyle, unit.ironGolem, unit.stoneGolem)
    elseif hero == 37 then return fixed(unit.naga, 3, 1, 1)
    elseif hero == 49 then return fixed(unit.efreeti, 3, 3, 0)
    elseif hero == 55 then return fixed(unit.pitFiend, 2, 3, 1)
    elseif hero == 64 then return training(unit.walkingDead, unit.zombie)
    elseif hero == 65 then return fixed(unit.vampire, 2, 2, 0)
    elseif hero == 67 then return fixed(unit.wight, 3, 3, 3)
    elseif hero == 68 then return fixed(unit.blackKnight, 3, 3, 0)
    elseif hero == 76 then return training(unit.skeleton, unit.skeletonWarrior)
    elseif hero == 77 then return training(unit.lich, unit.powerLich)
    elseif hero == 86 then return fixed(unit.manticore, 1, 3, 1)
    elseif hero == 96 then return training(unit.ogreMage, unit.cyclopsKing, unit.cyclops)
    elseif hero == 99 then return fixed(unit.roc, 1, 3, 1)
    elseif hero == 108 then return training(unit.orc, unit.orcChieftain)
    elseif hero == 119 then return fixed(unit.wyvern, 0, 3, 1)
    elseif hero == 132 then return specialty(skill.intelligence)
    elseif hero == 133 then return training(unit.earthElemental, unit.magmaElemental)
    elseif hero == 134 then return specialty(skill.offence)
    elseif hero == 135 then
        return {kind = -1, target = -1, title = text.experience(), detail = text.experienceBonus()}
    end
    return nil
end

local function champion(e: E.Champion, r: E.ChampionResult)
    if not e.policy.heroes then return end
    local talent = ability(e.hero, e.policy)
    if talent then apply(r, talent) end
end

local function neutralExperience(): number
    return G.measure("reward", 0, {of = "neutral_town", high = 1000000})
end

local function neutral(e: E.Champion, r: E.ChampionResult)
    if not e.policy.neutral then return end
    local note = T.neutral_town
    local hero = e.hero
    if hero == 128 then apply(r, fixed(unit.werewolf, 2, 1, 2))
    elseif hero == 129 then apply(r, specialty(skill.estates))
    elseif hero == 130 then apply(r, specialty(skill.artillery))
    elseif hero == 131 then
        apply(r, {kind = 5, target = 2, title = note.speed(), detail = note.speedBonus()})
    elseif hero == 132 then apply(r, fixed(unit.sorceress, 3, 3, 3))
    elseif hero == 133 then apply(r, specialty(skill.armorer))
    elseif hero == 134 then
        apply(r, {kind = 1, target = unit.fireMessenger, title = note.messengers(), detail = note.messengerBonus()})
    elseif hero == 135 then
        apply(r, {kind = 0, target = skill.learning, title = note.learning(),
            detail = note.learningBonus({experience = neutralExperience()})})
    end
end

local function neutralBonus(e: E.LegacyBonus, r: E.LegacyBonusResult)
    if e.policy.neutral and e.hero == 135 then
        r.experience = math.min(1000000, r.experience + neutralExperience())
    end
end

return table.freeze({
    champion = champion, ability = ability, neutral = neutral, neutralBonus = neutralBonus,
})
