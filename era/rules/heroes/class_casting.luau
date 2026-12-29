--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local A = require("./class_traits")
local Magic = require("./class_magic")
local Power = require("./class_spell_power")
local Book = require("./class_spell_table")
local Orders = require("./class_cast_orders")
local words = T.advanced_classes.magic

local elemental = {114, 113, 115, 112}
local function officerSummon(e: E.BattleCast, r: E.BattleCastResult)
    local id, side = e.cast.spell, e.battle.controller
    if id < 66 or id > 69 or side < 0 then return end
    if e.armies >= 20 then
        r.notice = words.armyFull()
        return
    end
    -- The two columns behind the army run from top to bottom on both sides.
    local choices: {number} = {}
    for row = 0, 10 do
        for offset = 0, 1 do
            local hex = row * 17 + 1 + side * 13 + offset
            if e.vacant[hex] then table.insert(choices, hex) end
        end
    end
    if #choices == 0 then
        r.notice = words.noSummonSpace()
        return
    end
    local mask = Magic.school(id)
    local count = (e.order.officer.magic + 1) * (if bit32.btest(e.cast.terrain, mask) then 3 else 2)
    r.quantity = if e.leader.worn[Magic.orb(mask)] then A.percent(count, 125) else count
    r.creature = elemental[id - 65]
    r.locations = 1
    r.hexes[0] = choices[if #choices == 1 then 1 else G.roll(0, #choices - 1) + 1]
    r.summonSound = "SUMNELM.wav"
end

local function specialtyLevel(hero: number): number
    if A.oneOf(hero, {C.hero.cuthbert, C.hero.uland, C.hero.olema, C.hero.ash, C.hero.xsi, C.hero.darkstorn, C.hero.zubin, C.hero.mirlanda, C.hero.labetha}) then return 5 end
    if A.oneOf(hero, {C.hero.adela, C.hero.loynis, C.hero.coronius, C.hero.thane, C.hero.astral, C.hero.cyra, C.hero.xarfax, C.hero.terek, C.hero.brissa}) then return 10 end
    if hero == C.hero.alamar or hero == C.hero.thunar then return 25 end
    return 0
end

local intervals: {[number]: number} = {
    [13] = 10, [15] = 7, [16] = 8, [17] = 10, [18] = 16, [19] = 15,
    [20] = 10, [21] = 10, [22] = 13, [23] = 12, [24] = 15, [38] = 12, [39] = 12,
}
local extraSchools = {2, 4, 8, 1}
local function setup(e: E.BattleCast, r: E.BattleCastResult)
    local h, f = e.leader, r.force
    local week, human = e.order.week, e.order.humanBattle
    f.weekSchool = if human and week >= 37 and week <= 40 then extraSchools[week - 36] else 0
    f.quickLesson = human and e.cast.hero >= 0 and h.human and A.enabled(A.SpellTrainer)
    if human then
        f.hastened = false
        f.slowed = false
    end
    if e.cast.hero < 0 then return end
    f.master = bit32.btest(h.career.path, A.Mage) and h.career.level == 4
    local needed = specialtyLevel(h.hero)
    f.special = needed > 0 and h.level >= needed
    local id = h.spellSpecialty
    if id >= 13 and id <= 39 and id ~= 37 and e.known then
        f.expert = math.clamp(h.level // (intervals[id] or 1), 0, 1000)
    end
    if not human then return end
    local books = A.count(A.sets.Tomes, h.worn)
    f.tomes = books == 4 or (books == 3 and A.chance(50))
    f.week = if week == 34 then 1 elseif week == 41 then 2 else 0
    local opening = if week == 31 then 41 elseif week == 32 then 43 elseif week == 33 then 46 else 0
    if opening > 0 then
        r.opening = opening
        r.openingRounds = 99
        r.openingMastery = 3
        for i = 0, #r.openingTargets - 1 do
            r.openingTargets[i] = e.targets[e.order.side * 21 + i].count > 0
        end
    end
end

local function offer(e: E.BattleCast, r: E.BattleCastResult)
    local h, order, id = e.leader, e.order, e.cast.spell
    if not h.human or not A.oneOf(h.specialty, {8, 24}) or order.automatic or e.battle.quick or id < 10 or id > 69 then
        return
    end
    local direct = id >= 15 and id <= 26
    local stat = (id >= 41 and id <= 53) or id == 55
    if not direct and not stat and not Power.reduction(id) and id ~= 36 and id < 66 then return end
    local mask = Magic.school(id)
    local cost = order.costs[math.min(3, h.career.skills[Magic.schoolSkill(mask)])]
    if cost <= 0 or 2 * cost >= e.cast.mana then return end
    local gain: number
    if direct then
        local damage = h.primary[2] * e.cast.factor + e.cast.effect[math.min(3, Magic.bestSchool(h, id))]
        damage = A.percent(damage, 100 + 10 * h.career.skills[25])
        if h.worn[Magic.orb(mask)] then damage = A.percent(damage, 125) end
        gain = damage // 4
    else
        local base = Magic.strength(h, order.officer, e.cast.mana, order.maximum, order.week, order.area, false)
        local boosted = Magic.strength(h, order.officer, e.cast.mana, order.maximum, order.week, order.area, true)
        if id >= 66 then
            if G.enabled("remagic") then return end
            local upgrade = order.upgrade[Book.trainingTrack(id)]
            gain = Power.spiritHealth(h, id, boosted, upgrade) - Power.spiritHealth(h, id, base, upgrade)
        else
            gain = Power.scaling(h, id, boosted) - Power.scaling(h, id, base)
        end
    end
    if gain <= 0 then return end
    r.charge = cost
    local prompt = if direct then words.boostDamage elseif id >= 66 then words.boostSummons
        elseif stat then words.boostPoints else words.boostPercent
    r.prompt = prompt({mana = cost, gain = gain})
end

local function beginCast(e: E.BattleCast, out: E.BattleCastResult)
    local h, order, id = e.leader, e.order, e.cast.spell
    if id < 10 or id >= 70 then return end
    local change, practice = out.change, out.practice
    local force = practice.state.force[order.side]
    if A.oneOf(id, Book.renew) then
        change.renew = if e.cast.mastery < 3 then "target" elseif A.oneOf(id, {42, 52, 45, 50, 54}) then "enemy" else "own"
    end
    if h.human then
        change.factor = Power.revivePower(h, id, change.factor)
        if id == 36 and A.count(A.sets.Veil, h.worn) == 3 then change.mirror = true end
        local strength = Magic.strength(h, order.officer, e.cast.mana, order.maximum, order.week, order.area, order.boosted)
        change.effect += Power.statBonus(h, id, strength)
    end
    if not e.battle.quick then change.effect += Magic.specialtyEffect(h, id) end
    Orders.begin(e, change, force)
    change.elemental = force.weekSchool ~= 0 and not force.grand and Magic.school(id) == force.weekSchool and A.chance(25)
    if id == 65 and order.humanBattle and e.subject.life == "alive" and e.health >= 2000 then
        local cost = math.min(e.health // 2000, math.max(0, change.mana - 18))
        change.mana -= cost
        if cost > 0 then out.notice = words.cloneCost({hero = e.name, mana = cost}) end
    end
    if not A.enabled(A.SpellTrainer) or not h.human or Book.target(id, 0) == 0 then return end
    local key = Book.trainingTrack(id)
    change.effect += Power.lessonEffect(id) * practice.upgrade[key]
    local lessons = Magic.potential(h)
    if practice.state.lessons >= lessons.quota or Book.target(id, practice.upgrade[key]) == 0 then return end
    if (not e.battle.quick or A.chance(30)) and A.chance(lessons.probability) then
        change.lesson = true
        practice.progress[key] = A.amount(practice.progress[key] + 1)
    end
end

local function duration(h: E.Adventurer): number
    local w, skills = h.worn, h.career.skills
    local turns = h.primary[2] + 13
    if w[76] then turns += 5 end
    if w[77] then turns += 10 end
    if w[78] then turns += 15 end
    if w[139] then turns += 100 end
    for skill = 14, 17 do
        if skills[skill] >= 3 then turns += 2 end
    end
    if skills[25] == 5 then turns += 10 end
    return G.measure("duration", turns, {low = 0, high = 1000})
end

local function improve(e: E.BattleCast, practice: E.SpellPractice, log: (string, string) -> ())
    local h, order, id = e.leader, e.order, e.cast.spell
    local state = practice.state
    local lessons = Magic.potential(h)
    local key = Book.trainingTrack(id)
    local goal = Book.target(key, practice.upgrade[key])
    if order.lesson and state.lessons < lessons.quota and goal > 0 and practice.progress[key] >= goal then
        practice.upgrade[key] += 1
        state.lessons += 1
        log("CLIMAX.wav", words.lessonReached({spell = G.name("spell", id), lesson = practice.upgrade[key]}))
    end

    local hit = order.hitSpell
    if hit < 15 or hit > 26 or state.lessons >= lessons.quota or e.subject.life == "absent"
        or not A.chance(lessons.probability) then return end
    -- Only Chain Lightning and the battlefield-wide spells can improve
    -- without killing the target.
    if e.subject.life == "alive" and hit ~= 19 and hit < 24 then return end
    if hit == 18 and e.tier <= 2 then return end
    if (hit == 22 or hit == 23) and e.tier <= 0 then return end
    if hit == 19 and (h.career.skills[15] == 0 or not A.chance(25)) then return end
    local over = practice.progress[hit] - h.level - (if h.worn[139] or h.worn[78] then 5 else 0)
    if G.roll(0, 10) <= over then return end
    practice.progress[hit] = A.amount(practice.progress[hit] + (if h.worn[139] then 2 else 1))
    practice.upgrade[hit] = math.min(1000, practice.progress[hit])
    state.lessons += 1
    log("CLIMAX.wav", words.damageImproved({spell = e.name, bonus = practice.upgrade[hit]}))
end

local function resolve(e: E.BattleCast, out: E.BattleCastResult)
    local h, order, id = e.leader, e.order, e.cast.spell
    if id < 10 or id >= 70 then return end
    local finish, state = out.finish, out.practice.state
    local force = state.force[order.side]
    local notes = 0
    local function log(sound: string, text: string)
        if notes >= #finish.messages then return end
        local message = finish.messages[notes]
        message.sound = sound
        message.text = text
        notes += 1
    end
    local spent = order.spent
    local function recast(message: string)
        spent = false
        finish.recast = true
        force.casts = math.min(1000, force.casts + 1)
        log("FORTUNE.wav", message)
    end

    -- One recast per order. Later sources stay available when an earlier
    -- one pays for this cast, and a specialty may restrict the next spell.
    if spent and force.master and not order.elemental then
        force.master = false
        recast(words.masterCast())
    end
    if spent and force.grand then
        force.grand = false
        recast(words.grandmasterCast())
    end
    if spent and force.tomes and force.week == 0 and not order.elemental and not force.master then
        force.tomes = false
        recast(words.tomeCast())
    end
    if id == 15 and h.human and not e.battle.quick and order.arrow and state.arrows < 2 and order.arrows <= 4 * h.level then
        state.arrows += 1
        finish.arrowWins = math.min(1000, order.arrows + 1)
        log("CLIMAX.wav", words.arrowImproved())
    end
    if id == 64 and h.human and not e.battle.quick and h.career.skills[14] >= 4
        and spent and not force.grand and A.chance(h.primary[2] + 30) then
        recast(words.obstacleCast())
    end
    if spent and not e.battle.quick and not force.grand and force.week == 0 and not order.elemental
        and not force.tomes and not force.master then
        if force.special then
            force.special = false
            recast(words.specialistCast())
        elseif force.expert > 0 then
            force.expert -= 1
            recast(words.spellSpecialtyCast())
            if h.spellSpecialty >= 13 and h.spellSpecialty <= 39 and id ~= h.spellSpecialty then
                for spell = 10, 69 do
                    if spell ~= h.spellSpecialty then finish.closed[spell] = true end
                end
            end
        elseif h.specialty == 25 and state.sorcery <= Magic.thresholds(h.level, {20, 40, 50, 80, 100})
            and A.chance(h.level + 9) then
            state.sorcery += 1
            recast(words.sorceryCast())
            for spell = 10, 69 do
                if spell >= 27 or A.oneOf(spell, {10, 12, 14}) then finish.closed[spell] = true end
            end
        elseif h.specialty >= 14 and h.specialty <= 17
            and state.elemental <= Magic.thresholds(h.level, {25, 40, 60, 80, 100}) and A.chance(h.level + 9) then
            state.elemental += 1
            recast(words.schoolCast())
            if Magic.schoolSkill(Magic.school(id)) ~= h.specialty then
                for spell = 10, 69 do
                    if Magic.schoolSkill(Magic.school(spell)) ~= h.specialty then finish.closed[spell] = true end
                end
            end
        end
    end
    if spent and order.elemental and order.week >= 37 and order.week <= 40 then recast(words.weekCast()) end
    if spent and force.week > 0 and not force.grand then
        force.week -= 1
        recast(words.weekCast())
    end
    if A.enabled(A.ShortSpells) and id >= 27 and id <= 62 and not A.oneOf(id, {35, 37, 38, 39, 40, 47, 56, 57, 59}) then
        finish.turns = duration(h)
    end
    if A.enabled(A.SpellTrainer) and h.human then improve(e, out.practice, log) end
end

local function watch(e: E.BattleCast, r: E.BattleCastResult)
    local h = e.leader
    local rank, pieces = h.career.skills[11], A.count(A.sets.Eagle, h.worn)
    if (rank == 0 and pieces < 3) or not h.worn[0] or e.cast.spell < 10 or e.known
        or h.career.skills[7] < e.cast.tier - 2 then return end
    local chance = Magic.skillAt(rank, 40, 55, 65, 75, 100)
    if h.worn[63] then chance += 15 end
    if h.worn[64] then chance += 20 end
    if h.worn[65] then chance += 25 end
    if not A.chance(chance) then return end
    r.learn = true
    if h.human then
        r.lessonPower = if pieces == 3 and rank > 0 then 2 else 1
        r.notice = words.eagleEye({hero = e.name, spell = G.name("spell", e.cast.spell)})
    end
end

local function boost(e: E.BattleCast, bonus: E.CastBonus)
    local id = e.cast.spell
    if id == 12 then
        bonus.health = e.health // 2 + e.health % 2
        bonus.damage = A.amount(e.tier + 2)
    elseif id == 46 then bonus.defense = 5
    elseif id == 43 then bonus.attack = math.clamp(e.cast.effect[3], -32767, 32767)
    elseif id == 53 then bonus.speed = 1
    elseif id == 54 then bonus.speed = -1
    elseif id == 24 then bonus.morale = -1
    elseif id == 25 then bonus.morale = 1
    end
end

local freeSchools = {2, 1, 8, 4}
local function cast(e: E.BattleCast, r: E.BattleCastResult)
    if e.step == "quantity" then Power.summon(e.cast, e.leader, e.order, r, false)
    elseif e.step == "watch" and e.order.humanBattle then watch(e, r)
    elseif e.step == "summon" then officerSummon(e, r)
    elseif e.step == "boost" then boost(e, r.bonus)
    elseif e.step == "offer" then offer(e, r)
    elseif e.step == "begin" then beginCast(e, r)
    elseif e.step == "resolve" then resolve(e, r)
    elseif e.step == "setup" then setup(e, r)
    elseif e.step == "round" then r.force.grand = Magic.grandmage(e.leader)
    -- The two rolls straddle the Ballista morale roll on ordinary orders.
    elseif e.step == "turn" then
        if e.afterMorale then
            if r.force.quickLesson and e.battle.quick then G.roll(0, 99) end
        elseif r.force.weekSchool ~= 0 then
            G.roll(0, 99)
        end
    elseif e.step == "opening" then Orders.opening(e, r)
    elseif e.step == "remember" or e.step == "recall" then Orders.memory(e, r.memory)
    elseif e.step == "visible" and e.order.humanBattle then
        local week = e.order.week
        if week == 44 then r.gift.mana = 10 end
        if week >= 23 and week <= 26 then
            for id = 0, 69 do
                if id ~= 15 and Magic.school(id) == freeSchools[week - 22] then r.gift.spells[id] = true end
            end
        end
    end
end

return table.freeze({cast = cast})
