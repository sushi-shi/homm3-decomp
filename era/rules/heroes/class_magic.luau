--!strict
local G = require("../api/game")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local A = require("./class_traits")
local M = require("./class_machines")
local Book = require("./class_spell_table")
local Records = require("./class_records")
local Origins = require("./hero_origins")
local Spells = require("./hero_spells")
local sets = A.sets
local count = A.count
local percent = A.percent

local function point(condition: boolean): number
    return if condition then 1 else 0
end

local function skillAt(rank: C.Mastery, basic: C.Amount, advanced: C.Amount, expert: C.Amount, master: C.Amount,
    grand: C.Amount): C.Amount
    if rank <= 0 then return 0 end
    if rank == C.mastery.basic then return basic end
    if rank == C.mastery.advanced then return advanced end
    if rank == C.mastery.expert then return expert end
    if rank == C.mastery.master then return master end
    return grand
end

local function thresholds(value: number, steps: {C.Amount}): C.Amount
    for i, step in ipairs(steps) do
        if value < step then return i - 1 end
    end
    return #steps
end

local officer = Combat.commander

-- The spells that strike with damage, with the one of Titan's Thunder.
local function bolt(id: C.Spell): boolean
    return Spells.strike(id) or id == C.spell.titansLightningBolt
end

-- Every spell that hurts: a Land Mine and a Fire Wall do it later.
local function hurts(id: C.Spell): boolean
    return bolt(id) or id == C.spell.landMine or id == C.spell.fireWall
end

local function grandmage(h: Records.Adventurer): boolean
    return h.career.path == A.path.mage and h.career.level == C.mastery.grandmaster
end

local function fortune(luck: number, rank: C.Mastery, specialist: boolean, level: number, complete: boolean)
    local chance = skillAt(math.abs(luck), 4, 7, 10, 12, 15)
    if luck > 5 and complete then chance = math.min(luck, 15) + 10 end
    local power = 150 + 10 * math.max(0, luck - 5) + skillAt(rank, 10, 15, 20, 25, 30)
    if specialist then power += 10 + level end
    return {chance = chance, power = power}
end

local function volley(h: Records.Adventurer, efficiency: number, kind: C.Specialty, subject: number)
    local w, item = h.worn, C.item
    local factor = 1 + h.career.skills[C.skill.battlefieldBallistics] + point(w[item.ammoCart]) + point(w[item.speculum])
        + point(w[item.spyglass]) + point(w[item.miredInNeutrality])
        + point(kind == C.specialty.creature or subject == C.creature.ballista)
    local base = h.level + 3 * h.primary[C.primary.attack]
    return {low = percent((base + 1) * factor, efficiency), high = percent((base + 50) * factor, efficiency)}
end

local function ray(h: Records.Adventurer)
    local w, item = h.worn, C.item
    local times = 1 + h.career.skills[C.skill.eagleEye] + point(w[item.ammoCart])
        + point(w[item.birdOfPerception]) + point(w[item.stoicWatchman])
    if count(sets.Eagle, w) == 3 then times += 3 end
    return {base = 1 + 4 * h.primary[C.primary.power], multiplier = times}
end

-- The schools that a magical ground strengthens.
local grounds: {[C.Ground]: C.School} = {
    [C.ground.magicPlains] = C.school.all, [C.ground.lucidPools] = C.school.water,
    [C.ground.fieryFields] = C.school.fire, [C.ground.rocklands] = C.school.earth,
    [C.ground.magicClouds] = C.school.air,
}
local function ground(id: C.Ground): C.School
    return grounds[id] or 0
end

-- Magic Arrow uses Earth for bonuses tied to one school, but its best
-- available school for mastery, including Expert mastery from terrain.
local function school(id: C.Spell): C.School
    if not Spells.ofHeroes(id) then return 0 end
    local flags = Book.spells[id].schools
    for _, mask in ipairs({C.school.earth, C.school.water, C.school.fire, C.school.air}) do
        if bit32.btest(flags, mask) then return mask end
    end
    return 0
end

local function schoolSkill(mask: C.School): C.Skill
    return if mask == C.school.air then C.skill.schoolOfAirMagic
        elseif mask == C.school.fire then C.skill.schoolOfFireMagic
        elseif mask == C.school.water then C.skill.schoolOfWaterMagic else C.skill.schoolOfEarthMagic
end

