--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local A = require("./class_traits")
local M = require("./class_machines")
local Book = require("./class_spell_table")
local sets = A.sets
local count = A.count
local percent = A.percent

local function point(condition: boolean): number
    return if condition then 1 else 0
end

local function skillAt(rank: number, basic: number, advanced: number, expert: number, master: number, grand: number): number
    if rank <= 0 then return 0 end
    if rank == 1 then return basic end
    if rank == 2 then return advanced end
    if rank == 3 then return expert end
    if rank == 4 then return master end
    return grand
end

local function thresholds(value: number, steps: {number}): number
    for i, step in ipairs(steps) do
        if value < step then return i - 1 end
    end
    return #steps
end

local function officer(unit: number): boolean
    return unit >= 174 and unit <= 191
end

local function bolt(id: number): boolean
    return (id >= 15 and id <= 26) or id == 57
end

local function grandmage(h: E.Adventurer): boolean
    return h.career.path == A.Mage and h.career.level == 5
end

local function fortune(luck: number, rank: number, specialist: boolean, level: number, complete: boolean)
    local chance = skillAt(math.abs(luck), 4, 7, 10, 12, 15)
    if luck > 5 and complete then chance = math.min(luck, 15) + 10 end
    local power = 150 + 10 * math.max(0, luck - 5) + skillAt(rank, 10, 15, 20, 25, 30)
    if specialist then power += 10 + level end
    return {chance = chance, power = power}
end

local function volley(h: E.Adventurer, efficiency: number, kind: number, subject: number)
    local w, item = h.worn, C.item
    local factor = 1 + h.career.skills[C.skill.artillery] + point(w[item.ammoCart]) + point(w[item.speculum])
        + point(w[item.spyglass]) + point(w[item.goldTowerArrow]) + point(kind == 1 or subject == C.creature.ballista)
    local base = h.level + 3 * h.primary[0]
    return {low = percent((base + 1) * factor, efficiency), high = percent((base + 50) * factor, efficiency)}
end

local function ray(h: E.Adventurer)
    local w, item = h.worn, C.item
    local times = 1 + h.career.skills[C.skill.eagleEye] + point(w[item.ammoCart])
        + point(w[item.birdOfPerception]) + point(w[item.stoicWatchman])
    if count(sets.Eagle, w) == 3 then times += 3 end
    return {base = 1 + 4 * h.primary[2], multiplier = times}
end

