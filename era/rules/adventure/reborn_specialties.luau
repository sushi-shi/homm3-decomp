--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local words = T.mortal_heroes
local skill = C.skill
local unit = C.creature

-- Outlaws need the same specialties even when ordinary heroes never die.
local function active(): boolean
    return G.feature() == "mortal_heroes" or not G.enabled("mortal_heroes")
end

local SKILL, CREATURE, SUPPLY, SPELL, UPGRADE = 0, 1, 2, 3, 6
local promotions: {[number]: number} = {
    [unit.monk] = unit.warZealot,
    [unit.gremlin] = unit.santaGremlin,
    [unit.stoneGolem] = unit.goldGolem,
    [unit.walkingDead] = unit.mummy,
    [unit.cavalier] = unit.dreadKnight,
    [unit.unicorn] = unit.nightmare,
    [unit.greenDragon] = unit.diamondDragon,
    [unit.redDragon] = unit.bloodDragon,
}

local specialties = {
    {skill.archery, skill.offence, skill.armorer, skill.firstAid},
    {skill.logistics, skill.navigation, skill.eagleEye, skill.estates},
    {skill.mysticism, skill.intelligence, skill.sorcery, skill.resistance},
}
local spells = {15, 16, 17, 20, 21, 23, 22, 18, 19, 26, 25}

local function specialty(e: E.Rebirth, r: E.RebirthResult)
    r.decision = "apply"
    r.spell = -1
    r.second = -1
    r.upgrade = -1
    if e.fallback then
        r.path = 0
        r.ability = SUPPLY
        r.subject = C.resource.gold
        r.draws[0] = 2
        r.draws[1] = 1
        r.draws[3] = r.subject
        r.primary[0] = 1
        r.primary[1] = 1
        r.primary[2] = 2
        r.primary[3] = 2
        return
    end

    -- The four draws travel with the hero to the next campaign map.
    -- The destination may forbid a skill, troop or spell in the saved set.
    local function pick(slot: number, maximum: number): number
        local value = if e.again then e.draws[slot] else G.roll(0, maximum)
        if value > maximum then
            r.decision = "retry"
            return 0
        end
        r.draws[slot] = value
        return value
    end

    local necropolis = e.profession // 2 == 4
    r.path = if pick(0, 2) == 2 then 0 else e.profession % 2 * 2 - 1
    if not e.again then
        for i = 0, 1 do r.primary[i] = G.roll(1, 2) - r.path end
        for i = 2, 3 do r.primary[i] = G.roll(2, 3) + r.path end
    end
    local alternate = pick(1, 1) == 1
    local special = pick(2, 1) == 1
    if not alternate then
        r.ability = SKILL
        local id = specialties[r.path + 2][pick(3, 3) + 1]
        if id == skill.firstAid and necropolis then id = skill.necromancy end
        if id == skill.navigation and e.land then id = skill.logistics end
        r.subject = id
        if e.banned[id] then r.decision = "retry" end
    elseif r.path < 0 then
        r.ability = CREATURE
        local slot = pick(3, 7)
        local id = if slot == 7 then unit.ballista else e.units[slot]
        if id < 0 then
            r.decision = "retry"
            return
        end
        r.subject = id
        local upgrade = promotions[id]
        if special and upgrade and (e.expanded or upgrade < unit.catapult) then
            r.ability = UPGRADE
            r.second = id + 1
            r.upgrade = upgrade
        end
    elseif r.path == 0 then
        r.ability = SUPPLY
        r.subject = pick(3, 6)
    else
        r.ability = SPELL
        local index = pick(3, 10)
        if special and index >= 7 then
            r.subject = index - 7
        else
            r.spell = if index == 10 and necropolis then 24 else spells[index + 1]
            r.subject = r.spell
            if e.unavailable[r.spell] then r.decision = "retry" end
        end
    end
end

local prefixes = {"Al", "Bel", "Cor", "Da", "El", "Fen", "Gal", "Hal", "Is", "Jen", "Kal", "Lor", "Mor", "Nor", "Or", "Ren"}
local endings = {"rin", "dan", "ia", "tha", "ron", "wen", "iel", "os", "ra", "is", "na", "or", "tar", "eth", "ian", "yn"}