local function orb(mask: C.School): C.Item
    return if mask == C.school.air then C.item.orbOfTheFirmament
        elseif mask == C.school.fire then C.item.orbOfTempestuousFire
        elseif mask == C.school.water then C.item.orbOfDrivingRain else C.item.orbOfSilt
end

local function bestSchool(h: Records.Adventurer, id: C.Spell, terrain: C.School?): C.Mastery
    local rank = 0
    for _, mask in ipairs({C.school.air, C.school.fire, C.school.water, C.school.earth}) do
        if bit32.btest(Book.spells[id].schools, mask) then
            rank = math.max(rank, h.career.skills[schoolSkill(mask)])
            if bit32.btest(terrain or 0, mask) then rank = math.max(rank, C.mastery.expert) end
        end
    end
    return rank
end

local function share(h: Records.Adventurer, id: C.Spell, p: Records.SpellPower, upgrade: number): number
    local w = h.worn
    local rate = 100 + 15 * (point(w[C.item.spellbindersHat]) + point(w[C.item.armageddonsBlade]))
        + 4 * point(w[C.item.collarOfConjuring]) + 6 * point(w[C.item.ringOfConjuring])
        + 10 * point(w[C.item.capeOfConjuring])
    if id == C.spell.lightningBolt and w[C.item.pendantOfAgitation] then rate += 25 end
    if id == C.spell.chainLightning and w[C.item.pendantOfAgitation] then rate += 20 end
    if id == C.spell.spontaneousCombustion and w[C.item.vialOfDragonBlood] then rate += 35 end
    if id == C.spell.fireblast and w[C.item.vialOfDragonBlood] then rate += 25 end
    if (id == C.spell.iceRay or id == C.spell.frostRing) and w[C.item.crownOfTheSupremeMagi] then rate += 30 end
    if id == C.spell.meteorShower and w[C.item.tunicOfTheCyclopsKing] then rate += 30 end
    if id == C.spell.decay and w[C.item.tunicOfTheCyclopsKing] then rate += 20 end
    if id == C.spell.magicBolt then rate += 25 * (point(w[C.item.skullHelmet]) + point(w[C.item.ribCage])) end
    if count(sets.Dragon, w) == 6 then rate += 20 end
    if A.oneOf(id, {
        C.spell.spontaneousCombustion, C.spell.fireblast, C.spell.firestorm, C.spell.fireWall, C.spell.landMine
    }) and count(sets.Devil, w) >= 4 then rate += 20 end
    if A.oneOf(id, {C.spell.meteorShower, C.spell.deathRipple, C.spell.decay}) and count(sets.Battle, w) >= 4 then
        rate += 20
    end
    if count(sets.Light, w) == 6 then rate += if id == C.spell.sacredBreath then 70 else 20 end
    if count(sets.Dark, w) == 6 then rate += if id == C.spell.deathRipple then 70 else 20 end
    if count(sets.Angels, w) == 6 then rate += 10 end
    local orbs = count(sets.Orbs, w)
    rate += if orbs == 4 then 25 elseif orbs == 3 then 10 else 0
    if w[C.item.ringOfTheMagi] then rate += 25 + p.rings // 3 end
    if grandmage(h) and p.mana >= percent(p.maximum, 95) then rate += 15 end
    rate += h.discoveries[Records.discovery.spellDamage]
    if id == 0 then return rate end -- bare number: 0 asks for what every spell gets

    local skill = schoolSkill(school(id))
    if h.specialty == skill then rate += 15 end
    rate += skillAt(h.career.skills[skill], 0, 0, 0, 10, 25)
    if id == C.spell.magicBolt then rate += 2 * p.arrows end
    if id == p.foresight.spell then rate += p.foresight.power end
    return rate + upgrade
end

