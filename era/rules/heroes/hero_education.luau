--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Chance = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local spell = require("./hero_spells").id
local skill = C.skill

-- Experience a hero has learned to teach and has not taught yet.
local tutoring = State.career("experience_exchange.credit")

local function credit(rank: number, level: number): number
    return G.measure("reward", 0, {rank = rank, level = level})
end

local function lessonSize(rank: number): number
    return G.measure("power", 0, {rank = rank, low = 1})
end

local function award(e: E.LevelGained, _: E.LevelGainedResult)
    local hero = assert(e.hero)
    local rank = hero:skill(skill.scholar)
    if rank <= 0 or e.level <= 0 then return end
    local total = tutoring:get(hero) + credit(rank, e.level)
    if total <= Chance.maximum then tutoring:set(hero, total) end
end

-- Each hero spends one movement point per whole lesson. Unused credit
-- stays with the tutor even after a change in rank.
local function teach(teacher: W.Hero, student: W.Hero, balance: number, human: boolean)
    local rank = teacher:skill(skill.scholar)
    local owner = teacher.owner
    if rank < 1 or balance <= 0 or not owner or owner ~= student.owner then return end
    local size = lessonSize(rank)
    local saved = tutoring:get(teacher)
    local cost = math.min(teacher.movement, student.movement, math.min(balance, saved, student.experienceRoom) // size)
    if cost <= 0 then return end
    local experience = cost * size
    if human and not W.ui:ask(T.experience_exchange.offer({
        teacher = teacher.name, student = student.name, experience = experience, movement = cost,
    })) then return end
    teacher.movement -= cost
    student.movement -= cost
    tutoring:set(teacher, saved - experience)
    student:addExperience(experience, true)
end

-- What a hero earns by the first lesson is worth something at the next meeting.
local function meet(e: E.HeroesMeet, _: E.HeroesMeetResult)
    local hero, other = assert(e.hero), assert(e.other)
    local first, second = tutoring:get(hero), tutoring:get(other)
    teach(hero, other, first, e.human)
    teach(other, hero, second, e.human)
end

local function tutoringText(e: E.Description, r: E.DescriptionResult)
    if e.kind == "skill" and e.id == skill.scholar and e.rank ~= 0 then
        r.text ..= "\n" .. T.experience_exchange.tutoring({
            credit = credit(e.rank, 10), experience = lessonSize(e.rank),
        })
    end
end

local function studyLimit(rank: number): number
    return G.measure("limit", 0, {rank = rank, high = 4})
end

-- Eagle Eye draws from the spells this map allows.
local function candidates(hero: W.Hero, rank: number, wisdom: number): {number}
    local highest = math.min(studyLimit(rank), wisdom + 2)
    local pool: {number} = {}
    local id = 0
    local s = W.game:spell(id)
    while s do
        if s.level >= 1 and s.level <= highest and id ~= spell.titanBolt and not s.banned and not hero:knows(id) then
            table.insert(pool, id)
        end
        id += 1
        s = W.game:spell(id)
    end
    return pool
end

-- Zero and negative levels mark known or unavailable spells.
local function researchable(levels: {read [number]: number}, rank: number, wisdom: number): {number}
    local highest = math.min(studyLimit(rank), wisdom + 2)
    local pool: {number} = {}
    for id = 0, #levels - 1 do
        if levels[id] >= 1 and levels[id] <= highest and id ~= spell.titanBolt then
            table.insert(pool, id)
        end
    end
    return pool
end

local function takeOne(pool: {number}): number
    local index = 1 + G.roll(0, #pool - 1)
    local id = pool[index]
    pool[index] = pool[#pool]
    table.remove(pool)
    return id
end

local function eaglePolicy(_: E.FactionSetup, r: E.FactionSetupResult)
    r.options.eagle = true
end

local function eagle(e: E.LevelGained, _: E.LevelGainedResult)
    local hero = assert(e.hero)
    local rank = hero:rank(skill.eagleEye)
    local owner = hero.owner
    if e.setup or not owner or rank < 1 then return end
    local text = T.eagle_eye_lessons
    if not hero.book then
        owner:message(text.needsBook())
        return
    end
    local pool = candidates(hero, rank, hero:rank(skill.wisdom))
    if #pool == 0 then
        owner:message(text.noSpells())
        return
    end
    local learned = takeOne(pool)
    if owner.present and #pool > 0 then
        local second = takeOne(pool)
        local choice = owner:choose(text.chooseSpell(), {C.picture.spell, learned, C.picture.spell, second})
        if not choice then return end
        if choice == 2 then learned = second end
    else
        owner:message(text.revealed(), {C.picture.spell, learned})
    end
    hero:teach(learned)
end

local function eagleText(e: E.Description, r: E.DescriptionResult)
    if e.kind == "skill" and e.id == skill.eagleEye and e.rank ~= 0 then
        r.text ..= "\n" .. T.eagle_eye_lessons.skill({level = studyLimit(e.rank)})
    end
end

local function chance(rank: number): number
    return G.measure("chance", 0, {rank = rank})
end

local function research(e: E.Research, r: E.ResearchResult)
    local rank = e.ranks[skill.scholar]
    if e.day <= 1 or e.weekday ~= 1 or not e.book or rank < 1 then return end
    local pool = researchable(e.level, rank, e.ranks[skill.wisdom])
    if #pool == 0 or not Chance.succeeds(chance(rank)) then return end
    r.spell = takeOne(pool)
    r.notice = T.scholar.discovery({hero = e.hero})
end

local function scholarText(e: E.Description, r: E.DescriptionResult)
    if e.kind == "skill" and e.id == skill.scholar and e.rank ~= 0 then
        r.text ..= "\n" .. T.scholar.skill({
            chance = Chance.percentage(chance(e.rank)), level = studyLimit(e.rank),
        })
    end
end

local function learn(e: E.LevelGained, r: E.LevelGainedResult)
    local hero = assert(e.hero)
    local rank = hero:rank(skill.learning)
    if e.setup or not hero.owner or rank < 1 then return end
    local eligible: {number} = {}
    for stat = 0, 3 do
        if hero:primaryRoom(stat) > 0 then table.insert(eligible, stat) end
    end
    if #eligible == 0 or not Chance.succeeds(chance(rank)) then return end
    local chosen = eligible[1 + G.roll(0, #eligible - 1)]
    hero:improve(chosen, 1)
    r.note = T.learning.granted({stat = W.game:primaryName(chosen)})
end

local function learningText(e: E.Description, r: E.DescriptionResult)
    if e.kind == "skill" and e.id == skill.learning and e.rank ~= 0 then
        r.text ..= "\n" .. T.learning.skill({chance = Chance.percentage(chance(e.rank))})
    end
end

local function guild(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.role == "guild" and e.device == "left" and not e.down and e.localSide and e.hero >= 0 then
        r.action = "study"
    end
end

local function tuition(e: E.GuildQuote, r: E.GuildQuoteResult)
    local id = e.shelf.spell
    if e.view ~= "scroll" or e.hero < 0 or not e.hasBook or id < 0 or id >= #e.student.spells then return end
    local scroll = e.student.spells[id]
    if scroll.slot == 0 or scroll.known or scroll.level < 1 or scroll.level > e.student.guild then return end
    if scroll.mana < 0 or 5 * scroll.mana * scroll.mana > 2147483647 then return end
    local offer = r.lesson
    offer.offer = true
    offer.spell = id
    offer.price = G.measure("cost", scroll.mana)
    offer.ask = T.study_scrolls.offer({gold = offer.price, spell = G.name("spell", id)})
    offer.insufficient = T.study_scrolls.insufficientGold()
end

return table.freeze({
    award = award, meet = meet, tutoringText = tutoringText,
    eaglePolicy = eaglePolicy, eagle = eagle, eagleText = eagleText,
    research = research, scholarText = scholarText,
    learn = learn, learningText = learningText,
    guild = guild, tuition = tuition,
})