local function successor(hero: number, birth: number): string
    local index = birth + 37 * hero
    local name = prefixes[index % #prefixes + 1] .. endings[index // #prefixes % #endings + 1]
    return name .. " " .. tostring(birth % 10000)
end

local function choose(e: E.Rebirth, r: E.RebirthResult)
    if not active() then return end
    specialty(e, r)
    if r.decision == "retry" then return end
    if e.cause ~= "campaign" then
        -- New heroes must differ from the previous holder of this slot.
        if r.ability == e.previousAbility and r.subject == e.previousSubject then
            if not e.fallback then
                r.decision = "retry"
                return
            end
            r.subject = C.resource.wood
            r.draws[3] = r.subject
        end
        r.name = successor(e.hero, e.birth)
        r.book = r.path == 1
    end
    if r.ability == SKILL and r.subject == skill.firstAid then
        r.machine = C.item.firstAidTent
    elseif r.ability == CREATURE and r.subject == unit.ballista then
        r.machine = C.item.ballista
    end
end

-- A recruit can carry the specialty into another campaign map. Ordinary
-- defeats leave the hiring pool alone when only bounties are enabled.
local function recruit(e: E.Rebirth, r: E.RebirthResult)
    if e.cause ~= "defeat" then choose(e, r) end
end

local extras = {
    {skill.leadership, skill.luck, skill.ballistics, skill.artillery, skill.armorer, skill.firstAid},
    {skill.pathfinding, skill.logistics, skill.scouting, skill.diplomacy, skill.eagleEye, skill.scholar, skill.learning},
    {skill.wisdom, skill.mysticism, skill.intelligence, skill.sorcery, skill.resistance},
}

local function firstSkill(e: E.RebornSkills): number
    if e.ability == SUPPLY then return skill.estates end
    if e.ability == SPELL then
        if bit32.btest(e.school, 4) then return skill.waterMagic end
        if bit32.btest(e.school, 8) then return skill.earthMagic end
        if bit32.btest(e.school, 2) then return skill.fireMagic end
        if bit32.btest(e.school, 1) then return skill.airMagic end
        return skill.diplomacy
    end
    if bit32.btest(e.flags, 4) then return skill.archery end
    if bit32.btest(e.flags, 2) then return skill.tactics end
    return skill.offence
end

local function lessons(e: E.RebornSkills, r: E.RebornSkillsResult)
    if not active() then return end
    if e.ability == SKILL then
        r.skill[0] = e.subject
        r.mastery = 2
        return
    end
    r.mastery = 1
    local first = firstSkill(e)
    if not e.banned[first] then r.skill[0] = first end

    local choices: {number} = {}
    for _, candidate in ipairs(extras[e.path + 2]) do
        local id = candidate
        if e.profession // 2 == 4 and (id == skill.leadership or id == skill.wisdom) then
            id = skill.necromancy
        end
        if not e.banned[id] and id ~= r.skill[0] then table.insert(choices, id) end
    end
    if #choices > 0 then
        local slot = if r.skill[0] >= 0 then 1 else 0
        r.skill[slot] = choices[G.roll(0, #choices - 1) + 1]
    end
end

local function spellDamage(base: number, level: number): number
    return G.measure("power", base, {level = math.max(0, level)})
end

local curses = {words.attackCurse, words.defenseCurse, words.damageCurse, words.speedCurse}
local notices = {
    {text = words.attackNotice, sound = "WEAKNESS", effect = C.effect.weakness},
    {text = words.defenseNotice, sound = "DISRUPTR", effect = C.effect.disruptiveRayBurst},
    {text = words.damageNotice, sound = "CURSE", effect = C.effect.curse},
    {text = words.speedNotice, sound = "MUCKMIRE", effect = C.effect.muckAndMire},
}

local function describe(e: E.RebornText, r: E.RebornTextResult)
    if not active() then return end
    local title = e.names[0]
    local detail = ""
    if e.ability == SKILL then
        detail = words.skill({skill = title})
    elseif e.ability == CREATURE then
        detail = words.creature({troops = title})
    elseif e.ability == SUPPLY then
        detail = words.income({resource = title, amount = if e.subject == C.resource.gold then 350 else 1})
    elseif e.ability == UPGRADE then
        title = e.names[2]
        detail = words.upgrade({first = e.names[0], second = e.names[1], troops = title})
    elseif e.ability == SPELL then
        if e.subject < #curses then
            title = words.aura()
            detail = curses[e.subject + 1]()
        else
            detail = words.spell({spell = title, bonus = spellDamage(100, 1) - 100})
        end
    end
    r.title = title
    r.text = words.specialty({title = title, detail = detail})
end

local function announce(e: E.AuraNotice, r: E.AuraNoticeResult)
    if not active() or e.aura >= #notices then return end
    local notice = notices[e.aura + 1]
    r.text = notice.text({hero = e.hero})
    r.sound = notice.sound
    r.effect = notice.effect
end

local function aura(e: E.BattleTraits, r: E.BattleTraitsResult)
    if not active() or e.unit == unit.arrowTowers then return end
    if e.aura == 0 and r.attack > 0 then
        r.attack = r.attack // 2
    elseif e.aura == 1 and r.defense > 0 then
        r.defense = r.defense // 2
    elseif e.aura == 2 then
        r.high = r.low
    elseif e.aura == 3 and r.speed >= 2 then
        r.speed = r.speed // 2
    end
end

local function amplify(hit: E.DamageContext, amount: number): number
    local mage = hit.caster
    if hit.step == "magic" and amount > 0 and mage.hero >= 0 and mage.reborn
        and hit.spell >= #curses and hit.spell == mage.spellSpecialty then
        return spellDamage(amount, mage.level)
    end
    return amount
end

local function damage(e: E.BattleDamage, r: E.BattleDamageResult)
    if active() then r.damage = amplify(e.hit, r.damage) end
end

local function estimate(e: E.BattleEstimate, r: E.BattleEstimateResult)
    if active() then r.damage = amplify(e.hit, r.damage) end
end

return table.freeze({
    choose = choose, recruit = recruit, lessons = lessons, describe = describe, announce = announce,
    aura = aura, damage = damage, estimate = estimate,
})