local function critical(h: Records.Adventurer, other: Records.Adventurer?, o: Records.Officer, week: C.MagicWeek,
    shocked: boolean)
    local s, w = h.career.skills, h.worn
    local chance = skillAt(s[C.skill.wisdom], 0, 0, 0, 5, 10) + skillAt(s[C.skill.mysticism], 3, 4, 5, 7, 10)
        + skillAt(s[C.skill.magicScholar], 6, 8, 10, 15, 20) + s[C.skill.intelligence] + 2 * s[C.skill.sorcery]
    local power = 125 + skillAt(s[C.skill.wisdom], 0, 0, 0, 10, 20) + skillAt(s[C.skill.mysticism], 6, 8, 10, 15, 20)
        + 5 * s[C.skill.magicScholar] + skillAt(s[C.skill.intelligence], 6, 8, 10, 15, 20) + 5 * s[C.skill.sorcery]
    chance += 10 * point(w[C.item.blankHorn]) + 5 * count(sets.Tomes, w) + 4 * point(w[C.item.helmOfTheChaos])
        + 6 * point(w[C.item.crownOfTheSupremeMagi])
        + 8 * point(w[C.item.hellstormHelmet]) + 15 * point(w[C.item.thunderHelmet])
        + 3 * (point(w[C.item.ladybirdOfLuck]) + point(w[C.item.cloverOfFortune])) + 15 * point(w[C.item.titansThunder])
    power += 20 * point(w[C.item.blankHorn]) + 5 * point(w[C.item.scalesOfTheGreaterBasilisk])
        + 10 * point(w[C.item.tunicOfTheCyclopsKing]) + 15 * point(w[C.item.breastplateOfBrimstone])
        + 20 * point(w[C.item.titansCuirass]) + 20 * point(w[C.item.titansThunder])
    if count(sets.Fortune, w) >= 3 then chance += 10 end
    if week == C.magicWeek.criticalChance then chance += 15 end
    if week == C.magicWeek.criticalDamage then power += 25 end
    local dragons = count(sets.Dragon, w)
    if dragons >= 4 then chance += 5 end
    if dragons >= 5 then power += 20 end
    if count(sets.Light, w) >= 4 then
        chance += 5
        power += 10
    end
    if count(sets.Dark, w) >= 4 then power += 10 end
    if count(sets.Angels, w) >= 4 then
        chance += 5
        power += 5
    end
    if count(sets.Orbs, w) >= 2 then power += 10 end
    local magus = count(sets.Magus, w)
    if magus >= 2 then power += 10 end
    if magus == 3 then
        chance += h.victories[A.track.mage] // 2
        power += h.victories[A.track.mage] // 2
    end
    if (o.master and o.path == Records.role.caster) or o.inherited == Records.role.caster then chance += 15 end
    if o.master and o.path == Records.role.archMage then chance += 10 end
    if shocked then
        chance += 10
        power += 20
    end
    if other then
        power -= A.rankValue(C.skill.magicResistance, other.career.skills[C.skill.magicResistance])
        local veil = count(sets.Veil, other.worn)
        chance -= 5 * veil
        power -= M.gradeValue(veil, 5, 10, 20)
    end
    if h.specialty == C.skill.wisdom then
        chance = math.modf((chance + h.level) * 3 / 2)
        power = math.modf((power - 100) / 2) + 100 + math.max(0, chance - 100)
    elseif h.specialty == C.skill.magicScholar then
        chance += 10
        power += 10
    end
    if h.spellSpecialty == C.spell.titansLightningBolt then
        power = (power + h.level - 100) * 2 + 100
        chance = math.modf(chance / 2)
    end
    return {
        chance = chance + h.discoveries[Records.discovery.spellCriticalChance],
        power = power + h.discoveries[Records.discovery.spellCriticalDamage]
    }
end

local function physicalCritical(h: Records.Adventurer)
    local chance, power = 0, 120
    if bit32.btest(h.career.path, A.path.warrior) then
        chance = if h.career.level == C.mastery.grandmaster then 20
            elseif h.career.level >= C.mastery.master then 10 else 0
    end
    local w = h.worn
    if count(sets.Soldier, w) == 3 then
        chance += h.victories[A.track.warrior] // 3
        power += h.victories[A.track.warrior] // 3
    end
    chance += 5 * point(w[C.item.centaursAxe]) + 3 * point(w[C.item.ladybirdOfLuck])
        + 3 * point(w[C.item.cloverOfFortune])
    if count(sets.Fortune, w) >= 3 then chance += 5 end
    if count(sets.Light, w) >= 4 then
        chance += 5
        power += 10
    end
    if count(sets.Dark, w) >= 4 then power += 10 end
    local dragons = count(sets.Dragon, w)
    if dragons >= 4 then chance += 5 end
    if dragons >= 5 then power += 20 end
    return {
        chance = chance + h.discoveries[Records.discovery.physicalCriticalChance],
        power = power + h.discoveries[Records.discovery.physicalCriticalDamage]
    }
end

local function piercing(h: Records.Adventurer): number
    local rate = 5 * point(h.worn[C.item.diplomatsSuit]) + 10 * point(h.worn[C.item.pendantOfSorcery])
    if count(sets.Orbs, h.worn) == 4 then rate += 5 end
    if bit32.btest(h.career.path, A.path.mage) and h.career.level >= C.mastery.master then
        rate += if h.career.level == C.mastery.grandmaster then 25 else 15
    end
    return rate