-- Each living enemy stack gets one ticket, except for siege units and
-- the unused elemental slot. The whole volley shares the first target.
local function openingTarget(e: E.BattleTraining): number
    local tickets: {number} = {}
    for slot = 0, #e.foes - 1 do
        local foe = e.foes[slot]
        if foe.count > 0 and foe.unit ~= C.creature.notUsed3 and not A.siegeUnit(foe.unit) then
            table.insert(tickets, slot)
        end
    end
    if #tickets == 0 then return -1 end
    return tickets[1 + G.roll(0, #tickets - 1)]
end

local function opening(e: E.BattleTraining, r: E.BattleTrainingResult)
    local order = r.order
    if e.phase == "shot" then
        if r.volleyMin <= r.volleyMax then order.roll = G.roll(r.volleyMin, r.volleyMax) end
        return
    end
    local guarded = e.enemy and e.other.worn[C.item.emblemOfCognizance]
    if e.phase == "volley" then
        if guarded or r.volleyMax == 0 or r.volleyMin > r.volleyMax then return end
        for slot = 0, #e.army - 1 do
            local source = e.army[slot]
            if source.unit ~= C.creature.ballista or source.count == 0 then continue end
            order.target = openingTarget(e)
            if order.target < 0 then return end
            order.enabled = true
            order.shooter = slot
            order.shots = if e.leader.worn[C.item.goldTowerArrow] then 2 else 1
            order.permanent = true
            return
        end
    elseif e.phase == "ray" and r.boltTimes > 0 then
        order.enabled = true
        order.blocked = guarded
        if guarded then return end
        -- Eagle Eye rolls its power even when no eligible target remains.
        order.roll = G.roll(0, 49)
        order.target = openingTarget(e)
        order.cue.sound = "mag_ray.wav"
        order.cue.effect = 49
        order.cue.delay = 100
    end
end

local function training(e: E.BattleTraining, r: E.BattleTrainingResult)
    if e.phase ~= "prepare" then
        opening(e, r)
        return
    end
    local h = e.leader
    local w, item = h.worn, C.item
    local plan = M.output(h, e.plan)
    r.shots = plan.shots
    r.efficiency = plan.efficiency
    if h.career.skills[C.skill.artillery] > 0 and w[item.ballista] and not G.enabled("opening_artillery") then
        local shots = volley(h, r.efficiency, e.specialtyKind, e.specialtySubject)
        r.volleyMin = math.min(1000000, shots.low)
        r.volleyMax = math.min(1000000, shots.high)
    end
    if h.career.skills[C.skill.eagleEye] > 0 then
        local magic = ray(h)
        r.boltBase = magic.base
        r.boltTimes = magic.multiplier
    end
    r.omen = A.omen(h)
    if grandmage(h) and G.roll(0, 10) <= 3 + point(w[item.charmOfMana])
        + 2 * point(w[item.talismanOfMana]) + 3 * point(w[item.wizardsWell]) then
        local id = G.roll(15, 23)
        if e.known[id] then
            r.foresight.spell = id
            r.foresight.power = G.roll(10, 100) + 40 * (point(w[item.mysticOrbOfMana]) + point(w[item.wizardsWell]))
        end
    end
end

-- Damage events list physical artifact slots. Convert them to the same
-- membership flags the hero sheet and spell book use, including empty slot 0.
local function spellLeader(team: E.DamageTeam): E.Adventurer
    local leader = team.leader
    local worn: {boolean} = table.create(170, false)
    worn[0] = false
    for slot = 0, #leader.worn - 1 do
        local id = leader.worn[slot]
        if id >= 0 and id <= 170 then worn[id] = true end
    end
    return {
        hero = leader.hero, level = leader.level, specialty = leader.specialty,
        spellSpecialty = leader.spellSpecialty, human = team.human,
        career = team.career, worn = worn, victories = team.victories,
        discoveries = team.discoveries, profession = 0, commander = 0, kills = 0,
        primary = {[0] = 0, 0, 0, 0}, points = {[0] = 0, 0, 0},
    }
end

-- Magic Arrow uses Earth for bonuses tied to one school, but its best
-- available school for mastery, including Expert mastery from terrain.
local function school(id: number): number
    if id < 0 or id >= 70 then return 0 end
    local flags = Book.spells[id].schools
    for _, mask in ipairs({8, 4, 2, 1}) do
        if bit32.btest(flags, mask) then return mask end
    end
    return 0
end

local function schoolSkill(mask: number): number
    return if mask == 1 then 15 elseif mask == 2 then 14 elseif mask == 4 then 16 else 17
end

local function orb(mask: number): number
    return if mask == 1 then 79 elseif mask == 2 then 81 elseif mask == 4 then 82 else 80
end

local function bestSchool(h: E.Adventurer, id: number, terrain: number?): number
    local rank = 0
    for _, mask in ipairs({1, 2, 4, 8}) do
        if bit32.btest(Book.spells[id].schools, mask) then
            rank = math.max(rank, h.career.skills[schoolSkill(mask)])
            if bit32.btest(terrain or 0, mask) then rank = math.max(rank, 3) end
        end
    end
    return rank
end

local function share(h: E.Adventurer, id: number, p: E.SpellPower, upgrade: number): number
    local w = h.worn
    local rate = 100 + 15 * (point(w[124]) + point(w[128])) + 4 * point(w[76]) + 6 * point(w[77]) + 10 * point(w[78])
    if id == 17 and w[106] then rate += 25 end
    if id == 19 and w[106] then rate += 20 end
    if id == 21 and w[127] then rate += 35 end
    if id == 22 and w[127] then rate += 25 end
    if (id == 16 or id == 20) and w[22] then rate += 30 end
    if id == 23 and w[28] then rate += 30 end
    if id == 18 and w[28] then rate += 20 end
    if id == 15 then rate += 25 * (point(w[20]) + point(w[26])) end
    if count(sets.Dragon, w) == 6 then rate += 20 end
    if A.oneOf(id, {21, 22, 26, 13, 11}) and count(sets.Devil, w) >= 4 then rate += 20 end
    if A.oneOf(id, {23, 24, 18}) and count(sets.Battle, w) >= 4 then rate += 20 end
    if count(sets.Light, w) == 6 then rate += if id == 25 then 70 else 20 end
    if count(sets.Dark, w) == 6 then rate += if id == 24 then 70 else 20 end
    if count(sets.Angels, w) == 6 then rate += 10 end
    local orbs = count(sets.Orbs, w)
    rate += if orbs == 4 then 25 elseif orbs == 3 then 10 else 0
    if w[139] then rate += 25 + p.rings // 3 end
    if grandmage(h) and p.mana >= percent(p.maximum, 95) then rate += 15 end
    rate += h.discoveries[1]
    if id == 0 then return rate end

    local skill = schoolSkill(school(id))
    if h.specialty == skill then rate += 15 end
    rate += skillAt(h.career.skills[skill], 0, 0, 0, 10, 25)
    if id == 15 then rate += 2 * p.arrows end
    if id == p.foresight.spell then rate += p.foresight.power end
    return rate + upgrade
end

local function critical(h: E.Adventurer, other: E.Adventurer?, o: E.Officer, week: number, shocked: boolean)
    local s, w = h.career.skills, h.worn
    local chance = skillAt(s[7], 0, 0, 0, 5, 10) + skillAt(s[8], 3, 4, 5, 7, 10)
        + skillAt(s[18], 6, 8, 10, 15, 20) + s[24] + 2 * s[25]
    local power = 125 + skillAt(s[7], 0, 0, 0, 10, 20) + skillAt(s[8], 6, 8, 10, 15, 20)
        + 5 * s[18] + skillAt(s[24], 6, 8, 10, 15, 20) + 5 * s[25]
    chance += 10 * point(w[170]) + 5 * count(sets.Tomes, w) + 4 * point(w[21]) + 6 * point(w[22])
        + 8 * point(w[23]) + 15 * point(w[24]) + 3 * (point(w[48]) + point(w[46])) + 15 * point(w[135])
    power += 20 * point(w[170]) + 5 * point(w[27]) + 10 * point(w[28]) + 15 * point(w[29])
        + 20 * point(w[30]) + 20 * point(w[135])
    if count(sets.Fortune, w) >= 3 then chance += 10 end
    if week == 5 then chance += 15 end
    if week == 6 then power += 25 end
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
        chance += h.victories[1] // 2
        power += h.victories[1] // 2
    end
    if (o.master and o.path == 4) or o.inherited == 4 then chance += 15 end
    if o.master and o.path == 14 then chance += 10 end
    if shocked then
        chance += 10
        power += 20
    end
    if other then
        power -= A.rankValue(26, other.career.skills[26])
        local veil = count(sets.Veil, other.worn)
        chance -= 5 * veil
        power -= M.gradeValue(veil, 5, 10, 20)
    end
    if h.specialty == 7 then
        chance = math.modf((chance + h.level) * 3 / 2)
        power = math.modf((power - 100) / 2) + 100 + math.max(0, chance - 100)
    elseif h.specialty == 18 then
        chance += 10
        power += 10
    end
    if h.spellSpecialty == 57 then
        power = (power + h.level - 100) * 2 + 100
        chance = math.modf(chance / 2)
    end
    return {chance = chance + h.discoveries[2], power = power + h.discoveries[3]}
end

local function physicalCritical(h: E.Adventurer)
    local chance, power = 0, 120
    if bit32.btest(h.career.path, A.Warrior) then
        chance = if h.career.level == 5 then 20 elseif h.career.level >= 4 then 10 else 0
    end
    local w = h.worn
    if count(sets.Soldier, w) == 3 then
        chance += h.victories[0] // 3
        power += h.victories[0] // 3
    end
    chance += 5 * point(w[7]) + 3 * point(w[48]) + 3 * point(w[46])
    if count(sets.Fortune, w) >= 3 then chance += 5 end
    if count(sets.Light, w) >= 4 then
        chance += 5
        power += 10
    end
    if count(sets.Dark, w) >= 4 then power += 10 end
    local dragons = count(sets.Dragon, w)
    if dragons >= 4 then chance += 5 end
    if dragons >= 5 then power += 20 end
    return {chance = chance + h.discoveries[4], power = power + h.discoveries[5]}
end

local function piercing(h: E.Adventurer): number
    local rate = 5 * point(h.worn[141]) + 10 * point(h.worn[150])
    if count(sets.Orbs, h.worn) == 4 then rate += 5 end
    if bit32.btest(h.career.path, A.Mage) and h.career.level >= 4 then
        rate += if h.career.level == 5 then 25 else 15
    end
    return rate
end

local function potential(h: E.Adventurer)
    local s = h.career.skills
    local adventure = A.explorer(h.hero)
    local mage = not adventure and h.profession % 2 == 1
    local chance = h.points[1] + (if mage then 40 elseif adventure then 25 else 10)
    local quota = point(mage) + thresholds(s[18], {1, 3, 5})
    if h.worn[77] or h.worn[139] then chance += 15 end
    if h.worn[76] or h.worn[139] then quota += 1 end
    if A.oneOf(h.career.path, {A.Battlemage, A.Druid}) or grandmage(h) then quota += 1 end
    if math.max(s[14], s[15], s[16], s[17]) < 2 then chance -= 25 end
    return {quota = quota, probability = G.measure("chance", 100 * chance, {rank = s[18]}) // 100}
end

local function strength(h: E.Adventurer, o: E.Officer, mana: number, maximum: number, week: number,
    area: number, boosted: boolean): number
    local s, w = h.career.skills, h.worn
    local orbs = count(sets.Orbs, w)
    local power = h.primary[2] + 20 * point(week == 46) + 20 * point(boosted) + 5 * point(w[57])
        + 20 * point(w[141]) + 3 * point(orbs >= 3) + 7 * point(orbs == 4)
    if grandmage(h) and mana >= percent(maximum, 95) then power += 15 end
    if o.master then power += if o.path == 5 then 10 elseif o.path == 24 then 15 else 0 end
    if o.inherited == 5 then power += 10 end
    power += skillAt(s[25], 4, 6, 8, 12, 16)
    for i = 14, 17 do
        if s[i] > 0 then power += G.measure("power", 0, {rank = s[i], low = 0, high = 1000}) end
    end
    power += skillAt(s[18], 3, 4, 5, 6, 8) + skillAt(s[7], 1, 2, 3, 5, 7)
        + skillAt(s[24], 1, 2, 3, 5, 7) + skillAt(s[8], 2, 3, 4, 5, 7) + skillAt(s[11], 0, 0, 0, 2, 3)
    if count(sets.Basilisk, w) >= 3 then power += 5 end
    local rate = if area <= 36 then 120 elseif area <= 72 then 110 elseif area <= 108 then 100 elseif area <= 144 then 85 else 80
    power = percent(power + h.discoveries[0], rate)
    if A.enabled(A.SpellTrainer) then power = percent(power, 75) end
    return math.max(1, power)
end

local function specialtyEffect(h: E.Adventurer, id: number): number
    if h.spellSpecialty ~= id then return 0 end
    local base = h.level + h.primary[2]
    if A.oneOf(id, {43, 45, 46}) then return base // 10 end
    if A.oneOf(id, {44, 47, 55}) then return (base + 5) // 10 end
    if A.oneOf(id, {41, 42, 48}) then return base // 25 end
    return if id == 53 then base // 20 else 0
end

local function spellShare(e: E.SpellShare, r: E.SpellShareResult)
    r.percent = share(e.leader, e.spell, e.power, if A.enabled(A.SpellTrainer) then e.upgrade else 0)
    local other = if e.battle and e.opposed then e.other else nil
    local chainLightning = 19
    local odds = critical(e.leader, other, e.officer, e.week, e.battle and e.effects.turns[chainLightning] > 0)
    r.chance = odds.chance
    r.power = odds.power
end

return table.freeze({
    skillAt = skillAt, thresholds = thresholds, officer = officer, bolt = bolt, grandmage = grandmage,
    fortune = fortune, volley = volley, ray = ray, training = training, spellLeader = spellLeader,
    school = school, schoolSkill = schoolSkill, orb = orb, bestSchool = bestSchool, share = share,
    critical = critical, physicalCritical = physicalCritical, piercing = piercing, potential = potential,
    strength = strength, specialtyEffect = specialtyEffect, spellShare = spellShare,
})