end

local function potential(h: Records.Adventurer)
    local s = h.career.skills
    local adventure = A.explorer(h.hero)
    local mage = not adventure and Origins.magician(h)
    local chance = h.points[A.track.mage] + (if mage then 40 elseif adventure then 25 else 10)
    local quota = point(mage) + thresholds(s[C.skill.magicScholar], {
        C.mastery.basic, C.mastery.expert, C.mastery.grandmaster
    })
    if h.worn[C.item.ringOfConjuring] or h.worn[C.item.ringOfTheMagi] then chance += 15 end
    if h.worn[C.item.collarOfConjuring] or h.worn[C.item.ringOfTheMagi] then quota += 1 end
    if A.oneOf(h.career.path, {A.path.battlemage, A.path.druid}) or grandmage(h) then quota += 1 end
    if math.max(s[C.skill.schoolOfFireMagic], s[C.skill.schoolOfAirMagic], s[C.skill.schoolOfWaterMagic],
        s[C.skill.schoolOfEarthMagic]) < C.mastery.advanced then chance -= 25 end
    return {quota = quota, probability = G.measure("chance", 100 * chance, {rank = s[C.skill.magicScholar]}) // 100}
end

local function strength(h: Records.Adventurer, o: Records.Officer, mana: number, maximum: number, week: C.MagicWeek,
    area: number, boosted: boolean): number
    local s, w = h.career.skills, h.worn
    local orbs = count(sets.Orbs, w)
    local power = h.primary[C.primary.power] + 20 * point(week == C.magicWeek.strength) + 20 * point(boosted)
        + 5 * point(w[C.item.garnitureOfInterference])
        + 20 * point(w[C.item.diplomatsSuit]) + 3 * point(orbs >= 3) + 7 * point(orbs == 4)
    if grandmage(h) and mana >= percent(maximum, 95) then power += 15 end
    if o.master then
        power += if o.path == Records.role.supporter then 10 elseif o.path == Records.role.warden then 15 else 0
    end
    if o.inherited == Records.role.supporter then power += 10 end
    power += skillAt(s[C.skill.sorcery], 4, 6, 8, 12, 16)
    for i = C.skill.schoolOfFireMagic, C.skill.schoolOfEarthMagic do
        if s[i] > 0 then power += G.measure("power", 0, {rank = s[i], low = 0, high = 1000}) end
    end
    power += skillAt(s[C.skill.magicScholar], 3, 4, 5, 6, 8) + skillAt(s[C.skill.wisdom], 1, 2, 3, 5, 7)
        + skillAt(s[C.skill.intelligence], 1, 2, 3, 5, 7) + skillAt(s[C.skill.mysticism], 2, 3, 4, 5, 7)
        + skillAt(s[C.skill.eagleEye], 0, 0, 0, 2, 3)
    if count(sets.Basilisk, w) >= 3 then power += 5 end
    local rate = if area <= 36 then 120 elseif area <= 72 then 110 elseif area <= 108 then 100 elseif area <= 144 then 85 else 80
    power = percent(power + h.discoveries[Records.discovery.spellStrength], rate)
    if A.enabled(A.choice.spellTrainer) then power = percent(power, 75) end
    return math.max(1, power)
end

local function specialtyEffect(h: Records.Adventurer, id: C.Spell): number
    if h.spellSpecialty ~= id then return 0 end
    local base = h.level + h.primary[C.primary.power]
    if A.oneOf(id, {C.spell.bloodLust, C.spell.weakness, C.spell.toughSkin}) then return base // 10 end
    if A.oneOf(id, {C.spell.precision, C.spell.disruptiveRay, C.spell.slayer}) then return (base + 5) // 10 end
    if A.oneOf(id, {C.spell.bless, C.spell.curse, C.spell.prayer}) then return base // 25 end
    return if id == C.spell.tailWind then base // 20 else 0
end

return table.freeze({
    skillAt = skillAt, thresholds = thresholds, officer = officer, bolt = bolt, hurts = hurts, grandmage = grandmage,
    fortune = fortune, volley = volley, ray = ray, ground = ground,
    school = school, schoolSkill = schoolSkill, orb = orb, bestSchool = bestSchool, share = share,
    critical = critical, physicalCritical = physicalCritical, piercing = piercing, potential = potential,
    strength = strength, specialtyEffect = specialtyEffect,
})
